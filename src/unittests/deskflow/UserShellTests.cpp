/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "UserShellTests.h"

#include "arch/Arch.h"
#include "base/Log.h"
#include "deskflow/ipc/CoreIpcServer.h"
#include "deskflow/ipc/UserShell.h"

#include <chrono>
#include <thread>

using namespace deskflow::core::ipc;
using Files = std::vector<std::filesystem::path>;

namespace {

// requests are numbered one after the other, over the whole run
uint64_t s_lastId = 0;

// the window answering after a while, as it does on another thread
std::jthread answerSoon(const Files &files)
{
  return std::jthread([id = ++s_lastId, files] {
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    userShell::deliverClipboardFiles(id, files);
  });
}

} // namespace

void UserShellTests::init()
{
  // no window is connected to it, so what it's sent goes nowhere
  static Arch arch;
  static Log log;
  static CoreIpcServer server(nullptr);
  userShell::helperConnected({});
}

void UserShellTests::sameClipboard_isAskedOnce()
{
  const Files files{"a.txt"};
  {
    const auto window = answerSoon(files);
    QCOMPARE(userShell::clipboardFiles(7).value(), files);
  }
  // nobody answers this time: it would take 800 ms and find nothing
  QElapsedTimer timer;
  timer.start();
  QCOMPARE(userShell::clipboardFiles(7).value(), files);
  QVERIFY(userShell::askClipboardFiles(7, {}));
  QVERIFY(timer.elapsed() < 20);
}

void UserShellTests::asking_doesNotWait()
{
  int calls = 0;
  QElapsedTimer timer;
  timer.start();
  QVERIFY(!userShell::askClipboardFiles(3, [&calls] { ++calls; }));
  const auto id = ++s_lastId;
  // passing the edge again before the answer asks nothing more
  QVERIFY(!userShell::askClipboardFiles(3, [&calls] { ++calls; }));
  QVERIFY(timer.elapsed() < 20);
  QCOMPARE(calls, 0);

  userShell::deliverClipboardFiles(id, {"b.txt"});
  QCOMPARE(calls, 1);
  QVERIFY(userShell::askClipboardFiles(3, {}));
  QCOMPARE(userShell::clipboardFiles(3).value(), Files{"b.txt"});
}

void UserShellTests::changedClipboard_isAskedAgain()
{
  QVERIFY(!userShell::askClipboardFiles(3, [] {}));
  userShell::deliverClipboardFiles(++s_lastId, {});
  QVERIFY(userShell::askClipboardFiles(3, [] {}));
  QVERIFY(!userShell::askClipboardFiles(4, [] {}));
  userShell::deliverClipboardFiles(++s_lastId, {"new.txt"});
  QCOMPARE(userShell::clipboardFiles(4).value(), Files{"new.txt"});
}

void UserShellTests::unreadClipboard_isNotRemembered()
{
  bool called = false;
  QVERIFY(!userShell::askClipboardFiles(5, [&called] { called = true; }));
  userShell::deliverClipboardUnread(++s_lastId);
  QVERIFY(!called);
  QVERIFY(!userShell::askClipboardFiles(5, [&called] { called = true; }));
  userShell::deliverClipboardFiles(++s_lastId, {"c.txt"});
  QVERIFY(called);
}

void UserShellTests::unknownVersion_isNeverRemembered()
{
  {
    const auto window = answerSoon({"d.txt"});
    QCOMPARE(userShell::clipboardFiles(0).value(), Files{"d.txt"});
  }
  const auto window = answerSoon({"e.txt"});
  QCOMPARE(userShell::clipboardFiles(0).value(), Files{"e.txt"});
}

QTEST_MAIN(UserShellTests)
