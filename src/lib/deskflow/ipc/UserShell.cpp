/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "deskflow/ipc/UserShell.h"

#include "base/Log.h"
#include "deskflow/ipc/CoreIpcServer.h"

#include <QMetaObject>

#include <chrono>
#include <condition_variable>
#include <map>
#include <mutex>

#ifdef _WIN32
#include <Windows.h>

#include <array>
#endif

namespace deskflow::core::ipc::userShell {

namespace {

// long enough for the GUI to look at the window under the cursor, short enough not to stall a transfer for long
constexpr auto kAnswerTimeout = std::chrono::seconds(2);

// the clipboard is asked about each time the cursor leaves, on the core's main thread, so a window that has stopped
// answering (after sleep, say) must not hold it up: wait briefly, then leave the window alone for a while
constexpr auto kClipboardTimeout = std::chrono::milliseconds(800);
constexpr auto kClipboardBackoff = std::chrono::seconds(30);
std::chrono::steady_clock::time_point g_clipboardBackoffUntil;
constexpr auto kClipboardPoll = std::chrono::milliseconds(5);

// lets messages other processes are waiting on through, without taking anything off the queue
void dispatchSentMessages()
{
#ifdef _WIN32
  MSG msg;
  PeekMessage(&msg, nullptr, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE);
#endif
}

std::mutex g_mutex;
std::condition_variable g_answered;
bool g_connected = false;
std::filesystem::path g_tempFolder;
std::vector<std::filesystem::path> g_dragFiles;
uint64_t g_lastRequest = 0;
std::map<uint64_t, std::optional<deskflow::shell::DropFolder>> g_requests;
std::map<uint64_t, std::optional<std::vector<std::filesystem::path>>> g_clipboardRequests;

bool runningAsSystem()
{
#ifdef _WIN32
  static const bool system = [] {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
      return false;
    alignas(TOKEN_USER) std::array<BYTE, sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE> buffer{};
    DWORD size = 0;
    const bool result =
        GetTokenInformation(token, TokenUser, buffer.data(), static_cast<DWORD>(buffer.size()), &size) &&
        IsWellKnownSid(reinterpret_cast<TOKEN_USER *>(buffer.data())->User.Sid, WinLocalSystemSid);
    CloseHandle(token);
    return result;
  }();
  return system;
#else
  return false;
#endif
}

} // namespace

bool actsForUser()
{
  return !runningAsSystem();
}

bool delegated()
{
  if (!runningAsSystem())
    return false;
  std::scoped_lock lock(g_mutex);
  return g_connected;
}

void send(const QString &command, const QString &args)
{
  // the socket belongs to the IPC server's thread
  auto &server = CoreIpcServer::instance();
  QMetaObject::invokeMethod(
      &server, [&server, command, args] { server.sendToUserShell(command, args); }, Qt::QueuedConnection
  );
}

std::vector<std::filesystem::path> dragFiles()
{
  std::scoped_lock lock(g_mutex);
  return g_dragFiles;
}

void setDragFiles(std::vector<std::filesystem::path> files)
{
  std::scoped_lock lock(g_mutex);
  g_dragFiles = std::move(files);
}

std::optional<deskflow::shell::DropFolder> dropFolder()
{
  std::unique_lock lock(g_mutex);
  const auto id = ++g_lastRequest;
  g_requests[id] = std::nullopt;
  lock.unlock();

  send(QStringLiteral("shellDropFolder"), QString::number(id));

  lock.lock();
  g_answered.wait_for(lock, kAnswerTimeout, [id] { return g_requests[id].has_value() || !g_connected; });
  auto folder = g_requests[id];
  g_requests.erase(id);
  return folder;
}

std::optional<std::vector<std::filesystem::path>> clipboardFiles()
{
  std::unique_lock lock(g_mutex);
  if (std::chrono::steady_clock::now() < g_clipboardBackoffUntil)
    return std::nullopt;
  const auto id = ++g_lastRequest;
  g_clipboardRequests[id] = std::nullopt;
  lock.unlock();

  send(QStringLiteral("shellClipboardFiles"), QString::number(id));

  lock.lock();
  const auto deadline = std::chrono::steady_clock::now() + kClipboardTimeout;
  const auto answered = [id] { return g_clipboardRequests[id].has_value() || !g_connected; };
  while (!g_answered.wait_for(lock, kClipboardPoll, answered) && std::chrono::steady_clock::now() < deadline) {
    // the window may be putting received files on the clipboard, and emptying it waits for this thread to handle
    // the message sent to the previous owner: handle those, or neither side gets anywhere until the timeout
    lock.unlock();
    dispatchSentMessages();
    lock.lock();
  }
  auto files = g_clipboardRequests[id];
  g_clipboardRequests.erase(id);
  if (!files) {
    g_clipboardBackoffUntil = std::chrono::steady_clock::now() + kClipboardBackoff;
    LOG_WARN("the window didn't answer about the clipboard, not asking again for %d s", 30);
  }
  return files;
}

void putClipboardFiles(const std::vector<std::filesystem::path> &files)
{
  send(QStringLiteral("shellPutClipboardFiles"), deskflow::shell::encodePaths(files));
}

std::filesystem::path tempFolder()
{
  std::scoped_lock lock(g_mutex);
  return g_tempFolder;
}

void helperConnected(const std::filesystem::path &tempFolder)
{
  {
    std::scoped_lock lock(g_mutex);
    g_connected = true;
    g_tempFolder = tempFolder;
    g_clipboardBackoffUntil = {};
  }
  if (runningAsSystem())
    LOG_INFO("the Deskflow Plus window will handle dragged and dropped files for the signed in user");
}

void helperDisconnected()
{
  {
    std::scoped_lock lock(g_mutex);
    g_connected = false;
    g_dragFiles.clear();
  }
  g_answered.notify_all();
}

void deliverDropFolder(uint64_t id, const deskflow::shell::DropFolder &folder)
{
  {
    std::scoped_lock lock(g_mutex);
    if (const auto request = g_requests.find(id); request != g_requests.end())
      request->second = folder;
  }
  g_answered.notify_all();
}

void deliverClipboardFiles(uint64_t id, const std::vector<std::filesystem::path> &files)
{
  {
    std::scoped_lock lock(g_mutex);
    if (const auto request = g_clipboardRequests.find(id); request != g_clipboardRequests.end())
      request->second = files;
  }
  g_answered.notify_all();
}

} // namespace deskflow::core::ipc::userShell
