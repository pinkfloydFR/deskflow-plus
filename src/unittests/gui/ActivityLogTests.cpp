/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ActivityLogTests.h"

#include "gui/ActivityLog.h"
#include "gui/FileTail.h"

#include <QSignalSpy>
#include <QTemporaryDir>

using namespace deskflow::gui;
using Kind = Activity::Kind;

namespace {

//! A log line written \p seconds into the test's evening
QString at(int seconds, const char *message)
{
  const auto time = QDateTime(QDate(2026, 12, 27), QTime(20, 0)).addSecs(seconds);
  return QStringLiteral("[%1] INFO: %2").arg(time.toString(Qt::ISODateWithMs), QString::fromUtf8(message));
}

QList<Kind> kinds(const ActivityLog &log)
{
  QList<Kind> result;
  for (const auto &activity : log.activities())
    result.append(activity.kind);
  return result;
}

bool append(const QString &path, const QByteArray &text)
{
  QFile file(path);
  return file.open(QIODevice::WriteOnly | QIODevice::Append) && file.write(text) == text.size();
}

} // namespace

void ActivityLogTests::connected_secured()
{
  ActivityLog log;
  log.addLines({at(0, "accepted secure socket"), at(1, "client \"PC\" has connected")});
  QCOMPARE(kinds(log), QList{Kind::Connected});
  QCOMPARE(log.activities().first().computer, "PC");
  QVERIFY(log.activities().first().encrypted);
}

void ActivityLogTests::awayShortly_isOneInterruption()
{
  ActivityLog log;
  log.addLines({at(0, "client \"PC\" has connected"), at(100, "client \"PC\" is dead"),
                at(101, "client \"PC\" has disconnected"), at(104, "client \"PC\" has connected")});
  QCOMPARE(kinds(log), (QList{Kind::Connected, Kind::Reconnected}));
  QCOMPARE(log.activities().last().time.secsTo(log.activities().last().until), 4);
}

void ActivityLogTests::awayRepeatedly_isCounted()
{
  ActivityLog log;
  log.addLine(at(0, "client \"PC\" has connected"));
  for (int i = 1; i <= 3; ++i)
    log.addLines({at(i * 60, "error writing to client \"PC\""), at(i * 60 + 5, "client \"PC\" has connected")});
  QCOMPARE(kinds(log), (QList{Kind::Connected, Kind::Reconnected}));
  QCOMPARE(log.activities().last().count, 3);
}

void ActivityLogTests::awayLong_isTwoEvents()
{
  ActivityLog log;
  log.addLines({at(0, "client \"PC\" has connected"), at(100, "client \"PC\" has disconnected"),
                at(1000, "client \"PC\" has connected")});
  QCOMPARE(kinds(log), (QList{Kind::Connected, Kind::Disconnected, Kind::Connected}));
}

void ActivityLogTests::restart_hidesDepartures()
{
  ActivityLog log;
  log.addLines({at(0, "client \"PC\" has connected"), at(100, "disconnecting client \"PC\""), at(100, "stopped server"),
                at(102, "starting core"), at(105, "client \"PC\" has connected")});
  QCOMPARE(kinds(log), (QList{Kind::Connected, Kind::Restarted, Kind::Connected}));
}

void ActivityLogTests::files_replaceTheCopy()
{
  ActivityLog log;
  log.addLines({at(0, "computer \"A\" updated clipboard 0"), at(0, "sending 2 files from \"A\" to \"B\""),
                at(1, "received 2 copied items, ready to paste"), at(1, "sent files from \"A\" to \"B\"")});
  QCOMPARE(kinds(log), QList{Kind::Files});
  QCOMPARE(log.activities().first().amount, 2);
  QCOMPARE(log.activities().first().other, "B");
}

void ActivityLogTests::copies_areCounted()
{
  ActivityLog log;
  log.addLines({at(0, "computer \"A\" updated clipboard 0"), at(0, "computer \"A\" updated clipboard 1"),
                at(60, "computer \"A\" updated clipboard 0")});
  QCOMPARE(kinds(log), QList{Kind::Copied});
  QCOMPARE(log.activities().first().count, 2);
}

void ActivityLogTests::picture_isRecognised()
{
  ActivityLog log;
  log.addLines({at(0, "bitmap: 133x126 24"), at(0, "computer \"A\" updated clipboard 0")});
  QCOMPARE(kinds(log), QList{Kind::CopiedImage});
}

void ActivityLogTests::emptyClipboard_isIgnored()
{
  ActivityLog log;
  log.addLines({at(0, "computer \"A\" updated clipboard 0 (empty)"), at(1, "clipboard was updated (empty)")});
  QVERIFY(log.activities().isEmpty());
}

void ActivityLogTests::update_isOneEvent()
{
  ActivityLog log;
  log.addLines({at(0, "client \"PC\" has connected"), at(100, "the app asked for version 1.2.0 to be installed"),
                at(103, "disconnecting client \"PC\""), at(103, "stopped server"), at(108, "starting core"),
                at(110, "started the app again after the update"), at(112, "stopped server"), at(113, "starting core"),
                at(115, "client \"PC\" has connected")});
  QCOMPARE(kinds(log), (QList{Kind::Connected, Kind::Updated, Kind::Connected}));
  QCOMPARE(log.activities().at(1).detail, "1.2.0");
}

