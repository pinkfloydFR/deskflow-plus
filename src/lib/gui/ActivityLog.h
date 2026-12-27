/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

namespace deskflow::gui {

//! Something that happened between the computers, worth telling in plain words
struct Activity
{
  enum class Kind
  {
    Connected,
    Disconnected,
    Reconnected, //!< gone from `time` to `until`
    Unreachable, //!< the server, since `time`
    NameInUse,
    NotTrusted,
    NotInLayout,
    Incompatible,
    Slow, //!< `amount` is the round trip in ms
    MouseLate, //!< the network held the mouse up, `amount` ms at worst
    MouseBusy, //!< this computer did, `amount` ms at worst
    Copied,
    CopiedImage,
    TooLarge, //!< `amount` is the limit in KB
    Files,         //!< `amount` of them, from `computer` to `other`
    FilesReceived, //!< `amount` of them, here
    FilesFailed,
    FilesPaused,
    Started,
    Restarted,
    Stopped,
    Quit,
    StartFailed,
    Updating,
    Updated,
    UpdateFailed
  };
  enum class Group
  {
    Connections,
    Clipboard,
    App
  };

  Kind kind = Kind::Started;
  QDateTime time;
  QDateTime until;
  QString computer; //!< empty for a server whose name isn't known
  QString other;
  QString detail; //!< a version or a reason
  int amount = 0;
  int count = 1;         //!< how many times in a row
  bool toServer = false; //!< `computer` is the server this one connects to
  bool encrypted = false;
  bool problem = false;
  QString line; //!< the log line it was read from

  Group group() const;
};

//! Reads what happened out of the log's technical lines
class ActivityLog : public QObject
{
  Q_OBJECT

public:
  using QObject::QObject;

  void addLine(const QString &line);
  void addLines(const QStringList &lines);

  //! Oldest first
  const QList<Activity> &activities() const
  {
    return m_activities;
  }
  int problemCount() const;

Q_SIGNALS:
  void changed();

private:
  using Kind = Activity::Kind;

  bool read(const QString &line);
  bool readServerLine(const QString &message);
  bool readClientLine(const QString &message);
  bool readFileLine(const QString &message);
  bool readAppLine(const QString &message);

  Activity make(Kind kind, const QString &computer = {}) const;
  //! Adds \p activity, or counts it with the last one when it's the same again within \p seconds
  void add(Activity activity, int seconds = 0);
  void connected(const QString &computer, bool toServer);
  void disconnected(const QString &computer, bool toServer);
  bool copied(const QString &computer);
  //! Drops the news of a copy that turned out to be files
  void dropCopyBefore(int seconds);
  bool isUpdating() const;
  Activity *last(Kind kind, int seconds);
  bool isRecent(const Activity &activity, int seconds) const;

  QList<Activity> m_activities;
  QDateTime m_now; //!< when the line being read was written
  QString m_line;
  QString m_server;
  QDateTime m_secured;
  QDateTime m_picture;
  bool m_oldCopy = false; //!< what's on the clipboard after a start or a connection is shared again
};

} // namespace deskflow::gui
