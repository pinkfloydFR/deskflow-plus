/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2024 - 2026 Chris Rizzitello <sithord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2012 - 2024 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "MainWindow.h"

#include "Diagnostic.h"
#include "HomePage.h"
#include "SettingsPage.h"
#include "StyleUtils.h"

#include "dialogs/AboutDialog.h"
#include "dialogs/ClientConfigDialog.h"
#include "dialogs/FingerprintDialog.h"
#include "dialogs/HelpDialog.h"
#include "dialogs/ServerConfigDialog.h"
#include "dialogs/SettingsDialog.h"

#include "common/Discovery.h"
#include "common/PlatformInfo.h"
#include "common/Settings.h"
#include "common/UrlConstants.h"
#include "common/VersionInfo.h"
#include "gui/Messages.h"
#include "gui/TlsUtility.h"
#include "gui/core/CoreProcess.h"
#include "gui/ipc/DaemonIpcClient.h"
#include "gui/widgets/LogPage.h"
#include "gui/widgets/ToolsPage.h"
#include "net/FingerprintDatabase.h"
#include "widgets/StatusBar.h"

#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLocalServer>
#include <QLocalSocket>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkInterface>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QSaveFile>
#include <QScrollBar>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTextStream>
#include <QToolTip>

#include <algorithm>
#include <memory>

#ifdef Q_OS_WIN
#include <windows.h>
#include <shellapi.h>
#endif

#if defined(Q_OS_MACOS)
#include <ApplicationServices/ApplicationServices.h>
#endif

using namespace deskflow::gui;

MainWindow::MainWindow()
    : m_coreProcess(m_serverConfig),
      m_trayIcon{new QSystemTrayIcon(this)},
      m_guiDupeChecker{new QLocalServer(this)},
      m_daemonIpcClient{new ipc::DaemonIpcClient(this)},
      m_sidebar{new Sidebar(this)},
      m_pages{new QStackedWidget(this)},
      m_home{new HomePage(m_serverConfig, this)},
      m_logPage{new LogPage(this)},
      m_toolsPage{new ToolsPage(this)},
      m_statusBar{new StatusBar(this)},
      m_actionAbout{new QAction(this)},
      m_actionMinimize{new QAction(this)},
      m_actionQuit{new QAction(this)},
      m_actionTrayQuit{new QAction(this)},
      m_actionInstallService{new QAction(this)},
      m_actionRestore{new QAction(this)},
      m_actionSettings{new QAction(this)},
      m_actionStartCore{new QAction(this)},
      m_actionRestartCore{new QAction(this)},
      m_actionStopCore{new QAction(this)},
      m_actionShowHelp{new QAction(this)},
      m_actionCheckUpdates{new QAction(this)},
      m_networkMonitor{new NetworkMonitor(this)}
{
  setWindowIcon(QIcon::fromTheme(kRevFqdnName));

  // Setup Actions
  m_actionAbout->setMenuRole(QAction::AboutRole);
  m_actionAbout->setIcon(QIcon::fromTheme(QIcon::ThemeIcon::HelpAbout));

  m_actionMinimize->setIcon(QIcon::fromTheme(QStringLiteral("window-minimize-pip")));
  m_actionRestore->setIcon(QIcon::fromTheme(QStringLiteral("window-restore-pip")));

  if (!deskflow::platform::isWindows()) {
    m_actionQuit->setShortcut(QKeySequence::Quit);
    m_actionTrayQuit->setShortcut(QKeySequence::Quit);
  }

  m_actionQuit->setIcon(QIcon::fromTheme("application-exit"));
  m_actionQuit->setMenuRole(QAction::QuitRole);

  m_actionTrayQuit->setIcon(QIcon::fromTheme("application-exit"));
  m_actionTrayQuit->setMenuRole(QAction::NoRole);

  m_actionSettings->setIcon(QIcon::fromTheme(QStringLiteral("configure")));
  m_actionSettings->setMenuRole(QAction::PreferencesRole);
  m_actionSettings->setShortcut(QKeySequence::Preferences);

  m_actionStartCore->setIcon(QIcon::fromTheme(QStringLiteral("system-run")));
  m_actionStartCore->setMenuRole(QAction::NoRole);

  m_actionRestartCore->setVisible(false);
  m_actionRestartCore->setIcon(QIcon::fromTheme(QStringLiteral("view-refresh")));
  m_actionRestartCore->setMenuRole(QAction::NoRole);

  m_actionStopCore->setIcon(QIcon::fromTheme(QIcon::ThemeIcon::ProcessStop));
  m_actionStopCore->setMenuRole(QAction::NoRole);

  m_actionShowHelp->setIcon(QIcon::fromTheme(QStringLiteral("question")));
  m_actionShowHelp->setMenuRole(QAction::NoRole);
  m_actionShowHelp->setShortcut(QKeySequence::HelpContents);

  m_actionCheckUpdates->setIcon(QIcon::fromTheme(QStringLiteral("view-refresh")));
  m_actionCheckUpdates->setMenuRole(QAction::NoRole);

  // Setup the Instance Checking
  // In case of a previous crash remove first
  QLocalServer::removeServer(m_guiSocketName);
  m_guiDupeChecker->listen(m_guiSocketName);

  createMenus();
  setupControls();
  updateText();
  updateTitle();
  connectSlots();
  setupTrayIcon();
  updateComputerName();
  setHelpFilePath();

  qDebug().noquote() << "active settings path:" << Settings::settingsPath();

  // Force generation of a certificate on the host
  if (TlsUtility::isEnabled()) {
    if (Settings::value(Settings::Security::KeySize).toInt() < 2048) {
      QMessageBox::information(
          this, kDisplayName,
          tr("Your current TLS key is smaller than the minimum allowed size, A new key 2048-bit key will be generated.")
      );
      Settings::setValue(Settings::Security::KeySize, 2048);
    }
    if (!TlsUtility::isCertValid()) {
      generateCertificate();
    } else {
      m_fingerprint = {QCryptographicHash::Sha256, TlsUtility::certFingerprint()};
    }
  }

  applyConfig();
  m_statusBar->setSecurityIcon(TlsUtility::isEnabled());
  restoreWindow();

#ifdef Q_OS_MACOS
  // Route native quits (Cmd+Q / Apple menu Quit / Dock "Quit") to the usual close-to-tray decision instead.
  installQuitHandler([this] { return !maybeHideToTray(); });
#endif
}
MainWindow::~MainWindow()
{
  // Stop network monitoring
  if (m_networkMonitor) {
    m_networkMonitor->stopMonitoring();
  }

  m_guiDupeChecker->close();
  m_coreProcess.cleanup();
}

void MainWindow::restoreWindow()
{
  auto geometry = Settings::value(Settings::Gui::WindowGeometry).toRect();
  // smaller than it can be is from before the window had a menu and pages
  if (!geometry.isValid() || geometry.width() < minimumWidth() || geometry.height() < minimumHeight()) {
    const auto centre = geometry.center();
    const bool hadPlace = geometry.isValid();
    geometry.setSize(QSize(1120, 740));
    geometry.moveCenter(hadPlace ? centre : QGuiApplication::primaryScreen()->availableGeometry().center());
  }

  const auto *screen = QGuiApplication::screenAt(geometry.center());
  const auto available = (screen ? screen : QGuiApplication::primaryScreen())->availableGeometry();
  if (!available.contains(geometry)) {
    // the whole window on the screen, with room for its title bar
    const auto room = available.adjusted(8, 40, -8, -8);
    geometry.setSize(geometry.size().boundedTo(room.size()));
    if (!screen)
      geometry.moveCenter(room.center());
    geometry.moveLeft(std::clamp(geometry.left(), room.left(), room.right() - geometry.width() + 1));
    geometry.moveTop(std::clamp(geometry.top(), room.top(), room.bottom() - geometry.height() + 1));
  }
  setGeometry(geometry);
}

