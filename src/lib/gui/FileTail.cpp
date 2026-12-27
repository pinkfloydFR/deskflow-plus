/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2025 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "FileTail.h"

#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>

namespace deskflow::gui {

FileTail::FileTail(const QString &filePath, QObject *parent) : QObject(parent), m_watcher(new QFileSystemWatcher(this))
{
  connect(m_watcher, &QFileSystemWatcher::fileChanged, this, &FileTail::readNewLines);
  connect(&m_poll, &QTimer::timeout, this, &FileTail::readNewLines);
  m_poll.start(1000);
  setWatchedFile(filePath);
}

void FileTail::setWatchedFile(const QString &filePath)
{
  if (filePath.isEmpty() || m_filePath == filePath)
    return;

  if (!m_filePath.isEmpty())
    m_watcher->removePath(m_filePath);

  m_filePath = filePath;
  m_lastPos = QFileInfo(filePath).size();
  if (!m_watcher->addPath(filePath)) {
    qCritical() << "failed to open file for tail:" << filePath;
    return;
  }
  qDebug() << "starting file tail:" << filePath;
}

void FileTail::readNewLines()
{
  const QFileInfo info(m_filePath);
  if (!info.exists() || info.size() == m_lastPos)
    return;
  // the watcher lets go of a file that's renamed
  if (!m_watcher->files().contains(m_filePath))
    m_watcher->addPath(m_filePath);

  QFile file(m_filePath);
  if (!file.open(QIODevice::ReadOnly))
    return;
  if (file.size() < m_lastPos)
    m_lastPos = 0;
  file.seek(m_lastPos);

  // a line still being written is left for next time
  auto text = file.readAll();
  text.truncate(text.lastIndexOf('\n') + 1);
  m_lastPos += text.size();
  file.close();

  const auto lines = QString::fromUtf8(text).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
  for (auto line : lines) {
    if (line.endsWith(QLatin1Char('\r')))
      line.chop(1);
    Q_EMIT newLine(line);
  }
}

} // namespace deskflow::gui
