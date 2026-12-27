/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2025 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QObject>
#include <QTimer>

class QFileSystemWatcher;

namespace deskflow::gui {

//! Follows the lines added to a log, which is renamed and started again once it's large.
//! The file is only open while it's read, as Windows won't rename one that's open.
class FileTail : public QObject
{
  Q_OBJECT

public:
  explicit FileTail(const QString &filePath, QObject *parent = nullptr);
  void setWatchedFile(const QString &filePath);

Q_SIGNALS:
  void newLine(const QString &line);

private Q_SLOTS:
  void readNewLines();

private:
  QString m_filePath;
  QFileSystemWatcher *m_watcher = nullptr;
  QTimer m_poll; //!< the watcher misses a line written within 16 ms of another, and a file that's renamed
  qint64 m_lastPos = 0;
};

} // namespace deskflow::gui