void MainWindow::setupControls()
{
  secureSocket(false);

  if (Settings::value(Settings::Core::LastVersion).toString() != kVersion) {
    Settings::setValue(Settings::Core::LastVersion, kVersion);
  }

  m_pages->addWidget(m_home);
  m_pages->addWidget(m_logPage);
  m_pages->addWidget(m_toolsPage);

  auto *central = new QWidget(this);
  auto *layout = new QHBoxLayout(central);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(0);
  layout->addWidget(m_sidebar);
  layout->addWidget(m_pages, 1);
  setCentralWidget(central);
  setMinimumSize(940, 600);

  m_statusBar->setSizeGripEnabled(false);
  setStatusBar(m_statusBar);
}

//////////////////////////////////////////////////////////////////////////////
// Begin slots
//////////////////////////////////////////////////////////////////////////////

// remember: using queued connection allows the render loop to run before
// executing the slot. the default is to instantly call the slot when the
// signal is emitted from the thread that owns the receiver's object.
void MainWindow::connectSlots()
{
  connect(Settings::instance(), &Settings::serverSettingsChanged, this, &MainWindow::serverConfigSaving);
  connect(Settings::instance(), &Settings::settingsChanged, this, &MainWindow::settingsChanged);

  connect(&m_coreProcess, &CoreProcess::error, this, &MainWindow::coreProcessError);
  connect(&m_coreProcess, &CoreProcess::logLine, this, &MainWindow::handleLogLine);
  connect(&m_coreProcess, &CoreProcess::logHistory, m_logPage, &LogPage::addHistory);
  connect(
      &m_coreProcess, &CoreProcess::processStateChanged, this, &MainWindow::coreProcessStateChanged,
      Qt::QueuedConnection
  );
  connect(&m_coreProcess, &CoreProcess::connectionStateChanged, this, &MainWindow::coreConnectionStateChanged);
  connect(&m_coreProcess, &CoreProcess::secureSocket, this, &MainWindow::secureSocket);
  connect(
      &m_coreProcess, &CoreProcess::daemonIpcClientConnectionFailed, this, &MainWindow::daemonIpcClientConnectionFailed
  );
  connect(&m_coreProcess, &CoreProcess::securityLevelChanged, m_statusBar, &StatusBar::setSecurityLevel);

  connect(m_actionAbout, &QAction::triggered, this, &MainWindow::openAboutDialog);
  // one check at a time, however often the entry is clicked
  connect(m_actionCheckUpdates, &QAction::triggered, this, [this] {
    m_actionCheckUpdates->setEnabled(false);
    m_updater.checkNow(this);
  });
  connect(&m_updater, &Updater::checkFinished, this, [this] { m_actionCheckUpdates->setEnabled(true); });
  connect(m_trayIcon, &QSystemTrayIcon::messageClicked, this, [this] {
    if (m_adminPromptPending) {
      m_adminPromptPending = false;
      installAdminService();
    }
  });
  connect(m_actionMinimize, &QAction::triggered, this, &MainWindow::hide);

  // quitting from the menu means it: the mouse and keyboard stop being shared too
  const auto quit = [this] {
    m_quitRequested = true;
    close();
  };
  connect(m_actionQuit, &QAction::triggered, this, quit);
  connect(m_actionTrayQuit, &QAction::triggered, this, quit);
  connect(m_actionRestore, &QAction::triggered, this, &MainWindow::showAndActivate);
  connect(m_actionSettings, &QAction::triggered, this, [this] { openPage(Sidebar::Page::Application); });
  connect(m_actionStartCore, &QAction::triggered, this, &MainWindow::startCore);
  connect(m_actionRestartCore, &QAction::triggered, this, &MainWindow::resetCore);
  connect(m_actionStopCore, &QAction::triggered, this, &MainWindow::stopCore);
  connect(m_actionShowHelp, &QAction::triggered, this, &MainWindow::showHelpViewer);

  // Mac os tray will only show a menu
  if (!deskflow::platform::isMac())
    connect(m_trayIcon, &QSystemTrayIcon::activated, this, &MainWindow::trayIconActivated);

  connect(&m_coreProcess, &CoreProcess::connectedClientsChanged, this, &MainWindow::serverClientsChanged);
  connect(&m_coreProcess, &CoreProcess::unrecognisedClient, this, &MainWindow::handleUnrecognisedClient);
  connect(&m_coreProcess, &CoreProcess::connectionRefused, this, &MainWindow::handleConnectionRefused);
  connect(&m_coreProcess, &CoreProcess::retryIn, this, &MainWindow::updateTimeoutDelay);
  connect(&m_coreProcess, &CoreProcess::peerFingerprint, this, &MainWindow::handlePeerFingerprint);
  connect(&m_coreProcess, &CoreProcess::missingKeyboardLayouts, this, &MainWindow::handleMissingKeyboardLayouts);
  connect(&m_coreProcess, &CoreProcess::fileTransferStatus, this, &MainWindow::showFileTransferStatus);
  connect(&m_coreProcess, &CoreProcess::connectionSpeed, this, [this](const QString &name, bool slow, int ms) {
    if (slow)
      m_slowConnections.insert(name, ms);
    else
      m_slowConnections.remove(name);
    m_statusBar->setSlowConnections(m_slowConnections);
  });
  connect(&m_coreProcess, &CoreProcess::computerShape, this, [this](const QString &name, const QList<QRect> &monitors) {
    // the client's real arrangement is kept, so the layout shows it even once it has disconnected
    if (m_serverConfig.updateComputerMonitors(name, monitors)) {
      m_serverConfig.commit();
      m_home->reload();
      // the layout may now link differently, so the running server picks it up straight away
      m_coreProcess.reloadServerConfig();
    }
  });

  connect(m_sidebar, &Sidebar::pageRequested, this, &MainWindow::openPage);
  connect(m_sidebar, &Sidebar::sharingToggled, this, [this](bool on) { on ? startCore() : stopCore(); });

  connect(m_home, &HomePage::modeChosen, this, &MainWindow::setCoreMode);
  connect(m_home, &HomePage::startRequested, this, &MainWindow::startCore);
  connect(m_home, &HomePage::restartRequested, this, &MainWindow::resetCore);
  connect(m_home, &HomePage::logRequested, this, [this] { openPage(Sidebar::Page::Log); });
  connect(m_home, &HomePage::renameRequested, this, &MainWindow::renameComputer);
  connect(m_home, &HomePage::findRequested, this, &MainWindow::findServers);
  connect(m_home, &HomePage::remoteHostChanged, this, &MainWindow::remoteHostChanged);
  connect(m_home, &HomePage::computerMoved, this, [this] {
    m_serverConfig.commit();
    // the running server follows along without its clients noticing
    m_coreProcess.reloadServerConfig();
  });
  connect(m_home, &HomePage::configChanged, this, [this] {
    m_serverConfig.commitAndTidy();
    if (m_coreProcess.isStarted())
      m_coreProcess.restart();
  });
  connect(m_logPage, &LogPage::saveRequested, this, &MainWindow::saveLogs);

  // the page itself shows what the check finds
  connect(m_toolsPage, &ToolsPage::checkRequested, this, [this] { m_updater.checkNow(nullptr); });
  connect(m_toolsPage, &ToolsPage::installRequested, this, [this] { m_updater.offerUpdate(this); });
  connect(m_toolsPage, &ToolsPage::adminWindowsRequested, this, &MainWindow::installAdminService);
  connect(m_toolsPage, &ToolsPage::exportRequested, this, &MainWindow::saveServerConfig);
  connect(m_toolsPage, &ToolsPage::helpRequested, this, &MainWindow::showHelpViewer);
  connect(m_toolsPage, &ToolsPage::aboutRequested, this, &MainWindow::openAboutDialog);
  connect(m_toolsPage, &ToolsPage::quitRequested, m_actionQuit, &QAction::trigger);
  connect(&m_updater, &Updater::updateFound, m_toolsPage, &ToolsPage::setUpdateAvailable);
  connect(&m_updater, &Updater::upToDate, m_toolsPage, &ToolsPage::setUpToDate);
  connect(&m_updater, &Updater::checkFailed, m_toolsPage, &ToolsPage::setCheckFailed);

  connect(m_statusBar, &StatusBar::requestShowMyFingerprints, this, &MainWindow::showMyFingerprint);
  connect(m_statusBar, &StatusBar::requestUpdateVersion, this, [this] { m_updater.offerUpdate(this); });
  connect(&m_updater, &Updater::updateFound, m_statusBar, &StatusBar::updateFound);
  connect(&m_updater, &Updater::updateFound, this, [this](const QString &version) {
    m_newVersion = version;
    updateTitle();
  });
  connect(&m_updater, &Updater::upToDate, this, [this] {
    m_upToDate = true;
    m_newVersion.clear();
    updateTitle();
  });
  // quits as it would from the menu, rather than going to the tray and making setup wait
  connect(&m_updater, &Updater::installerStarted, this, &MainWindow::close, Qt::QueuedConnection);

  connect(m_guiDupeChecker, &QLocalServer::newConnection, this, &MainWindow::showAndActivate);

  connect(m_networkMonitor, &NetworkMonitor::ipAddressesChanged, this, &MainWindow::updateIpLabel);

  // this computer's monitors are read when the settings load, which at sign-in can be before they are all up,
  // and they can be plugged in, switched off or rearranged at any time after
  m_monitorsTimer = new QTimer(this);
  m_monitorsTimer->setSingleShot(true);
  m_monitorsTimer->setInterval(1000);
  connect(m_monitorsTimer, &QTimer::timeout, this, &MainWindow::refreshLocalMonitors);
  const auto watchScreen = [this](const QScreen *screen) {
    connect(screen, &QScreen::geometryChanged, m_monitorsTimer, qOverload<>(&QTimer::start));
  };
  for (const auto *screen : QGuiApplication::screens())
    watchScreen(screen);
  connect(qApp, &QGuiApplication::screenAdded, this, [this, watchScreen](const QScreen *screen) {
    watchScreen(screen);
    m_monitorsTimer->start();
  });
  connect(qApp, &QGuiApplication::screenRemoved, m_monitorsTimer, qOverload<>(&QTimer::start));
  connect(qApp, &QGuiApplication::primaryScreenChanged, m_monitorsTimer, qOverload<>(&QTimer::start));
  // and once shortly after starting, for a monitor that woke without the app being told
  QTimer::singleShot(10000, this, &MainWindow::refreshLocalMonitors);
}