void ActivityLogTests::unreachable_endsWhenConnected()
{
  ActivityLog log;
  log.addLines({at(0, "if 'SERVER' can't be found, will try 10.0.0.2, where it last connected"),
                at(1, "failed to connect to server=Timed out, trying next server in list"),
                at(20, "failed to connect to server: Timed out")});
  QCOMPARE(kinds(log), QList{Kind::Unreachable});
  QCOMPARE(log.activities().first().computer, "SERVER");
  QCOMPARE(log.problemCount(), 1);
  log.addLine(at(601, "connected to server"));
  QCOMPARE(kinds(log), (QList{Kind::Unreachable, Kind::Connected}));
  QCOMPARE(log.problemCount(), 0);
  QCOMPARE(log.activities().first().time.secsTo(log.activities().first().until), 600);
}

void ActivityLogTests::nameInUse_goesOnceLetIn()
{
  ActivityLog log;
  log.addLine(at(0, "a client with name \"PC\" is already connected"));
  QCOMPARE(log.problemCount(), 1);
  log.addLine(at(5, "client \"PC\" has connected"));
  QCOMPARE(kinds(log), QList{Kind::Connected});
}

void ActivityLogTests::stutter_onlyWhenNoticeable()
{
  ActivityLog log;
  log.addLine(at(0, "mouse stutter: this computer was slow to pass on its mouse's moves 1 time(s), up to 32 ms late"));
  QVERIFY(log.activities().isEmpty());
  log.addLine(at(1, "mouse stutter: moves arrived late from the server 2 time(s), held up for up to 927 ms and then up to 9 at once"));
  QCOMPARE(kinds(log), QList{Kind::MouseLate});
  QCOMPARE(log.activities().first().amount, 927);
}

void ActivityLogTests::slow_endsWhenQuick()
{
  ActivityLog log;
  log.addLine(at(0, "the connection to \"PC\" is slow, messages take 80 ms to go there and back"));
  QCOMPARE(log.problemCount(), 1);
  log.addLine(at(30, "the connection to \"PC\" is quick again, 1 ms"));
  QCOMPARE(kinds(log), QList{Kind::Slow});
  QCOMPARE(log.problemCount(), 0);
}

void ActivityLogTests::transferStopped_isAProblem()
{
  ActivityLog log;
  log.addLines({at(0, "sending 1 files from \"A\" to \"B\""), at(2, "file transfer to \"B\" stopped: no space"),
                at(2, "file transfer failed: no space")});
  QCOMPARE(kinds(log), QList{Kind::FilesFailed});
  QCOMPARE(log.activities().first().other, "B");
  QCOMPARE(log.activities().first().detail, "no space");
}

void ActivityLogTests::fileTail_followsARenamedLog()
{
  QTemporaryDir dir;
  const auto path = dir.filePath("test.log");
  QVERIFY(append(path, "before\n"));
  FileTail tail(path);
  QSignalSpy lines(&tail, &FileTail::newLine);

  QVERIFY(append(path, "one\ntw"));
  QTRY_COMPARE_WITH_TIMEOUT(lines.count(), 1, 5000);
  QVERIFY(append(path, "o\n"));
  QTRY_COMPARE_WITH_TIMEOUT(lines.count(), 2, 5000);
  QCOMPARE(lines.last().first().toString(), "two");

  // the log is full: it's renamed and a new one is started
  QVERIFY(QFile::rename(path, path + ".1"));
  QTest::qWait(300);
  QVERIFY(append(path, "new\n"));
  QTRY_COMPARE_WITH_TIMEOUT(lines.count(), 3, 5000);
  QCOMPARE(lines.last().first().toString(), "new");
}

void ActivityLogTests::shutdown_isNotAFailure()
{
  ActivityLog log;
  log.addLines({at(0, "starting core"), at(600, "start failed 2 times, delaying start"), at(601, "daemon is stopping")});
  QCOMPARE(kinds(log), (QList{Kind::Started, Kind::Stopped}));
  log.addLine(at(2000, "start failed 2 times, delaying start"));
  QCOMPARE(log.problemCount(), 1);
  log.addLine(at(2005, "started server, waiting for clients"));
  QCOMPARE(log.problemCount(), 0);
}

void ActivityLogTests::boot_isOneStart()
{
  ActivityLog log;
  log.addLines({at(0, "starting core"), at(3, "client \"PC\" has connected"), at(40, "disconnecting client \"PC\""),
                at(40, "stopped server"), at(42, "starting core"), at(45, "client \"PC\" has connected")});
  QCOMPARE(kinds(log), (QList{Kind::Started, Kind::Connected}));
}

void ActivityLogTests::copyFromBefore_isIgnored()
{
  ActivityLog log;
  log.addLines({at(0, "connected to server"), at(1, "clipboard was updated"), at(60, "clipboard was updated")});
  QCOMPARE(kinds(log), (QList{Kind::Connected, Kind::Copied}));
  QCOMPARE(log.activities().last().count, 1);
}

void ActivityLogTests::otherLines_areIgnored()
{
  ActivityLog log;
  log.addLines({"", "Deskflow Plus Daemon v1.2.0", "[not a time] INFO: starting core",
                at(0, "switch from \"A\" to \"B\" at 1,2"), at(0, "core ipc client disconnected from server")});
  QVERIFY(log.activities().isEmpty());
}

QTEST_MAIN(ActivityLogTests)
