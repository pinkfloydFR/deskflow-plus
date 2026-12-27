/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "ComputerSetupModel.h"
#include "common/Enums.h"
#include "common/Settings.h"

#include <QStringList>
#include <QTimer>
#include <QWidget>

class ComputerLayoutView;
class QLabel;
class QLineEdit;
class QPushButton;
class QRadioButton;
class QStackedWidget;
class ServerConfig;
class ToggleSwitch;

//! The main window's first page: whether sharing works, the computers as they stand, and the one picked
class HomePage : public QWidget
{
  Q_OBJECT

public:
  using ConnectionState = deskflow::core::ConnectionState;
  using CoreMode = Settings::CoreMode;
  using ProcessState = deskflow::core::ProcessState;

  explicit HomePage(ServerConfig &config, QWidget *parent = nullptr);

  void setMode(CoreMode mode);
  void setCoreState(ProcessState process, ConnectionState connection);
  void setClients(const QStringList &clients);
  void setCanStart(bool canStart);
  void setAddress(const QString &address, const QString &toolTip);

  //! Shows the computers and settings as they are now
  void reload();
  void selectComputer(const QString &name);

  QString remoteHost() const;
  void setRemoteHost(const QString &host);

  //! The button that looks for servers, which its results are shown under
  QPushButton *findButton() const
  {
    return m_btnFind;
  }

  //! How long a computer has to connect before it's called unreachable
  static constexpr int kPatience = 12000;

Q_SIGNALS:
  void modeChosen(Settings::CoreMode mode);
  void startRequested();
  void restartRequested();
  void logRequested();
  void renameRequested();
  void findRequested();
  void remoteHostChanged(const QString &host);
  //! Computers were moved, which the server can pick up as it runs
  void computerMoved();
  //! Computers or what's copied between them changed, which the server has to restart for
  void configChanged();

protected:
  void changeEvent(QEvent *event) override;

private:
  QWidget *makeHeader();
  QWidget *makeRoles();
  QWidget *makeServer();
  QWidget *makeClient();
  QWidget *makeAdvice();
  QWidget *makeDetails();
  void updateText();
  void updateStatus();
  void updateDetails();
  void updateCopyPaste();
  void showRoles(bool show);
  bool isRunning() const;
  bool usesExternalConfig() const;
  void setStatus(const char *tone, const QString &title, const QString &note);
  void setAdvice(const QString &computer);

  ServerConfig &m_config;
  ComputerSetupModel m_model;
  CoreMode m_mode = CoreMode::None;
  ProcessState m_process = ProcessState::Stopped;
  ConnectionState m_connection = ConnectionState::Disconnected;
  QStringList m_clients;
  QTimer m_patience;
  bool m_choosingRole = false;
  // what the files switch turns back on
  int m_fileLimit = 0;

  QLabel *m_lblDot = nullptr;
  QLabel *m_lblTitle = nullptr;
  QLabel *m_lblNote = nullptr;
  QPushButton *m_btnRestart = nullptr;
  QPushButton *m_btnStart = nullptr;

  QWidget *m_advice = nullptr;
  QLabel *m_lblAdvice = nullptr;
  QPushButton *m_btnRetry = nullptr;
  QPushButton *m_btnLog = nullptr;

  QStackedWidget *m_pages = nullptr;
  QWidget *m_rolesPage = nullptr;
  QWidget *m_serverPage = nullptr;
  QWidget *m_clientPage = nullptr;
  QWidget *m_details = nullptr;

  QRadioButton *m_rbServer = nullptr;
  QRadioButton *m_rbClient = nullptr;
  QPushButton *m_btnRoleBack = nullptr;

  QLabel *m_lblLayout = nullptr;
  QLabel *m_lblLayoutHint = nullptr;
  QPushButton *m_btnAdd = nullptr;
  ComputerLayoutView *m_view = nullptr;

  QLabel *m_lblServer = nullptr;
  QLabel *m_lblServerHint = nullptr;
  QLineEdit *m_lineHost = nullptr;
  QPushButton *m_btnFind = nullptr;

  QLabel *m_lblName = nullptr;
  QLabel *m_lblState = nullptr;
  QLabel *m_lblScreensLabel = nullptr;
  QLabel *m_lblScreens = nullptr;
  QLabel *m_lblAddressLabel = nullptr;
  QLabel *m_lblAddress = nullptr;
  QLabel *m_lblRoleLabel = nullptr;
  QLabel *m_lblRole = nullptr;
  QPushButton *m_btnRole = nullptr;
  QPushButton *m_btnRename = nullptr;
  QPushButton *m_btnEdit = nullptr;
  QPushButton *m_btnRemove = nullptr;
  QWidget *m_copyPaste = nullptr;
  QLabel *m_lblCopyPaste = nullptr;
  QLabel *m_lblText = nullptr;
  QLabel *m_lblFiles = nullptr;
  QLabel *m_lblFilesNote = nullptr;
  ToggleSwitch *m_swText = nullptr;
  ToggleSwitch *m_swFiles = nullptr;
};