void MainWindow::openPage(Sidebar::Page page)
{
  if (m_settingsPage && !m_settingsPage->canLeave())
    return;
  closeSettingsPage();

  m_sidebar->setCurrent(page);
  switch (page) {
  case Sidebar::Page::Screens:
    m_home->reload();
    m_pages->setCurrentWidget(m_home);
    break;
  case Sidebar::Page::Log:
    m_pages->setCurrentWidget(m_logPage);
    break;
  case Sidebar::Page::Tools:
    updateAdminServiceAction();
    m_pages->setCurrentWidget(m_toolsPage);
    break;
  default:
    m_settingsPage = makeSettingsPage(page);
    m_pages->addWidget(m_settingsPage);
    m_pages->setCurrentWidget(m_settingsPage);
    break;
  }
}

SettingsPage *MainWindow::makeSettingsPage(Sidebar::Page page)
{
  using Section = ServerConfigDialog::Section;
  const bool isServer = m_coreProcess.mode() == CoreMode::Server;

  QString title;
  QString note;
  switch (page) {
  case Sidebar::Page::Clipboard:
    title = tr("Copy and paste");
    note = tr("What's copied on one computer can be pasted on the others.");
    break;
  case Sidebar::Page::Hotkeys:
    title = tr("Hotkeys");
    note = tr("Keys that switch computers or press other keys, whichever computer is in use.");
    break;
  case Sidebar::Page::Input:
    title = tr("Mouse and keyboard");
    note = isServer ? tr("How the mouse goes from one computer to another.")
                    : tr("How this computer follows the server's mouse and keyboard.");
    break;
  case Sidebar::Page::Network:
    title = tr("Network and security");
    note = tr("How the computers find each other, and how what's sent between them is protected.");
    break;
  default:
    title = tr("Application");
    note = tr("How %1 looks, starts and updates on this computer.").arg(kDisplayName);
    break;
  }

  auto *settingsPage = new SettingsPage(title, note, m_pages);
  const auto addServerSection = [this, settingsPage](Section section) {
    auto *dialog = new ServerConfigDialog(settingsPage, m_serverConfig);
    dialog->showOnly(section);
    settingsPage->addDialog(dialog);
  };
  const auto makeSettings = [this, settingsPage] {
    auto *dialog = new SettingsDialog(settingsPage, m_serverConfig);
    connect(dialog, &SettingsDialog::requestRemoveAllSettings, this, &MainWindow::clearSettings);
    connect(dialog, &SettingsDialog::requestUpdateCheck, this, [this] { m_updater.checkNow(this); });
    connect(&m_updater, &Updater::checkFinished, dialog, &SettingsDialog::updateCheckFinished);
    return dialog;
  };

  switch (page) {
  case Sidebar::Page::Clipboard:
    addServerSection(Section::Clipboard);
    break;
  case Sidebar::Page::Hotkeys:
    addServerSection(Section::Hotkeys);
    break;
  case Sidebar::Page::Input:
    if (isServer)
      addServerSection(Section::Switching);
    else
      settingsPage->addDialog(new ClientConfigDialog(settingsPage));
    break;
  case Sidebar::Page::Network: {
    auto *dialog = makeSettings();
    dialog->showNetworkOnly();
    settingsPage->addDialog(dialog);
    if (isServer)
      addServerSection(Section::Network);
    break;
  }
  default: {
    auto *dialog = makeSettings();
    dialog->hideNetwork();
    settingsPage->addDialog(dialog);
    break;
  }
  }

  connect(settingsPage, &SettingsPage::saved, this, &MainWindow::settingsPageSaved);
  return settingsPage;
}

void MainWindow::closeSettingsPage()
{
  if (!m_settingsPage)
    return;
  m_pages->removeWidget(m_settingsPage);
  m_settingsPage->hide();
  m_settingsPage->deleteLater();
  m_settingsPage = nullptr;
}

void MainWindow::settingsPageSaved()
{
  Settings::save();
  applyConfig();
  if (m_coreProcess.isStarted())
    m_coreProcess.restart();

  // saving closes the dialogs in the page, so it's made anew, unless it was saved to go to another page
  QTimer::singleShot(0, this, [this, page = QPointer(m_settingsPage)] {
    if (page && page == m_settingsPage)
      openPage(m_sidebar->current());
  });
}

void MainWindow::updateTitle()
{
  auto version = QString::fromLatin1(kVersion);
  // the fourth number counts the commits since the release, of which there are none in a release
  if (version.count(QLatin1Char('.')) == 3 && version.endsWith(QStringLiteral(".0")))
    version.chop(2);

  auto title = QStringLiteral("%1 %2").arg(kDisplayName, version);
  m_toolsPage->setVersion(title);
  if (!m_newVersion.isEmpty())
    title = tr("%1 (%2 available)").arg(title, m_newVersion);
  else if (m_upToDate)
    title = tr("%1 (up to date)").arg(title);
  setWindowTitle(title);
}

void MainWindow::settingsChanged(const QString &key)
{
  if (key == Settings::Log::Level) {
    m_coreProcess.applyLogLevel();
    return;
  }

  if (key == Settings::Core::ComputerName)
    updateComputerName();

  if ((key == Settings::Security::Certificate) || (key == Settings::Security::KeySize) ||
      (key == Settings::Security::TlsEnabled) || (key == Settings::Security::CheckPeers)) {
    if (TlsUtility::isEnabled()) {
      if (!TlsUtility::isCertValid()) {
        qWarning() << tr("invalid certificate, generating a new one");
        TlsUtility::generateCertificate();
      }
      m_fingerprint = {QCryptographicHash::Sha256, TlsUtility::certFingerprint()};
      updateFingerprintButton();
    }
    updateSecurityIcon(m_statusBar->securityIconVisible());
    return;
  }
}

void MainWindow::serverConfigSaving()
{
  m_serverConfig.commit();
}

void MainWindow::trayIconActivated(QSystemTrayIcon::ActivationReason reason)
{
  if (reason != QSystemTrayIcon::Trigger)
    return;
  isVisible() ? hide() : showAndActivate();
}

