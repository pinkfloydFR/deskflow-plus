/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2024 - 2026 Chris Rizzitello <sithord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2012 - 2024 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QMainWindow>
#include <QProcess>
#include <QRegularExpression>
#include <QSystemTrayIcon>
#include <QTimer>
#include <QUrl>

#include "Updater.h"
#include "common/Constants.h"
#include "config/ServerConfig.h"
#include "gui/core/CoreProcess.h"
#include "gui/core/NetworkMonitor.h"
#include "net/Fingerprint.h"
#include "widgets/Sidebar.h"

#ifdef Q_OS_MACOS
#include "gui/OSXHelpers.h"
#endif

class QAction;
class QMenu;
class QLocalServer;

class DeskflowApplication;
class HomePage;
class LogPage;
class QStackedWidget;
class SettingsPage;
class StatusBar;

namespace deskflow::gui::ipc {
class DaemonIpcClient;
}

class MainWindow : public QMainWindow
{
  using ConnectionState = deskflow::core::ConnectionState;
  using CoreMode = Settings::CoreMode;
  using CoreProcess = deskflow::gui::CoreProcess;
  using NetworkMonitor = deskflow::gui::NetworkMonitor;
  using ProcessState = deskflow::core::ProcessState;

  Q_OBJECT

public:
  enum class LogLevel
  {
    Error,
    Info
  };

public:
  explicit MainWindow();
  ~MainWindow() override;

  [[nodiscard]] CoreMode coreMode() const
  {
    return m_coreProcess.mode();
  }
  //! Shows the window, or with background set starts in the tray
  void open(bool background = false);
  ServerConfig &serverConfig()
  {
    return m_serverConfig;
  }

  void hide();

protected:
  void changeEvent(QEvent *e) override;

private:
  void updateText();
  //! The app's name and version, and whether that's the newest
  void updateTitle();

  //! Opens a page, unless the open one has changes the user would rather stay with
  void openPage(Sidebar::Page page);
  SettingsPage *makeSettingsPage(Sidebar::Page page);
  void closeSettingsPage();
  void settingsPageSaved();

  void settingsChanged(const QString &key = QString());
  void serverConfigSaving();
  void coreProcessError(CoreProcess::Error error);
  void installAdminService();
  void updateAdminServiceAction();
#ifdef Q_OS_WIN
  static bool isAdminServiceReady();
#endif
  void coreConnectionStateChanged(ConnectionState state);
  void coreProcessStateChanged(ProcessState state);

  void trayIconActivated(QSystemTrayIcon::ActivationReason reason);
  void addNewClient(const QString &clientName);

  void clearSettings();
  void openAboutDialog();
  void findServers();
  void saveLogs();
  void startCore();
  void stopCore();
  bool saveServerConfig();
  void resetCore();

  void showMyFingerprint();
  void updateSecurityIcon(bool visible);
  void updateNetworkInfo();

  void setCoreMode(CoreMode mode);
  void updateModeControls();
  void updateModeControlLabels();

  void createMenus();
  void setupTrayIcon();
  void applyConfig();
  void setTrayIcon();
  void handleUnrecognisedClient(const QString &clientName);
  void handleConnectionRefused(deskflow::core::ConnectionRefusal reason);
  void handlePeerFingerprint(const QString &fingerprint);
  void handleMissingKeyboardLayouts(const QString &layouts);
  void closeEvent(QCloseEvent *event) override;
  bool maybeHideToTray();
  void secureSocket(bool secureSocket);
  void connectSlots();
  void handleLogLine(const QString &line);
  void updateFingerprintButton();
  void updateComputerName();
  void saveSettings() const;
  //! Read this computer's monitors again, and pass any change on to the running server
  void refreshLocalMonitors();
  void showFileTransferStatus(
      const QString &phase, bool incoming, bool dragged, qulonglong done, qulonglong total, const QString &detail
  );
  void restoreWindow();
  void setupControls();
  void showFirstConnectedMessage();
  void updateStatus();
  void showAndActivate();
  void renameComputer();
  void daemonIpcClientConnectionFailed();
  void toggleCanRunCore(bool enableButtons);
  void remoteHostChanged(const QString &newRemoteHost);
  void updateIpLabel(const QStringList &addresses);
  void updateTimeoutDelay(int newDelay);
  void setHelpFilePath();
  void showHelpViewer() const;

  bool canRunCore() const;

  /**
   * @brief trustedFingerprintDatabase get the FingerprintDatabase for the trusted clients or trusted servers.
   * @return The path to the trusted fingerprint file
   */
  QString trustedFingerprintDatabase() const;

  /**
   * @brief generateCertificate Generate a new certificate
   * @return true when successful
   */
  bool generateCertificate();

  Fingerprint m_fingerprint;

  void serverClientsChanged(const QStringList &clients);

  inline static const auto m_guiSocketName = QString::fromLatin1(kGuiIpcName);
  inline static const auto m_nameRegEx = QRegularExpression(QStringLiteral("^[\\w\\-_\\.]{0,255}$"));

  Updater m_updater{this};
  bool m_secureSocket = false;
  bool m_saveOnExit = true;
  // Quit was chosen from a menu, rather than the window being closed by signing out or an update
  bool m_quitRequested = false;
  bool m_clientErrorVisible = false;
  ServerConfig m_serverConfig;
  // clients the server's connection to is slow, and how many milliseconds a round trip takes
  QMap<QString, int> m_slowConnections;
  // a display change arrives as a burst of signals, so wait for it to settle before reading the monitors
  QTimer *m_monitorsTimer = nullptr;
  deskflow::gui::CoreProcess m_coreProcess;
  QSet<QString> m_ignoredClients;
  bool m_newClientPromptShowing = false;
  QStringList m_clients;
  QStringList m_checkedClients;
  QStringList m_checkedServers;
  QSystemTrayIcon *m_trayIcon = nullptr;
  QLocalServer *m_guiDupeChecker = nullptr;
  deskflow::gui::ipc::DaemonIpcClient *m_daemonIpcClient = nullptr;

  Sidebar *m_sidebar = nullptr;
  QStackedWidget *m_pages = nullptr;
  HomePage *m_home = nullptr;
  LogPage *m_logPage = nullptr;
  // the open page of settings, made when it's opened so it always shows them as they are
  SettingsPage *m_settingsPage = nullptr;
  StatusBar *m_statusBar = nullptr;

  QMenu *m_menuTools = nullptr;

  // what the last check for updates found
  bool m_upToDate = false;
  QString m_newVersion;

  // Window Actions
  QAction *m_actionAbout = nullptr;
  QAction *m_actionMinimize = nullptr;
  QAction *m_actionQuit = nullptr;
  QAction *m_actionTrayQuit = nullptr;
  QAction *m_actionInstallService = nullptr;
  bool m_adminPromptPending = false;
  QAction *m_actionRestore = nullptr;
  QAction *m_actionSettings = nullptr;
  QAction *m_actionStartCore = nullptr;
  QAction *m_actionRestartCore = nullptr;
  QAction *m_actionStopCore = nullptr;
  QAction *m_actionShowHelp = nullptr;
  QAction *m_actionSaveLogs = nullptr;
  QAction *m_actionExportConfig = nullptr;
  QAction *m_actionCheckUpdates = nullptr;

  // Network monitoring
  NetworkMonitor *m_networkMonitor = nullptr;
  QString m_currentIpAddress;

  // Server IP strategy optimization
  QStringList m_serverStartIPs;
  QString m_serverStartSuggestedIP;
  QUrl m_helpPath;
};
