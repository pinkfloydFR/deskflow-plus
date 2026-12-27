/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QDateTime>
#include <QWidget>

class QFrame;
class QLabel;
class QPushButton;

//! Help and tools, as a page of the main window: updates, admin windows, the server's configuration and help
class ToolsPage : public QWidget
{
  Q_OBJECT

public:
  explicit ToolsPage(QWidget *parent = nullptr);

  //! The app's name and version
  void setVersion(const QString &version);

  void setUpToDate();
  void setUpdateAvailable(const QString &version);
  void setCheckFailed(const QString &reason);

  //! Whether the service that controls admin windows is in place
  void setAdminWindows(bool supported);
  //! Only a server has a configuration to export
  void setServer(bool isServer);

Q_SIGNALS:
  void checkRequested();
  void installRequested();
  void adminWindowsRequested();
  void exportRequested();
  void helpRequested();
  void aboutRequested();
  void quitRequested();

protected:
  void changeEvent(QEvent *event) override;

private:
  enum class UpdateState
  {
    Unknown,
    Checking,
    UpToDate,
    Available,
    Failed
  };

  //! What there is, what it's for, and the button that does it
  struct Row
  {
    QFrame *frame = nullptr;
    QLabel *icon = nullptr;
    QLabel *title = nullptr;
    QLabel *note = nullptr;
    QPushButton *button = nullptr;
  };

  Row makeRow(QWidget *parent);
  void setUpdateState(UpdateState state);
  void updateButtonClicked();
  void updateText();
  void updateIcons();

  QLabel *m_lblTitle = nullptr;
  QLabel *m_lblNote = nullptr;
  Row m_update;
  Row m_admin;
  Row m_export;
  Row m_help;
  QPushButton *m_btnAbout = nullptr;
  QPushButton *m_btnQuit = nullptr;

  QString m_version;
  QString m_newVersion;
  QString m_failure;
  QDateTime m_checked;
  UpdateState m_updateState = UpdateState::Unknown;
  bool m_adminWindows = false;
};