void MainWindow::coreProcessError(CoreProcess::Error error)
{
  if (error == CoreProcess::Error::AddressMissing) {
    const auto text = tr("Please enter the hostname or IP address of the other computer.");
    if (isVisible())
      QMessageBox::warning(this, tr("Address missing"), text);
    else
      m_trayIcon->showMessage(tr("Address missing"), text, QSystemTrayIcon::Warning);
  } else if (error == CoreProcess::Error::StartFailed) {
    auto message = tr("The Core executable could not be started.\n"
                      "Please check if you have sufficient permissions to run %1.")
                       .arg(kCoreBinName);

    if (Settings::value(Settings::Core::CoreMode) == Settings::CoreMode::Server) {
      const auto mode =
          Settings::value(Settings::Server::ExternalConfigFile).toBool() ? tr("read") : tr("read and write");
      message.append(tr("\nAdditionally, check you are able to %1 the server config file: %2")
                         .arg(mode, Settings::serverConfigFile()));
    }
    // stay in the tray when the window is hidden (e.g. server not reachable at startup)
    if (isVisible())
      QMessageBox::warning(this, kDisplayName, message);
    else
      m_trayIcon->showMessage(kDisplayName, message, QSystemTrayIcon::Warning);
  }
}

#ifdef Q_OS_WIN
static const wchar_t *const kAdminServiceName = L"DeskflowPlus";

// true when the service exists AND points to the daemon sitting next to this application
// (the daemon and the GUI must be the same build, or the daemon refuses the connection)
bool MainWindow::isAdminServiceReady()
{
  const auto mgr = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
  if (!mgr)
    return false;
  const auto svc = OpenServiceW(mgr, kAdminServiceName, SERVICE_QUERY_CONFIG | SERVICE_QUERY_STATUS);
  bool ready = false;
  if (svc) {
    DWORD needed = 0;
    QueryServiceConfigW(svc, nullptr, 0, &needed);
    if (needed > 0) {
      QByteArray buffer(static_cast<qsizetype>(needed), 0);
      const auto config = reinterpret_cast<LPQUERY_SERVICE_CONFIGW>(buffer.data());
      if (QueryServiceConfigW(svc, config, needed, &needed) && config->lpBinaryPathName) {
        auto path = QString::fromWCharArray(config->lpBinaryPathName).remove('"').trimmed();
        const auto ours = QDir::toNativeSeparators(QCoreApplication::applicationDirPath() + "/deskflow-daemon.exe");
        ready = path.compare(ours, Qt::CaseInsensitive) == 0;
      }
    }
    CloseServiceHandle(svc);
  }
  CloseServiceHandle(mgr);
  return ready;
}
#endif

void MainWindow::updateAdminServiceAction()
{
#ifdef Q_OS_WIN
  // a green check once the service is in place, otherwise the entry that sets it up
  const bool ready = isAdminServiceReady();
  m_toolsPage->setAdminWindows(ready);
  m_actionInstallService->setEnabled(!ready);
  m_actionInstallService->setText(ready ? tr("\u2705 Admin windows supported") : tr("Enable &admin windows support…"));
#endif
}

void MainWindow::installAdminService()
{
#ifdef Q_OS_WIN
  const auto daemon = QDir::toNativeSeparators(QCoreApplication::applicationDirPath() + "/deskflow-daemon.exe");
  if (!QFile::exists(daemon)) {
    QMessageBox::warning(this, kDisplayName, tr("deskflow-daemon.exe was not found next to the application."));
    return;
  }

  const auto answer = QMessageBox::question(
      this, kDisplayName,
      tr("Windows only lets a background service control admin windows (disk cleanup, UAC prompts...).\n\n"
         "Install or update the %1 background service now? Windows will ask for administrator permission once.")
          .arg(kDisplayName)
  );
  if (answer != QMessageBox::Yes)
    return;

  const auto name = QString::fromWCharArray(kAdminServiceName);
  const auto scriptPath = QDir::toNativeSeparators(QDir::temp().filePath("deskflowplus-service.cmd"));
  {
    QFile script(scriptPath);
    if (!script.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
      QMessageBox::warning(this, kDisplayName, tr("Could not prepare the service installation."));
      return;
    }
    const auto text = QStringLiteral(
                          "@echo off\r\n"
                          "sc stop %1 >nul 2>&1\r\n"
                          "timeout /t 3 /nobreak >nul\r\n"
                          "sc query %1 >nul 2>&1\r\n"
                          "if errorlevel 1 (\r\n"
                          "  sc create %1 binPath= \"\\\"%2\\\"\" start= auto DisplayName= \"%3\"\r\n"
                          ") else (\r\n"
                          "  sc config %1 binPath= \"\\\"%2\\\"\" start= auto DisplayName= \"%3\"\r\n"
                          ")\r\n"
                          "sc failure %1 reset= 86400 actions= restart/1000/restart/1000//\r\n"
                          "sc start %1\r\n"
    )
                          .arg(name, daemon, kDisplayName);
    script.write(text.toLocal8Bit());
  }

  SHELLEXECUTEINFOW info{};
  info.cbSize = sizeof(info);
  info.fMask = SEE_MASK_NOCLOSEPROCESS;
  info.lpVerb = L"runas";
  info.lpFile = L"cmd.exe";
  const auto wargs = QStringLiteral("/c \"\"%1\"\"").arg(scriptPath).toStdWString();
  info.lpParameters = wargs.c_str();
  info.nShow = SW_HIDE;
  if (!ShellExecuteExW(&info) || !info.hProcess) {
    qWarning("admin service installation was cancelled or failed to launch");
    return;
  }
  WaitForSingleObject(info.hProcess, 40000);
  CloseHandle(info.hProcess);
  QFile::remove(scriptPath);

  if (!isAdminServiceReady()) {
    QMessageBox::warning(this, kDisplayName, tr("The background service could not be installed."));
    return;
  }

  Settings::setValue(Settings::Core::ProcessMode, Settings::ProcessMode::Service);
  Settings::setValue(Settings::Daemon::Elevate, true);
  updateAdminServiceAction();
  m_coreProcess.restart();
  m_trayIcon->showMessage(
      kDisplayName, tr("Background service installed: admin windows are now supported."), QSystemTrayIcon::Information
  );
#endif
}

void MainWindow::startCore()
{
  // Save current IP state when server starts
  if (m_coreProcess.mode() == CoreMode::Server && Settings::value(Settings::Core::Interface).toString().isEmpty()) {
    m_serverStartIPs = NetworkMonitor::validAddresses();
    m_serverStartSuggestedIP = m_serverStartIPs.isEmpty() ? "" : m_serverStartIPs.first();
  }

  m_actionStartCore->setVisible(false);
  m_actionRestartCore->setVisible(true);
  m_coreProcess.start();
}

void MainWindow::stopCore()
{
  qDebug() << "stopping core process";
  m_coreProcess.stop();
  m_actionStartCore->setVisible(true);
  m_actionRestartCore->setVisible(false);
}

void MainWindow::clearSettings()
{
  qDebug() << "clearing settings";

  m_networkMonitor->stopMonitoring();

  disconnect(&m_coreProcess, nullptr, this, nullptr);
  disconnect(&m_updater, nullptr, this, nullptr);
  disconnect(m_guiDupeChecker, nullptr, this, nullptr);
  disconnect(m_trayIcon, nullptr, this, nullptr);

  m_coreProcess.stop();
  m_coreProcess.clearSettings();

  m_saveOnExit = false;
  diagnostic::clearSettings(true);
}

bool MainWindow::saveServerConfig()
{
  QString fileName = QFileDialog::getSaveFileName(this, tr("Save server configuration as..."));

  if (!fileName.isEmpty() && !m_serverConfig.save(fileName)) {
    QMessageBox::warning(this, tr("Save failed"), tr("Could not save server configuration to file."));
    return true;
  }

  return false;
}

void MainWindow::openAboutDialog()
{
  AboutDialog about(this);
  about.exec();
}

