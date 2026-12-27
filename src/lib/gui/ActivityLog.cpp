/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ActivityLog.h"

#include <QHash>
#include <QHostAddress>
#include <QRegularExpression>

#include <algorithm>
#include <utility>

namespace deskflow::gui {

namespace {

constexpr auto kMaxActivities = 300;
constexpr auto kMinute = 60;
// a computer that's back sooner is told as one interruption
constexpr auto kInterruption = 5 * kMinute;
constexpr auto kSameAgain = 10 * kMinute;
// shorter hitches of the mouse are hard to notice
constexpr auto kNoticeableMs = 300;

using Match = QRegularExpressionMatch;

Match match(const char *pattern, const QString &text)
{
  static QHash<const char *, QRegularExpression> expressions;
  auto &expression = expressions[pattern];
  if (expression.pattern().isEmpty())
    expression.setPattern(QRegularExpression::anchoredPattern(QString::fromLatin1(pattern)));
  return expression.match(text);
}

} // namespace

Activity::Group Activity::group() const
{
  switch (kind) {
  case Kind::Connected:
  case Kind::Disconnected:
  case Kind::Reconnected:
  case Kind::Unreachable:
  case Kind::NameInUse:
  case Kind::NotTrusted:
  case Kind::NotInLayout:
  case Kind::Incompatible:
  case Kind::Slow:
  case Kind::MouseLate:
  case Kind::MouseBusy:
    return Group::Connections;
  case Kind::Copied:
  case Kind::CopiedImage:
  case Kind::TooLarge:
  case Kind::Files:
  case Kind::FilesReceived:
  case Kind::FilesFailed:
  case Kind::FilesPaused:
    return Group::Clipboard;
  default:
    return Group::App;
  }
}

void ActivityLog::addLine(const QString &line)
{
  if (read(line))
    Q_EMIT changed();
}

void ActivityLog::addLines(const QStringList &lines)
{
  bool any = false;
  for (const auto &line : lines)
    any = read(line) || any;
  if (any)
    Q_EMIT changed();
}

int ActivityLog::problemCount() const
{
  return static_cast<int>(std::ranges::count_if(m_activities, &Activity::problem));
}

bool ActivityLog::read(const QString &line)
{
  const auto parts = match(R"(\[([^\]]+)\] [A-Z0-9]+: (.*))", line);
  if (!parts.hasMatch())
    return false;
  const auto time = QDateTime::fromString(parts.captured(1), Qt::ISODateWithMs);
  if (!time.isValid())
    return false;
  m_now = time;
  m_line = line;
  const auto message = parts.captured(2).trimmed();
  return readServerLine(message) || readClientLine(message) || readFileLine(message) || readAppLine(message);
}

bool ActivityLog::readServerLine(const QString &message)
{
  if (message == QStringLiteral("accepted secure socket") || message == QStringLiteral("connected to secure socket")) {
    m_secured = m_now;
    return false;
  }
  if (const auto m = match(R"re(client "(.+)" has connected)re", message); m.hasMatch()) {
    connected(m.captured(1), false);
    return true;
  }
  if (const auto m = match(
          R"re((?:client "(.+)" (?:has disconnected|is dead)|(?:error writing to|disconnecting) client "(.+)"))re", message
      );
      m.hasMatch()) {
    disconnected(m.captured(1) + m.captured(2), false);
    return true;
  }
  if (const auto m = match(R"re(a client with name "(.+)" is already connected)re", message); m.hasMatch()) {
    auto activity = make(Kind::NameInUse, m.captured(1));
    activity.problem = true;
    add(activity, kSameAgain);
    return true;
  }
  if (const auto m = match(R"re(unrecognised client name "(.+)", check server config)re", message); m.hasMatch()) {
    auto activity = make(Kind::NotInLayout, m.captured(1));
    activity.problem = true;
    add(activity, kSameAgain);
    return true;
  }
  if (const auto m = match(R"re(client "(.+)" has incompatible version.*)re", message); m.hasMatch()) {
    auto activity = make(Kind::Incompatible, m.captured(1));
    activity.problem = true;
    add(activity, kSameAgain);
    return true;
  }
  if (message == QStringLiteral("fingerprint does not match trusted fingerprint")) {
    auto activity = make(Kind::NotTrusted);
    activity.problem = true;
    add(activity, kSameAgain);
    return true;
  }
  if (const auto m = match(R"re(the connection to "(.+)" is slow, messages take (\d+) ms.*)re", message); m.hasMatch()) {
    auto activity = make(Kind::Slow, m.captured(1));
    activity.amount = m.captured(2).toInt();
    activity.problem = true;
    add(activity, kSameAgain);
    return true;
  }
  if (const auto m = match(R"re(the connection to "(.+)" is quick again.*)re", message); m.hasMatch()) {
    for (auto i = m_activities.rbegin(); i != m_activities.rend(); ++i) {
      if (i->kind != Kind::Slow || i->computer != m.captured(1))
        continue;
      if (!i->problem)
        return false;
      i->problem = false;
      i->until = m_now;
      return true;
    }
    return false;
  }
  if (const auto m = match(R"re(computer "(.+)" updated clipboard 0)re", message); m.hasMatch()) {
    return copied(m.captured(1));
  }
  if (message == QStringLiteral("clipboard was updated (empty)") ||
      match(R"re(computer ".+" updated clipboard 0 \(empty\))re", message).hasMatch()) {
    m_oldCopy = false;
    return false;
  }
  if (message.startsWith(QStringLiteral("bitmap: "))) {
    m_picture = m_now;
    return false;
  }
  if (const auto m = match(R"re(not sending clipboard data, exceeds limit: (\d+) KB)re", message); m.hasMatch()) {
    auto activity = make(Kind::TooLarge);
    activity.amount = m.captured(1).toInt();
    activity.problem = true;
    add(activity, kSameAgain);
    return true;
  }
  return false;
}

bool ActivityLog::readClientLine(const QString &message)
{
  if (const auto m = match(R"re((?:connecting to|if) '([^']+)'.*)re", message); m.hasMatch()) {
    // the address it was last found at is tried too, but the name says more
    if (m_server.isEmpty() || QHostAddress(m.captured(1)).isNull())
      m_server = m.captured(1);
    return false;
  }
  if (message == QStringLiteral("connected to server")) {
    connected(m_server, true);
    return true;
  }
  if (message == QStringLiteral("disconnected from server") || message == QStringLiteral("server is dead")) {
    disconnected(m_server, true);
    return true;
  }
  if (const auto m = match(R"re(failed to connect to server[:=] ?(.*))re", message); m.hasMatch()) {
    if (m.captured(1).contains(QStringLiteral("connected client with our name"))) {
      auto activity = make(Kind::NameInUse, m_server);
      activity.toServer = true;
      activity.problem = true;
      add(activity, kSameAgain);
      return true;
    }
    for (auto i = m_activities.rbegin(); i != m_activities.rend(); ++i) {
      if (i->kind == Kind::Unreachable && i->problem) {
        i->until = m_now;
        return true;
      }
      if (i->kind == Kind::Connected || i->kind == Kind::Reconnected)
        break;
    }
    auto activity = make(Kind::Unreachable, m_server);
    activity.toServer = true;
    activity.problem = true;
    add(activity);
    return true;
  }
  if (message == QStringLiteral("clipboard was updated")) {
    return copied(m_server);
  }
  if (const auto m = match(R"re(mouse stutter: (moves arrived late|this computer was slow).*?(\d+) ms.*)re", message);
      m.hasMatch()) {
    const auto ms = m.captured(2).toInt();
    if (ms < kNoticeableMs)
      return false;
    auto activity = make(m.captured(1).startsWith(QLatin1Char('m')) ? Kind::MouseLate : Kind::MouseBusy);
    activity.amount = ms;
    activity.problem = true;
    add(activity, 60 * kMinute);
    return true;
  }
  return false;
}

bool ActivityLog::readFileLine(const QString &message)
{
  if (const auto m = match(R"re(sending (\d+) files from "(.+)" to "(.+)")re", message); m.hasMatch()) {
    dropCopyBefore(3);
    auto activity = make(Kind::Files, m.captured(2));
    activity.other = m.captured(3);
    activity.amount = m.captured(1).toInt();
    add(activity, kSameAgain);
    return true;
  }
  if (const auto m = match(R"re(received (\d+) (?:copied|dropped) items.*)re", message); m.hasMatch()) {
    // the server has told where they come from
    if (last(Kind::Files, 5 * kMinute))
      return false;
    dropCopyBefore(3);
    auto activity = make(Kind::FilesReceived, m_server);
    activity.amount = m.captured(1).toInt();
    add(activity, kSameAgain);
    return true;
  }
  if (const auto m = match(R"re(file transfer (?:to "(.+)" stopped|failed): (.*))re", message); m.hasMatch()) {
    if (auto *known = last(Kind::FilesFailed, 5)) {
      if (known->other.isEmpty())
        known->other = m.captured(1);
      return true;
    }
    if (!m_activities.isEmpty() && m_activities.last().kind == Kind::Files)
      m_activities.removeLast();
    auto activity = make(Kind::FilesFailed);
    activity.other = m.captured(1);
    activity.detail = m.captured(2);
    activity.problem = true;
    add(activity);
    return true;
  }
  if (message == QStringLiteral("there's nowhere the user can paste files from")) {
    auto activity = make(Kind::FilesFailed);
    activity.problem = true;
    add(activity, kSameAgain);
    return true;
  }
  if (message.startsWith(QStringLiteral("the window didn't answer about the clipboard, not asking again"))) {
    auto activity = make(Kind::FilesPaused);
    activity.problem = true;
    add(activity, kSameAgain);
    return true;
  }
  return false;
}

bool ActivityLog::readAppLine(const QString &message)
{
  if (message == QStringLiteral("starting core")) {
    m_oldCopy = true;
    if (isUpdating())
      return false;
    if (last(Kind::StartFailed, kMinute) || last(Kind::Started, 10))
      return false;
    if (!m_activities.isEmpty() && m_activities.last().kind == Kind::Stopped &&
        isRecent(m_activities.last(), kMinute)) {
      m_activities.removeLast();
      // the service starts it when the computer does, and this app once more when it opens
      if (!last(Kind::Started, 3 * kMinute) && !last(Kind::Restarted, kMinute))
        add(make(Kind::Restarted));
      return true;
    }
    if (last(Kind::Restarted, kMinute))
      return false;
    add(make(Kind::Started), kSameAgain);
    return true;
  }
  if (message == QStringLiteral("stopped server") || message == QStringLiteral("stopped client")) {
    // the computers go because of this, so they don't need telling
    while (!m_activities.isEmpty() && m_activities.last().kind == Kind::Disconnected &&
           isRecent(m_activities.last(), 5))
      m_activities.removeLast();
    if (!isUpdating() && !last(Kind::Quit, kMinute) && !last(Kind::Stopped, 10))
      add(make(Kind::Stopped));
    return true;
  }
  if (message == QStringLiteral("daemon is stopping")) {
    // the computer is shutting down, which also keeps the core from starting
    while (!m_activities.isEmpty() && isRecent(m_activities.last(), kMinute) &&
           (m_activities.last().kind == Kind::StartFailed || m_activities.last().kind == Kind::Started ||
            m_activities.last().kind == Kind::Restarted))
      m_activities.removeLast();
    if (!isUpdating() && !last(Kind::Quit, kMinute) && !last(Kind::Stopped, kMinute))
      add(make(Kind::Stopped));
    return true;
  }
  if (message == QStringLiteral("started server, waiting for clients") || message == QStringLiteral("started client")) {
    // it did start in the end
    if (!last(Kind::StartFailed, 5 * kMinute))
      return false;
    m_activities.removeIf([this](const Activity &activity) {
      return activity.kind == Kind::StartFailed && isRecent(activity, 5 * kMinute);
    });
    return true;
  }
  if (message.startsWith(QStringLiteral("the app was quit, stopping the core"))) {
    add(make(Kind::Quit));
    return true;
  }
  if (match(R"re(start failed \d+ times, delaying start|(?:failed to start (?:server|client)|cannot listen for clients): .*)re",
            message)
          .hasMatch()) {
    auto activity = make(Kind::StartFailed);
    activity.problem = true;
    add(activity, kSameAgain);
    return true;
  }
  if (const auto m = match(R"re(the app asked for version (\S+) to be installed)re", message); m.hasMatch()) {
    auto activity = make(Kind::Updating);
    activity.detail = m.captured(1);
    add(activity);
    return true;
  }
  if (message == QStringLiteral("started the app again after the update")) {
    if (auto *update = last(Kind::Updating, 15 * kMinute)) {
      update->kind = Kind::Updated;
      update->until = m_now;
      update->line = m_line;
    } else {
      add(make(Kind::Updated));
    }
    return true;
  }
  if (const auto m = match(R"re(couldn't install the update: (.*))re", message); m.hasMatch()) {
    if (!m_activities.isEmpty() && m_activities.last().kind == Kind::Updating)
      m_activities.removeLast();
    auto activity = make(Kind::UpdateFailed);
    activity.detail = m.captured(1);
    activity.problem = true;
    add(activity, kSameAgain);
    return true;
  }
  return false;
}

Activity ActivityLog::make(Kind kind, const QString &computer) const
{
  Activity activity;
  activity.kind = kind;
  activity.time = m_now;
  activity.until = m_now;
  activity.computer = computer;
  activity.line = m_line;
  return activity;
}

void ActivityLog::add(Activity activity, int seconds)
{
  if (seconds > 0 && !m_activities.isEmpty()) {
    auto &previous = m_activities.last();
    if (previous.kind == activity.kind && previous.computer == activity.computer && previous.other == activity.other &&
        previous.problem == activity.problem && isRecent(previous, seconds) &&
        (previous.amount == activity.amount || activity.group() != Activity::Group::Clipboard)) {
      activity.count = previous.count + 1;
      if (activity.kind == Kind::MouseLate || activity.kind == Kind::MouseBusy)
        activity.amount = qMax(activity.amount, previous.amount);
      previous = activity;
      return;
    }
  }
  m_activities.append(activity);
  if (m_activities.size() > kMaxActivities)
    m_activities.removeFirst();
}

void ActivityLog::connected(const QString &computer, bool toServer)
{
  const bool encrypted = m_secured.isValid() && m_secured.secsTo(m_now) <= 10;
  if (toServer)
    m_oldCopy = true;

  // being refused under a name the server still had is over once it's let in
  m_activities.removeIf([&](const Activity &activity) {
    return activity.kind == Kind::NameInUse && activity.computer == computer && isRecent(activity, 5 * kMinute);
  });

  for (auto i = m_activities.size() - 1; i >= 0; --i) {
    auto &activity = m_activities[i];
    // what came before a start has nothing to do with this connection
    const bool start = activity.kind == Kind::Started || activity.kind == Kind::Restarted ||
                       activity.kind == Kind::Updated || activity.kind == Kind::Updating;
    if (toServer && activity.kind == Kind::Unreachable && activity.problem) {
      activity.problem = false;
      activity.until = m_now;
      if (activity.time.secsTo(m_now) < kMinute)
        m_activities.removeAt(i);
      continue;
    }
    if (start && !toServer)
      break;
    if (activity.computer != computer || activity.group() != Activity::Group::Connections)
      continue;
    if (activity.kind == Kind::Connected || activity.kind == Kind::Reconnected)
      break;
    if (activity.kind != Kind::Disconnected)
      continue;
    if (activity.time.secsTo(m_now) > kInterruption)
      break;

    activity.kind = Kind::Reconnected;
    activity.until = m_now;
    activity.encrypted = encrypted;
    m_activities.removeIf([&](const Activity &other) {
      return other.kind == Kind::Unreachable && other.time >= activity.time;
    });
    // one interruption after another reads better as one line
    if (i > 0 && i < m_activities.size() && m_activities[i - 1].kind == Kind::Reconnected &&
        m_activities[i - 1].computer == computer && m_activities[i - 1].until.secsTo(m_activities[i].time) <= kSameAgain) {
      m_activities[i - 1].count++;
      m_activities[i - 1].until = m_now;
      m_activities.removeAt(i);
    }
    return;
  }

  // it connects more than once around a start
  if (!m_activities.isEmpty()) {
    const auto &previous = m_activities.last();
    if ((previous.kind == Kind::Connected || previous.kind == Kind::Reconnected) && previous.computer == computer &&
        isRecent(previous, kSameAgain))
      return;
  }

  auto activity = make(Kind::Connected, computer);
  activity.toServer = toServer;
  activity.encrypted = encrypted;
  add(activity);
}

void ActivityLog::disconnected(const QString &computer, bool toServer)
{
  if (isUpdating())
    return;
  // more than one line can tell of the same departure
  for (auto i = m_activities.crbegin(); i != m_activities.crend(); ++i) {
    if (i->computer != computer)
      continue;
    if (i->kind == Kind::Disconnected)
      return;
    if (i->kind == Kind::Connected || i->kind == Kind::Reconnected)
      break;
  }
  auto activity = make(Kind::Disconnected, computer);
  activity.toServer = toServer;
  add(activity);
}

bool ActivityLog::copied(const QString &computer)
{
  const bool picture = m_picture.isValid() && m_picture.msecsTo(m_now) <= 500;
  m_picture = {};
  if (std::exchange(m_oldCopy, false))
    return false;
  add(make(picture ? Kind::CopiedImage : Kind::Copied, computer), kSameAgain);
  return true;
}

void ActivityLog::dropCopyBefore(int seconds)
{
  if (!m_activities.isEmpty() && m_activities.last().kind == Kind::Copied && isRecent(m_activities.last(), seconds)) {
    if (--m_activities.last().count == 0)
      m_activities.removeLast();
  }
}

bool ActivityLog::isUpdating() const
{
  for (auto i = m_activities.crbegin(); i != m_activities.crend(); ++i) {
    if (i->kind == Kind::Updating)
      return i->time.secsTo(m_now) <= 3 * kMinute;
    if (i->kind == Kind::Updated)
      return i->until.secsTo(m_now) <= kMinute;
  }
  return false;
}

Activity *ActivityLog::last(Kind kind, int seconds)
{
  for (auto i = m_activities.rbegin(); i != m_activities.rend(); ++i) {
    if (i->kind == kind)
      return isRecent(*i, seconds) ? &*i : nullptr;
  }
  return nullptr;
}

bool ActivityLog::isRecent(const Activity &activity, int seconds) const
{
  return activity.until.secsTo(m_now) <= seconds;
}

} // namespace deskflow::gui