void MainWindow::findServers()
{
  using deskflow::discovery::Server;
  m_home->findButton()->setEnabled(false);
  m_home->findButton()->setText(tr("Looking..."));

  const auto port = static_cast<quint16>(Settings::value(Settings::Core::Port).toInt());
  auto *finder = new deskflow::discovery::Finder(this);
  connect(finder, &deskflow::discovery::Finder::finished, this, [this, finder, port](const QList<Server> &servers) {
    finder->deleteLater();
    m_home->findButton()->setEnabled(true);
    m_home->findButton()->setText(tr("Find..."));

    const auto below = m_home->findButton()->mapToGlobal(QPoint(0, m_home->findButton()->height()));
    if (servers.isEmpty()) {
      QToolTip::showText(
          below, tr("No %1 servers answered on this network. Check that the server is running.").arg(kDisplayName),
          m_home->findButton()
      );
      return;
    }

    QMenu menu(this);
    for (const auto &server : servers) {
      // the name, and the address in case the name can't be looked up
      auto connectTo = QStringLiteral("%1, %2").arg(server.name, server.address.toString());
      if (server.port != port)
        connectTo = QStringLiteral("%1:%3, %2:%3").arg(server.name, server.address.toString()).arg(server.port);
      const auto *action = menu.addAction(QStringLiteral("%1 (%2)").arg(server.name, server.address.toString()));
      connect(action, &QAction::triggered, this, [this, connectTo] { m_home->setRemoteHost(connectTo); });
    }
    menu.exec(below);
  });
  finder->find(port);
}

void MainWindow::saveLogs()
{
  // the end of a long log is what's wanted
  constexpr qint64 kMaxServiceLog = 4 * 1024 * 1024;

  const auto suggested = QStringLiteral("%1/deskflow-plus-files-logs-%2.txt")
                             .arg(
                                 QStandardPaths::writableLocation(QStandardPaths::DesktopLocation),
                                 QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd-HHmm"))
                             );
  const auto path =
      QFileDialog::getSaveFileName(this, tr("Save Logs for a Bug Report"), suggested, tr("Text files (*.txt)"));
  if (path.isEmpty())
    return;

  QString text;
  QTextStream out(&text);
  out << kDisplayName << " logs, saved " << QDateTime::currentDateTime().toString(Qt::ISODate) << "\n"
      << "Version: " << kVersion << " (" << kVersionGitSha << "), based on Deskflow " << kUpstreamVersion << "\n"
      << "Qt: " << qVersion() << "\n"
      << "System: " << QSysInfo::prettyProductName() << "\n"
      << "Mode: " << (m_coreProcess.mode() == CoreMode::Server ? "server" : "client") << "\n"
      << "Portable: " << (Settings::isPortableMode() ? "yes" : "no") << "\n"
      << "Computer name: " << Settings::value(Settings::Core::ComputerName).toString() << "\n\n";

  out << "== This app's log\n" << m_logPage->text() << "\n\n";

  // in the background service's log on Windows, the core's own messages too
  const auto serviceLog = Settings::value(Settings::Daemon::LogFile).toString();
  if (QFile file(serviceLog); file.open(QIODevice::ReadOnly)) {
    if (file.size() > kMaxServiceLog)
      file.seek(file.size() - kMaxServiceLog);
    out << "== The background service's log, " << QDir::toNativeSeparators(serviceLog) << "\n"
        << QString::fromUtf8(file.readAll()) << "\n\n";
  }

  if (QFile file(Settings::settingsFile()); file.open(QIODevice::ReadOnly))
    out << "== Settings, " << QDir::toNativeSeparators(Settings::settingsFile()) << "\n"
        << QString::fromUtf8(file.readAll()) << "\n";

  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly) || file.write(text.toUtf8()) < 0 || !file.commit()) {
    QMessageBox::warning(this, tr("Save Logs"), tr("Couldn't save the logs: %1").arg(file.errorString()));
    return;
  }

  QMessageBox message(this);
  message.setIcon(QMessageBox::Information);
  message.setWindowTitle(tr("Save Logs"));
  message.setText(tr("The logs are saved in %1.").arg(QDir::toNativeSeparators(path)));
  message.setInformativeText(
      tr("They include this computer's name and settings, and the names and addresses of the computers it "
         "connects to. Attach the file to your bug report.")
  );
  const auto *show = message.addButton(tr("Show in Folder"), QMessageBox::ActionRole);
  message.addButton(QMessageBox::Ok);
  message.exec();
  if (message.clickedButton() == show)
    QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
}

void MainWindow::resetCore()
{
  m_coreProcess.restart();
}

void MainWindow::showMyFingerprint()
{
  FingerprintDialog fingerprintDialog(this, m_fingerprint);
  fingerprintDialog.exec();
}

void MainWindow::setCoreMode(CoreMode mode)
{
  qDebug() << QStringLiteral("change mode to: %1").arg(QVariant::fromValue(mode).toString());

  if (m_coreProcess.isStarted() && m_coreProcess.mode() != mode)
    m_coreProcess.stop();
  m_coreProcess.setMode(mode);

  Settings::setValue(Settings::Core::CoreMode, mode);
  if (mode == CoreMode::Server && m_serverConfig.ensureServer())
    m_serverConfig.commit();
  Settings::save();

  updateModeControls();
}

void MainWindow::updateModeControls()
{
  const auto mode = m_coreProcess.mode();
  const bool isServer = mode == CoreMode::Server;

  m_sidebar->setMode(mode);
  m_home->setMode(mode);
  m_toolsPage->setServer(isServer);
  toggleCanRunCore(canRunCore());
  updateNetworkInfo();

  if (isServer) {
    m_networkMonitor->startMonitoring();
  } else {
    m_networkMonitor->stopMonitoring();
  }

  updateModeControlLabels();
  updateStatus();
}

void MainWindow::updateModeControlLabels()
{
  if (m_coreProcess.mode() == CoreMode::Client) {
    m_actionStartCore->setText(tr("Connect"));
    m_actionStartCore->setIcon(QIcon::fromTheme(QStringLiteral("network-connect")));
    m_actionStopCore->setText(tr("Disconnect"));
    m_actionStopCore->setIcon(QIcon::fromTheme(QStringLiteral("network-disconnect")));
  } else {
    m_actionStartCore->setText(tr("Start"));
    m_actionStartCore->setIcon(QIcon::fromTheme(QStringLiteral("system-run")));
    m_actionStopCore->setText(tr("Stop"));
    m_actionStopCore->setIcon(QIcon::fromTheme(QIcon::ThemeIcon::ProcessStop));
  }
}

void MainWindow::updateSecurityIcon(bool visible)
{
  m_statusBar->setSecurityIconVisible(visible);
  if (!visible)
    return;
  m_statusBar->setSecurityIcon(TlsUtility::isEnabled());
}

void MainWindow::updateNetworkInfo()
{
  const auto mode = m_coreProcess.mode();
  const auto fixedIp = Settings::value(Settings::Core::Interface).toString();
  if (mode == CoreMode::Server)
    updateIpLabel(NetworkMonitor::validAddresses());
  else if (mode == CoreMode::Client && !fixedIp.isEmpty())
    updateIpLabel({fixedIp});
  else
    m_home->setAddress({}, {});
}

void MainWindow::addNewClient(const QString &clientName)
{
  m_serverConfig.addClient(clientName);
  // showing it is what finds it a place next to the server
  m_home->reload();
  m_home->selectComputer(clientName);
  m_serverConfig.commit();
  m_coreProcess.restart();
  openPage(Sidebar::Page::Screens);
}

//////////////////////////////////////////////////////////////////////////////
// End slots
//////////////////////////////////////////////////////////////////////////////

void MainWindow::open(bool background)
{
  // Deskflow Plus always starts minimized to the tray, whatever the "Autohide" setting or --background flag say.
  // Errors such as an unreachable server must never pop the window up on their own.
  Q_UNUSED(background);
  if (deskflow::platform::isMac())
    // macOS to call hide after this function ends
    QTimer::singleShot(1, this, &MainWindow::hide);
  else
    hide();

  // if a critical error was shown just before the main window (i.e. on app
  // load), it will be hidden behind the main window. therefore we need to raise
  // it up in front of the main window.
  // HACK: because the `onShown` event happens just as the window is shown, the
  // message box has a chance of being raised under the main window. to solve
  // this we delay the error dialog raise by a split second. this seems a bit
  // hacky and fragile, so maybe there's a better approach.
  const auto kCriticalDialogDelay = 100;
  QTimer::singleShot(kCriticalDialogDelay, this, &messages::raiseCriticalDialog);

  m_updater.start();

#ifdef Q_OS_WIN
  // offer the admin-window support once the tray icon is up, without ever opening the window
  if (!isAdminServiceReady() || Settings::value(Settings::Core::ProcessMode).toInt() != Settings::ProcessMode::Service) {
    QTimer::singleShot(4000, this, [this] {
      m_adminPromptPending = true;
      m_trayIcon->showMessage(
          kDisplayName, tr("Admin windows are not supported yet. Click here to enable them."),
          QSystemTrayIcon::Warning, 15000
      );
      QTimer::singleShot(20000, this, [this] { m_adminPromptPending = false; });
    });
  }
#endif

  if (Settings::value(Settings::Gui::AutoStartCore).toBool()) {
    if (!canRunCore())
      return;
    startCore();
  }
}

void MainWindow::createMenus()
{
  // the ones without a place in the window keep their shortcuts
  addActions({m_actionStartCore, m_actionRestartCore, m_actionStopCore, m_actionSettings, m_actionShowHelp, m_actionQuit});

  // where the system puts About, Preferences and Quit from
  if (deskflow::platform::isMac()) {
    auto *menu = menuBar()->addMenu(QStringLiteral(" "));
    menu->addActions({m_actionAbout, m_actionSettings, m_actionQuit});
  }
}

void MainWindow::setupTrayIcon()
{
  auto trayMenu = new QMenu(this);
  trayMenu->addActions(
      {m_actionStartCore, m_actionRestartCore, m_actionStopCore, m_actionMinimize, m_actionRestore, m_actionTrayQuit}
  );
#ifdef Q_OS_WIN
  // Windows only lets a SYSTEM process drive admin windows (UIPI), so offer to set up the background service
  connect(m_actionInstallService, &QAction::triggered, this, &MainWindow::installAdminService);
  updateAdminServiceAction();
  trayMenu->addAction(m_actionInstallService);
#endif
  trayMenu->addAction(m_actionCheckUpdates);
  trayMenu->insertSeparator(m_actionMinimize);
  trayMenu->insertSeparator(m_actionTrayQuit);
  m_trayIcon->setContextMenu(trayMenu);
  m_trayIcon->setToolTip(kDisplayName);

  setTrayIcon();
  m_trayIcon->show();
}

void MainWindow::applyConfig()
{
  if (const auto host = Settings::value(Settings::Client::RemoteHost).toString(); !host.isEmpty())
    m_home->setRemoteHost(host);

  updateFingerprintButton();
  setTrayIcon();

  if (const auto ip = Settings::value(Settings::Core::Interface).toString(); !ip.isEmpty()) {
    m_serverStartIPs = {ip};
    m_serverStartSuggestedIP = ip;
  }

  setCoreMode(Settings::value(Settings::Core::CoreMode).value<CoreMode>());
}

void MainWindow::saveSettings() const
{
  Settings::setValue(Settings::Core::CoreMode, m_coreProcess.mode());
  if (const auto host = m_home->remoteHost(); !host.isEmpty())
    Settings::setValue(Settings::Client::RemoteHost, host);
  Settings::save();
}

void MainWindow::setTrayIcon()
{
  static const auto fallbackPath = QStringLiteral(":/icons/%1-%2/apps/64/%3");

  QString themeIcon = kRevFqdnName;
  if (!Settings::value(Settings::Gui::SymbolicTrayIcon).toBool()) {
    if (deskflow::platform::isMac())
      m_trayIcon->setIcon(QIcon::fromTheme(themeIcon));
    else
      m_trayIcon->setIcon(QIcon(fallbackPath.arg(kAppId, QStringLiteral("dark"), themeIcon)));
    return;
  }

  themeIcon.append(QStringLiteral("-symbolic"));

  if (deskflow::platform::isWindows()) {
    QSettings settings(
        QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize"),
        QSettings::NativeFormat
    );
    const QString theme = settings.value(QStringLiteral("SystemUsesLightTheme"), 1).toBool() ? QStringLiteral("light")
                                                                                             : QStringLiteral("dark");
    m_trayIcon->setIcon(QIcon(fallbackPath.arg(kAppId, theme, themeIcon)));
    return;
  }

  auto icon = QIcon::fromTheme(themeIcon, QIcon(fallbackPath.arg(kAppId, iconMode(), themeIcon)));
  icon.setIsMask(true);
  m_trayIcon->setIcon(icon);
}

void MainWindow::handleLogLine(const QString &line)
{
  m_logPage->appendLine(line);
}

void MainWindow::handleUnrecognisedClient(const QString &clientName)
{
  if (m_ignoredClients.contains(clientName)) {
    qDebug("ignoring %s:", qPrintable(clientName));
    return;
  }

  if (m_newClientPromptShowing)
    return;

  if (Settings::value(Settings::Server::ExternalConfig).toBool())
    return;

  if (m_serverConfig.isFull() || m_serverConfig.computerExists(clientName))
    return;

  m_newClientPromptShowing = true;

  showAndActivate();

  if (deskflow::gui::messages::showNewClientPrompt(this, clientName)) {
    addNewClient(clientName);
  } else {
    m_ignoredClients.insert(clientName);
  }

  m_newClientPromptShowing = false;
}

void MainWindow::handleConnectionRefused(deskflow::core::ConnectionRefusal reason)
{
  if (reason != deskflow::core::ConnectionRefusal::AlreadyConnected)
    return;

  if (!isVisible() || m_clientErrorVisible)
    return;

  m_clientErrorVisible = true;
  showAndActivate();

  const auto address = Settings::value(Settings::Client::RemoteHost).toString();
  QMessageBox::warning(
      this, tr("%1 Connection Error").arg(kDisplayName),
      tr("<p>Failed to connect to the server '%1'.</p>"
         "<p>A Client with your name is already connected to the server.</p>"
         "Please ensure that you're using a unique name and that only a "
         "single instance of the client process is running.</p>")
          .arg(address)
  );

  m_clientErrorVisible = false;
}

void MainWindow::handleMissingKeyboardLayouts(const QString &layouts)
{
  if (Settings::value(Settings::Gui::IgnoreMissingKeyboardLayouts).toBool())
    return;

  QMessageBox msgBox(this);
  msgBox.setIcon(QMessageBox::Warning);
  msgBox.setWindowTitle(tr("Missing Keyboard Layouts"));
  msgBox.setText(tr("<p>Keyboard layout support requires matching layouts on all computers. "
                    "The following layouts from the other computer are not installed on this computer:</p>"
                    "<p><b>%1</b></p>"
                    "<p>Please install them to enable support for these layouts.</p>")
                     .arg(layouts));

  auto *checkBox = new QCheckBox(tr("Don't show this again"), &msgBox);
  msgBox.setCheckBox(checkBox);
  msgBox.exec();

  if (checkBox->isChecked()) {
    Settings::setValue(Settings::Gui::IgnoreMissingKeyboardLayouts, true);
  }
}

void MainWindow::handlePeerFingerprint(const QString &fingerprint)
{
  const auto sha256Text = QString(fingerprint).remove(':');
  const Fingerprint sha256 = {QCryptographicHash::Sha256, QByteArray::fromHex(sha256Text.toLatin1())};

  const bool isClient = m_coreProcess.mode() == CoreMode::Client;
  if ((isClient && m_checkedServers.contains(sha256Text)) || (!isClient && m_checkedClients.contains(sha256Text))) {
    qDebug("ignoring fingerprint, already handled");
    return;
  }

  FingerprintDatabase db;
  db.read(trustedFingerprintDatabase());

  if (db.isTrusted(sha256)) {
    qDebug("fingerprint is trusted");
    return;
  }

  if (isClient) {
    m_checkedServers.append(sha256Text);
    m_coreProcess.stop();
  } else {
    m_checkedClients.append(sha256Text);
  }

  auto mode = isClient ? FingerprintDialogMode::Client : FingerprintDialogMode::Server;
  FingerprintDialog fingerprintDialog(this, m_fingerprint, mode, sha256);

  if (fingerprintDialog.exec() == QDialog::Accepted) {
    db.addTrusted(sha256);
    if (!db.write(trustedFingerprintDatabase())) {
      qCritical().noquote() << "unable to write fingerprint to db:" << trustedFingerprintDatabase();
      m_coreProcess.stop();
      return;
    }
    if (isClient) {
      m_checkedServers.removeAll(sha256Text);
      m_coreProcess.start();
    } else {
      m_checkedClients.removeAll(sha256Text);
    }
  }
}

bool MainWindow::maybeHideToTray()
{
  if (!Settings::value(Settings::Gui::CloseToTray).toBool()) {
    return false;
  }

  if (Settings::value(Settings::Gui::CloseReminder).toBool()) {
    messages::showCloseReminder(this);
    Settings::setValue(Settings::Gui::CloseReminder, false);
  }
  Settings::setValue(Settings::Gui::WindowGeometry, geometry());
  qDebug() << "hiding to tray";
  hide();
  return true;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
  if (event->spontaneous() && maybeHideToTray()) {
    event->ignore();
    return;
  }

  if (m_saveOnExit) {
    Settings::setValue(Settings::Gui::WindowGeometry, geometry());
    Settings::setValue(Settings::Gui::AutoStartCore, m_coreProcess.isStarted());
  }
  qDebug() << "quitting application";

  // the background service would otherwise carry on sharing with nothing on screen to show it. signing out,
  // shutting down and updating also close the window, and those leave the core to the service, so it's
  // there at the sign-in screen. after the setting above, so opening the app again starts the core again
  const bool closedByUser = m_quitRequested || (event->spontaneous() && !qApp->isSavingSession());
  if (closedByUser)
    m_coreProcess.pauseForQuit();

  event->accept();
  QApplication::quit();
}

void MainWindow::showFirstConnectedMessage()
{
  if (Settings::value(Settings::Gui::ShownFirstConnectedMessage).toBool())
    return;
  Settings::setValue(Settings::Gui::ShownFirstConnectedMessage, true);
  messages::showFirstConnectedMessage(this);
}

void MainWindow::updateStatus()
{
  using enum ProcessState;
  const auto connection = m_coreProcess.connectionState();
  const auto process = m_coreProcess.processState();
  const bool isServer = (m_coreProcess.mode() == CoreMode::Server);
  if (process == Stopped || process == Started)
    updateNetworkInfo();
  if (process != Started)
    m_clients.clear();
  m_statusBar->setStatus(connection, process, isServer);
  if (isServer && process == Started && !m_clients.isEmpty())
    m_statusBar->setServerClients(m_clients);

  m_home->setCoreState(process, connection);

  QString text;
  switch (process) {
  case Starting:
    text = tr("Starting...");
    break;
  case Started:
    text = tr("On");
    break;
  case Stopping:
    text = tr("Stopping...");
    break;
  case RetryPending:
    text = tr("Trying again...");
    break;
  case Stopped:
    text = tr("Off");
    break;
  }
  m_sidebar->setSharing(process == Starting || process == Started || process == RetryPending, text);
}

void MainWindow::coreProcessStateChanged(ProcessState state)
{
  using enum ProcessState;
  updateStatus();
  if (state != Started && !m_slowConnections.isEmpty()) {
    m_slowConnections.clear();
    m_statusBar->setSlowConnections(m_slowConnections);
  }
  if (state == Started) {
    qDebug() << "recording that core has started";
    Settings::setValue(Settings::Gui::AutoStartCore, true);
    if (m_coreProcess.mode() == CoreMode::Server &&
        !Settings::value(Settings::Gui::ShownServerFirstStartMessage).toBool()) {
      qDebug() << "starting core server for first time";
      messages::showFirstServerStartMessage(this);
      Settings::setValue(Settings::Gui::ShownServerFirstStartMessage, true);
    }
  }

  if (state == Started || state == Starting || state == RetryPending) {
    m_actionStartCore->setVisible(false);
    m_actionRestartCore->setVisible(true);
    m_actionStopCore->setEnabled(true);

    if (state == Starting) {
      saveSettings();
    }

  } else {
    m_actionStartCore->setVisible(true);
    m_actionRestartCore->setVisible(false);
    m_actionStopCore->setEnabled(false);
  }
  updateModeControlLabels();
}

void MainWindow::coreConnectionStateChanged(ConnectionState state)
{
  qDebug() << "core connection state changed:" << static_cast<int>(state);

  updateStatus();

  // always assume connection is not secure when connection changes
  // to anything except connected. the only way the padlock shows is
  // when the correct TLS version string is detected.
  if (state != ConnectionState::Connected) {
    secureSocket(false);
  } else if (isVisible()) {
    showFirstConnectedMessage();
  }
}

void MainWindow::updateFingerprintButton()
{
  m_statusBar->setBtnFingerprintVisible(TlsUtility::isEnabled() && !m_fingerprint.data.isEmpty());
}

void MainWindow::hide()
{
  // it comes back where it was
  if (isVisible() && !isMinimized() && !isMaximized())
    Settings::setValue(Settings::Gui::WindowGeometry, geometry());
#ifdef Q_OS_MACOS
  macOSNativeHide();
#else
  QMainWindow::hide();
#endif
  m_actionRestore->setVisible(true);
  m_actionMinimize->setVisible(false);
}

void MainWindow::changeEvent(QEvent *e)
{
  QMainWindow::changeEvent(e);
  if (e->type() == QEvent::PaletteChange) {
    updateIconTheme();
    setWindowIcon(QIcon::fromTheme(kRevFqdnName));
    setTrayIcon();
  } else if (e->type() == QEvent::LanguageChange) {
    updateText();
    updateModeControlLabels();
    updateStatus();
    updateTitle();
  }
}

void MainWindow::updateText()
{
  m_actionMinimize->setText(tr("&Minimize to tray"));
  m_actionQuit->setText(tr("&Quit"));
  m_actionTrayQuit->setText(tr("&Quit"));
  //: %1 will be the replaced with the appname
  m_actionRestore->setText(tr("&Open %1").arg(kDisplayName));
  m_actionSettings->setText(tr("&Preferences"));
  m_actionStartCore->setText(tr("&Start"));
  m_actionRestartCore->setText(tr("Rest&art"));
  m_actionStopCore->setText(tr("S&top"));
  //: %1 will be the replaced with the appname
  m_actionAbout->setText(tr("About %1...").arg(kDisplayName));

  m_actionShowHelp->setText(tr("View &Help"));
  // the updater's own text, already translated
  m_actionCheckUpdates->setText(Updater::tr("Check for updates"));

  //: start / restart core shortcut
  m_actionStartCore->setShortcut(QKeySequence(tr("Ctrl+S")));
  m_actionRestartCore->setShortcut(QKeySequence(tr("Ctrl+S")));

  //: stop core shortcut
  m_actionStopCore->setShortcut(QKeySequence(tr("Ctrl+T")));

  if (deskflow::platform::isWindows()) {
    //: Quit shortcut
    m_actionQuit->setShortcut(QKeySequence(tr("Ctrl+Q")));
    m_actionTrayQuit->setShortcut(QKeySequence(tr("Ctrl+Q")));
  }
  updateAdminServiceAction();
}

void MainWindow::showFileTransferStatus(
    const QString &phase, bool incoming, bool dragged, qulonglong done, qulonglong total, const QString &detail
)
{
  // how long finished and failed transfers stay in the status bar
  constexpr int kResultTimeout = 8000;

  const auto megabytes = [](qulonglong bytes) { return QString::number(bytes / (1024.0 * 1024.0), 'f', 1); };

  if (phase == QStringLiteral("started") || phase == QStringLiteral("progress")) {
    const auto percent = total > 0 ? done * 100 / total : 0;
    const auto text = incoming ? tr("Receiving files: %1% (%2 of %3 MB)") : tr("Sending files: %1% (%2 of %3 MB)");
    m_statusBar->showMessage(text.arg(percent).arg(megabytes(done), megabytes(total)));
    return;
  }

  if (phase == QStringLiteral("finished")) {
    if (!incoming) {
      m_statusBar->showMessage(tr("Files sent"), kResultTimeout);
      return;
    }
    const auto items = detail.toInt();
    const auto text = dragged ? tr("Received %n dropped item(s)", "", items)
                              : tr("Received %n copied item(s), ready to paste", "", items);
    m_statusBar->showMessage(text, kResultTimeout);
    m_trayIcon->showMessage(tr("Files received"), text, QSystemTrayIcon::Information, kResultTimeout);
    return;
  }

  if (phase == QStringLiteral("failed")) {
    const auto text = tr("File transfer failed: %1").arg(detail);
    m_statusBar->showMessage(text, kResultTimeout);
    m_trayIcon->showMessage(tr("File transfer failed"), detail, QSystemTrayIcon::Warning, kResultTimeout);
  }
}

void MainWindow::refreshLocalMonitors()
{
  if (!m_serverConfig.updateLocalMonitors())
    return;

  m_serverConfig.commit();
  m_home->reload();
  // the layout may now link differently, so the running server picks it up straight away
  m_coreProcess.reloadServerConfig();
}

void MainWindow::secureSocket(bool secureSocket)
{
  m_secureSocket = secureSocket;
  updateSecurityIcon(m_statusBar->securityIconVisible());
}

void MainWindow::updateComputerName()
{
  m_serverConfig.updateServerName();
  m_home->reload();
}

void MainWindow::showAndActivate()
{
  const auto wasVisible = isVisible();
#ifdef Q_OS_MACOS
  forceAppActive();
#endif
  showNormal();
  raise();
  activateWindow();
  m_actionRestore->setVisible(false);
  m_actionMinimize->setVisible(true);
  if (!wasVisible)
    restoreWindow();
}

void MainWindow::renameComputer()
{
  const auto oldName = Settings::value(Settings::Core::ComputerName).toString();
  bool accepted = false;
  const auto name = QInputDialog::getText(
                        this, tr("Rename this computer"), tr("Name the other computers know this one by:"),
                        QLineEdit::Normal, oldName, &accepted
  )
                        .trimmed();
  if (!accepted || name == oldName)
    return;

  const bool isServer = m_coreProcess.mode() == CoreMode::Server;
  const auto title = tr("Invalid Computer Name");
  if (isServer && m_serverConfig.computerExists(name)) {
    QMessageBox::information(this, title, tr("Computer name already exists"));
    return;
  }
  if (name.isEmpty() || !m_nameRegEx.match(name).hasMatch()) {
    QMessageBox::information(
        this, title,
        tr("The name you have chosen is invalid.\n\n"
           "Valid names:\n"
           "• Use letters and numbers\n"
           "• May also use _ or -\n"
           "• Are between 1 and 255 characters")
    );
    return;
  }

  // the server's entry in the layout is renamed along with it
  Settings::setValue(Settings::Core::ComputerName, name);
  applyConfig();
}

QString MainWindow::trustedFingerprintDatabase() const
{
  const bool isClient = m_coreProcess.mode() == CoreMode::Client;
  return isClient ? Settings::tlsTrustedServersDb() : Settings::tlsTrustedClientsDb();
}

bool MainWindow::generateCertificate()
{
  const auto certificate = Settings::value(Settings::Security::Certificate).toString();
  if (!QFile::exists(certificate) && !TlsUtility::generateCertificate()) {
    return false;
  }

  m_fingerprint = {QCryptographicHash::Sha256, TlsUtility::certFingerprint()};
  updateFingerprintButton();
  return true;
}

void MainWindow::serverClientsChanged(const QStringList &clients)
{
  if (m_coreProcess.mode() != CoreMode::Server || !m_coreProcess.isStarted())
    return;
  m_clients = clients;
  m_statusBar->setServerClients(clients);
  m_home->setClients(clients);
}

void MainWindow::daemonIpcClientConnectionFailed()
{
  if (!isVisible()) {
    qWarning("daemon IPC connection failed, staying in the tray");
    return;
  }
  if (deskflow::gui::messages::showDaemonOffline(this)) {
    m_coreProcess.retryDaemon();
  }
}

void MainWindow::toggleCanRunCore(bool enableButtons)
{
  const bool isStarted = m_coreProcess.isStarted();
  m_home->setCanStart(enableButtons);
  // it can always be switched off
  m_sidebar->setSharingEnabled(enableButtons || isStarted);
  m_actionStartCore->setEnabled(enableButtons);
  m_actionStopCore->setEnabled(enableButtons && isStarted);
}

void MainWindow::remoteHostChanged(const QString &newRemoteHost)
{
  m_coreProcess.setAddress(newRemoteHost);
  toggleCanRunCore(canRunCore());
  if (newRemoteHost.isEmpty()) {
    Settings::setValue(Settings::Client::RemoteHost);
  } else {
    Settings::setValue(Settings::Client::RemoteHost, newRemoteHost);
  }
}

void MainWindow::updateIpLabel(const QStringList &addresses)
{
  const auto mode = m_coreProcess.mode();
  if (mode == CoreMode::None) {
    return;
  }

  static const auto colorText = QStringLiteral(R"(<span style="color:%1;">%2</span>)");
  const bool serverStarted = m_coreProcess.isStarted();
  const bool fixedIP = !Settings::value(Settings::Core::Interface).toString().isEmpty();

  if (!fixedIP && addresses.isEmpty() && !serverStarted || (serverStarted && m_serverStartSuggestedIP.isEmpty())) {
    m_home->setAddress(
        colorText.arg(palette().linkVisited().color().name(), tr("No IP Detected")),
        tr("Unable to detect an IP address. Check your network connection is active.")
    );
    return;
  }

  QString labelText;
  QString toolTipText = tr("<p>If connecting via the hostname fails, try %1</p>");

  const bool filterIpList = (serverStarted || fixedIP);
  const QRegularExpression ipListFilter(filterIpList ? QStringLiteral("(%1)").arg(m_serverStartIPs.join("|")) : "");
  const QStringList ipList = addresses.filter(ipListFilter);

  bool IPValid = true;
  if (filterIpList && (m_serverStartSuggestedIP != m_currentIpAddress) || !ipList.contains(m_serverStartSuggestedIP)) {
    IPValid = !ipList.isEmpty();
  }

  if (IPValid) {
    m_currentIpAddress = ipList.first();
    labelText.append(m_currentIpAddress);
  } else {
    labelText.append(colorText.arg(palette().linkVisited().color().name(), m_serverStartSuggestedIP));
    toolTipText.append(tr("\nA bound IP is now invalid, you may need to restart the server."));
  }

  if (ipList.count() < 2 || fixedIP) {
    toolTipText = toolTipText.arg(tr("the suggested IP."));
  } else {
    toolTipText = toolTipText.arg(tr("one of the following IPs:<br/>%1").arg(ipList.join("<br/>")));
  }

  m_home->setAddress(labelText, mode == CoreMode::Server ? toolTipText : QString());
}

void MainWindow::updateTimeoutDelay(int newDelay)
{
  m_statusBar->setConnectionInterval(newDelay);
}

void MainWindow::setHelpFilePath()
{
  const QString appPath = QCoreApplication::applicationDirPath();
  auto buildPath = QString("%1/../docs/HelpMain.md").arg(appPath);
  auto installPath = QString("%1/../share/doc/%2/HelpMain.md").arg(appPath, kAppId);
  if (deskflow::platform::isMac()) {
    installPath = QString("%1/../Resources/docs/HelpMain.md").arg(appPath);
    buildPath = QString("%1/../../../../docs/HelpMain.md").arg(appPath);
  } else if (deskflow::platform::isWindows()) {
    installPath = QString("%1/docs/HelpMain.md").arg(appPath);
  }

  buildPath = QDir::cleanPath(buildPath);
  installPath = QDir::cleanPath(installPath);

  if (QFile::exists(installPath))
    m_helpPath = QUrl::fromLocalFile(installPath);
  else if (QFile::exists(buildPath))
    m_helpPath = QUrl::fromLocalFile(buildPath);
  else
    m_helpPath = kUrlWiki;
}

void MainWindow::showHelpViewer() const
{
  if (m_helpPath.isLocalFile()) {
    HelpDialog dialogHelp(this->centralWidget(), m_helpPath);
    dialogHelp.exec();
  } else {
    QDesktopServices::openUrl(m_helpPath);
  }
}

bool MainWindow::canRunCore() const
{
  const auto mode = m_coreProcess.mode();
  const bool isServer = mode == Settings::CoreMode::Server;
  const bool isClient = mode == Settings::CoreMode::Client;
  return ((isServer || isClient) && (isClient && !m_home->remoteHost().isEmpty()) || isServer);
}
