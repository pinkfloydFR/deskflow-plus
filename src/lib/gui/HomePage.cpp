/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "HomePage.h"

#include "LocalMonitors.h"
#include "Theme.h"
#include "common/Constants.h"
#include "config/ServerConfig.h"
#include "widgets/ComputerLayoutView.h"
#include "widgets/ToggleSwitch.h"

#include <QButtonGroup>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QVBoxLayout>

using namespace deskflow::gui;

namespace {

QLabel *makeLabel(QWidget *parent, const char *role = nullptr)
{
  auto *label = new QLabel(parent);
  label->setWordWrap(true);
  if (role)
    label->setProperty("role", role);
  return label;
}

QPushButton *makeButton(QWidget *parent, const char *kind = nullptr)
{
  auto *button = new QPushButton(parent);
  if (kind)
    button->setProperty("kind", kind);
  return button;
}

QFrame *makeRule(QWidget *parent)
{
  auto *rule = new QFrame(parent);
  rule->setObjectName(QStringLiteral("rule"));
  return rule;
}

} // namespace

HomePage::HomePage(ServerConfig &config, QWidget *parent)
    : QWidget(parent),
      m_config(config),
      m_model(
          config.computers(), Settings::value(Settings::Server::GridWidth).toInt(),
          Settings::value(Settings::Server::GridHeight).toInt()
      )
{
  m_patience.setSingleShot(true);
  m_patience.setInterval(kPatience);
  connect(&m_patience, &QTimer::timeout, this, &HomePage::updateStatus);

  m_pages = new QStackedWidget(this);
  m_rolesPage = makeRoles();
  m_serverPage = makeServer();
  m_clientPage = makeClient();
  for (auto *page : {m_rolesPage, m_serverPage, m_clientPage})
    m_pages->addWidget(page);

  auto *canvas = new QWidget(this);
  canvas->setObjectName(QStringLiteral("canvas"));
  canvas->setAttribute(Qt::WA_StyledBackground);
  auto *canvasLayout = new QVBoxLayout(canvas);
  canvasLayout->setContentsMargins(24, 18, 24, 18);
  canvasLayout->setSpacing(14);
  canvasLayout->addWidget(makeAdvice());
  canvasLayout->addWidget(m_pages, 1);

  auto *body = new QHBoxLayout;
  body->setSpacing(0);
  body->addWidget(canvas, 1);
  body->addWidget(makeDetails());

  auto *all = new QVBoxLayout(this);
  all->setContentsMargins(0, 0, 0, 0);
  all->setSpacing(0);
  all->addWidget(makeHeader());
  all->addLayout(body, 1);

  updateText();
}

QWidget *HomePage::makeHeader()
{
  auto *header = new QFrame(this);
  header->setObjectName(QStringLiteral("header"));

  m_lblDot = new QLabel(QStringLiteral("\u25CF"), header);
  m_lblTitle = makeLabel(header, "title");
  m_lblNote = makeLabel(header, "label");
  m_btnRestart = makeButton(header);
  m_btnStart = makeButton(header, "primary");
  connect(m_btnRestart, &QPushButton::clicked, this, &HomePage::restartRequested);
  connect(m_btnStart, &QPushButton::clicked, this, &HomePage::startRequested);

  auto *titles = new QVBoxLayout;
  titles->setSpacing(2);
  titles->addWidget(m_lblTitle);
  titles->addWidget(m_lblNote);

  auto *row = new QHBoxLayout(header);
  row->setContentsMargins(24, 18, 24, 18);
  row->setSpacing(12);
  row->addWidget(m_lblDot, 0, Qt::AlignTop);
  row->addLayout(titles, 1);
  row->addWidget(m_btnRestart);
  row->addWidget(m_btnStart);
  m_lblDot->setContentsMargins(0, 6, 0, 0);
  return header;
}

QWidget *HomePage::makeRoles()
{
  auto *page = new QWidget(this);
  m_rbServer = new QRadioButton(page);
  m_rbClient = new QRadioButton(page);
  auto *group = new QButtonGroup(page);
  auto *layout = new QVBoxLayout(page);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(12);
  for (auto *button : {m_rbServer, m_rbClient}) {
    button->setProperty("card", true);
    button->setMaximumWidth(620);
    group->addButton(button);
    layout->addWidget(button);
  }
  m_btnRoleBack = makeButton(page);
  layout->addWidget(m_btnRoleBack, 0, Qt::AlignLeft);
  layout->addStretch();

  const auto choose = [this](CoreMode mode) {
    m_choosingRole = false;
    if (mode != m_mode)
      Q_EMIT modeChosen(mode);
    setMode(mode);
  };
  connect(m_rbServer, &QRadioButton::clicked, this, [choose] { choose(CoreMode::Server); });
  connect(m_rbClient, &QRadioButton::clicked, this, [choose] { choose(CoreMode::Client); });
  connect(m_btnRoleBack, &QPushButton::clicked, this, [this] { showRoles(false); });
  return page;
}

QWidget *HomePage::makeServer()
{
  auto *page = new QWidget(this);
  m_lblLayout = makeLabel(page, "heading");
  m_btnAdd = makeButton(page);
  m_view = new ComputerLayoutView(page);
  m_lblLayoutHint = makeLabel(page, "note");

  auto *top = new QHBoxLayout;
  top->addWidget(m_lblLayout, 1);
  top->addWidget(m_btnAdd);

  auto *layout = new QVBoxLayout(page);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(10);
  layout->addLayout(top);
  layout->addWidget(m_view, 1);
  layout->addWidget(m_lblLayoutHint);

  connect(m_btnAdd, &QPushButton::clicked, m_view, &ComputerLayoutView::addComputer);
  connect(m_view, &ComputerLayoutView::currentChanged, this, &HomePage::updateDetails);
  connect(m_view, &ComputerLayoutView::computerMoved, this, &HomePage::computerMoved);
  connect(m_view, &ComputerLayoutView::computersEdited, this, [this] {
    m_btnAdd->setEnabled(!m_model.isFull());
    updateStatus();
    Q_EMIT configChanged();
  });
  return page;
}

QWidget *HomePage::makeClient()
{
  auto *page = new QWidget(this);
  m_lblServer = makeLabel(page, "heading");
  m_lineHost = new QLineEdit(page);
  m_lineHost->setMinimumHeight(34);
  m_lineHost->setMaximumWidth(420);
  m_btnFind = makeButton(page);
  m_lblServerHint = makeLabel(page, "note");

  auto *row = new QHBoxLayout;
  row->addWidget(m_lineHost, 1);
  row->addWidget(m_btnFind);
  row->addStretch(0);

  auto *layout = new QVBoxLayout(page);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(10);
  layout->addWidget(m_lblServer);
  layout->addLayout(row);
  layout->addWidget(m_lblServerHint);
  layout->addStretch();

  connect(m_lineHost, &QLineEdit::textChanged, this, [this](const QString &host) {
    Q_EMIT remoteHostChanged(host);
    updateStatus();
  });
  connect(m_lineHost, &QLineEdit::returnPressed, this, [this] {
    if (!m_lineHost->text().isEmpty())
      isRunning() ? Q_EMIT restartRequested() : Q_EMIT startRequested();
  });
  connect(m_btnFind, &QPushButton::clicked, this, &HomePage::findRequested);
  return page;
}

QWidget *HomePage::makeAdvice()
{
  auto *advice = new QFrame(this);
  advice->setObjectName(QStringLiteral("advice"));
  m_lblAdvice = makeLabel(advice);
  m_btnRetry = makeButton(advice);
  m_btnLog = makeButton(advice);
  connect(m_btnRetry, &QPushButton::clicked, this, &HomePage::restartRequested);
  connect(m_btnLog, &QPushButton::clicked, this, &HomePage::logRequested);

  auto *buttons = new QHBoxLayout;
  buttons->addWidget(m_btnRetry);
  buttons->addWidget(m_btnLog);
  buttons->addStretch();
  auto *layout = new QVBoxLayout(advice);
  layout->setContentsMargins(16, 12, 16, 14);
  layout->setSpacing(12);
  layout->addWidget(m_lblAdvice);
  layout->addLayout(buttons);

  m_advice = advice;
  m_advice->hide();
  return advice;
}

QWidget *HomePage::makeDetails()
{
  auto *panel = new QFrame;
  panel->setObjectName(QStringLiteral("details"));
  m_lblName = makeLabel(panel, "name");
  m_lblState = makeLabel(panel);
  m_lblScreensLabel = makeLabel(panel, "note");
  m_lblScreens = makeLabel(panel);
  m_lblAddressLabel = makeLabel(panel, "note");
  m_lblAddress = makeLabel(panel);
  m_lblAddress->setTextInteractionFlags(Qt::TextSelectableByMouse);
  m_lblRoleLabel = makeLabel(panel, "note");
  m_lblRole = makeLabel(panel);
  m_btnRole = makeButton(panel, "link");
  m_btnRename = makeButton(panel);
  m_btnEdit = makeButton(panel);
  m_btnRemove = makeButton(panel);

  connect(m_btnRole, &QPushButton::clicked, this, [this] { showRoles(true); });
  connect(m_btnRename, &QPushButton::clicked, this, &HomePage::renameRequested);
  connect(m_btnEdit, &QPushButton::clicked, m_view, &ComputerLayoutView::editCurrentComputer);
  connect(m_btnRemove, &QPushButton::clicked, m_view, &ComputerLayoutView::removeCurrentComputer);

  m_copyPaste = new QWidget(panel);
  m_lblCopyPaste = makeLabel(m_copyPaste, "heading");
  m_lblText = makeLabel(m_copyPaste);
  m_lblFiles = makeLabel(m_copyPaste);
  m_lblFilesNote = makeLabel(m_copyPaste, "note");
  m_swText = new ToggleSwitch(m_copyPaste);
  m_swFiles = new ToggleSwitch(m_copyPaste);
  connect(m_swText, &QAbstractButton::clicked, this, [this](bool on) {
    // as when it's changed among the settings, screen sharing portals have to ask again
    Settings::setValue(Settings::Server::XdpRestoreToken, QString());
    Settings::setValue(Settings::Server::XdpClipboardRetried, false);
    Settings::setValue(Settings::Server::EnableClipboard, on);
    updateCopyPaste();
    Q_EMIT configChanged();
  });
  connect(m_swFiles, &QAbstractButton::clicked, this, [this](bool on) {
    const auto usual = Settings::defaultValue(Settings::Server::FileCopyLimit).toInt();
    Settings::setValue(Settings::Server::FileCopyLimit, !on ? 0 : m_fileLimit > 0 ? m_fileLimit : usual);
    updateCopyPaste();
    Q_EMIT configChanged();
  });

  auto *text = new QHBoxLayout;
  text->addWidget(m_lblText, 1);
  text->addWidget(m_swText);
  auto *filesText = new QVBoxLayout;
  filesText->setSpacing(0);
  filesText->addWidget(m_lblFiles);
  filesText->addWidget(m_lblFilesNote);
  auto *files = new QHBoxLayout;
  files->addLayout(filesText, 1);
  files->addWidget(m_swFiles);
  auto *copyPaste = new QVBoxLayout(m_copyPaste);
  copyPaste->setContentsMargins(0, 8, 0, 0);
  copyPaste->setSpacing(12);
  copyPaste->addWidget(makeRule(m_copyPaste));
  copyPaste->addWidget(m_lblCopyPaste);
  copyPaste->addLayout(text);
  copyPaste->addLayout(files);

  auto *layout = new QVBoxLayout(panel);
  layout->setContentsMargins(20, 18, 20, 18);
  layout->setSpacing(2);
  layout->addWidget(m_lblName);
  layout->addWidget(m_lblState);
  for (const auto &[label, value] : {
           std::pair{m_lblScreensLabel, m_lblScreens},
           {m_lblAddressLabel, m_lblAddress},
           {m_lblRoleLabel, m_lblRole},
       }) {
    label->setContentsMargins(0, 12, 0, 0);
    layout->addWidget(label);
    layout->addWidget(value);
  }
  layout->addWidget(m_btnRole);
  layout->addSpacing(12);
  auto *actions = new QVBoxLayout;
  actions->setSpacing(8);
  actions->addWidget(m_btnRename);
  actions->addWidget(m_btnEdit);
  actions->addWidget(m_btnRemove);
  layout->addLayout(actions);
  layout->addWidget(m_copyPaste);
  layout->addStretch();

  auto *scroll = new QScrollArea(this);
  scroll->setFrameShape(QFrame::NoFrame);
  scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  scroll->setWidgetResizable(true);
  scroll->setFixedWidth(304);
  scroll->setWidget(panel);
  m_details = scroll;
  return scroll;
}

void HomePage::setMode(CoreMode mode)
{
  m_mode = mode;
  m_rbServer->setChecked(mode == CoreMode::Server);
  m_rbClient->setChecked(mode == CoreMode::Client);
  showRoles(m_choosingRole);
}

void HomePage::showRoles(bool show)
{
  m_choosingRole = show && m_mode != CoreMode::None;
  const bool roles = show || m_mode == CoreMode::None;
  m_pages->setCurrentWidget(roles ? m_rolesPage : m_mode == CoreMode::Server ? m_serverPage : m_clientPage);
  m_details->setVisible(!roles);
  m_btnRoleBack->setVisible(m_mode != CoreMode::None);
  reload();
}

void HomePage::setCoreState(ProcessState process, ConnectionState connection)
{
  const bool wasRunning = isRunning();
  const bool wasConnected = m_connection == ConnectionState::Connected;
  m_process = process;
  m_connection = connection;

  if (!isRunning()) {
    m_patience.stop();
    m_clients.clear();
  } else if (!wasRunning || (wasConnected && connection != ConnectionState::Connected)) {
    m_patience.start();
  }
  updateStatus();
}

void HomePage::setClients(const QStringList &clients)
{
  // one that just left may only be reconnecting
  const bool someLeft = std::ranges::any_of(m_clients, [&clients](const QString &name) { return !clients.contains(name); });
  if (someLeft)
    m_patience.start();
  m_clients = clients;
  updateStatus();
}

void HomePage::setCanStart(bool canStart)
{
  m_btnStart->setEnabled(canStart);
  m_btnRestart->setEnabled(canStart);
}

void HomePage::setAddress(const QString &address, const QString &toolTip)
{
  m_lblAddress->setText(address);
  m_lblAddress->setToolTip(toolTip);
  updateDetails();
}

QString HomePage::remoteHost() const
{
  return m_lineHost->text();
}

void HomePage::setRemoteHost(const QString &host)
{
  if (m_lineHost->text() != host)
    m_lineHost->setText(host);
}

void HomePage::reload()
{
  if (m_mode == CoreMode::Server)
    m_view->setModel(&m_model);
  m_btnAdd->setEnabled(!m_model.isFull() && !usesExternalConfig());
  m_view->setEnabled(!usesExternalConfig());
  updateText();
}

void HomePage::selectComputer(const QString &name)
{
  m_view->setCurrentComputer(name);
}

bool HomePage::isRunning() const
{
  return m_process == ProcessState::Started;
}

bool HomePage::usesExternalConfig() const
{
  return Settings::value(Settings::Server::ExternalConfig).toBool();
}

void HomePage::changeEvent(QEvent *event)
{
  QWidget::changeEvent(event);
  if (event->type() == QEvent::LanguageChange && m_pages)
    updateText();
}

void HomePage::updateText()
{
  m_btnRestart->setText(tr("Restart"));
  m_btnRetry->setText(tr("Try again"));
  m_btnLog->setText(tr("View the log"));

  m_rbServer->setText(tr("This computer shares its keyboard and mouse\nThey are plugged in here. This is the server."));
  m_rbClient->setText(
      tr("This computer is controlled from another\nIt connects to the one with the keyboard and mouse. This is a client.")
  );
  m_btnRoleBack->setText(tr("Back"));

  m_lblLayout->setText(tr("Screen layout"));
  m_btnAdd->setText(tr("Add a computer"));
  m_lblLayoutHint->setText(
      usesExternalConfig()
          ? tr("A server config file is in use, so the layout is the one in that file and not this one. "
               "This can be changed under Network and security.")
          : tr("Drag a computer to move it. The mouse goes from one screen to another across the edges that touch.")
  );

  m_lblServer->setText(tr("Computer to connect to"));
  m_lineHost->setPlaceholderText(tr("Name or IP address"));
  m_btnFind->setText(tr("Find..."));
  m_lblServerHint->setText(tr("The one whose keyboard and mouse you use. Its name and address are shown in %1 there.")
                               .arg(kDisplayName));

  m_lblScreensLabel->setText(tr("Screens"));
  m_lblAddressLabel->setText(tr("Address"));
  m_lblRoleLabel->setText(tr("Role"));
  m_btnRole->setText(tr("Change role"));
  m_btnRename->setText(tr("Rename this computer"));
  m_btnEdit->setText(tr("Adjust this computer"));
  m_btnRemove->setText(tr("Remove from the layout"));
  m_lblCopyPaste->setText(tr("Copy and paste between computers"));
  m_lblText->setText(tr("Text and images"));
  m_lblFiles->setText(tr("Files"));
  m_swText->setAccessibleName(m_lblText->text());
  m_swFiles->setAccessibleName(m_lblFiles->text());

  updateCopyPaste();
  updateStatus();
}

void HomePage::setStatus(const char *tone, const QString &title, const QString &note)
{
  theme::setStyleProperty(m_lblDot, "tone", tone);
  m_lblTitle->setText(title);
  m_lblNote->setText(note);
}

void HomePage::setAdvice(const QString &computer)
{
  m_advice->setVisible(!computer.isEmpty());
  if (computer.isEmpty())
    return;
  const auto line = QStringLiteral("<li>%1</li>");
  m_lblAdvice->setText(
      QStringLiteral("%1<ul style=\"margin-top:4px; margin-bottom:0; -qt-list-indent:0; margin-left:18px;\">%2</ul>")
          .arg(
              tr("On %1, check that:").arg(computer.toHtmlEscaped()),
              line.arg(tr("it is on and awake")) + line.arg(tr("it is on the same network as this computer")) +
                  line.arg(tr("%1 is open there, with sharing on").arg(kDisplayName))
          )
  );
}

void HomePage::updateStatus()
{
  using State = ComputerLayoutView::State;
  const auto self = Settings::value(Settings::Core::ComputerName).toString();
  const bool started = m_process == ProcessState::Started || m_process == ProcessState::Starting ||
                       m_process == ProcessState::RetryPending;
  const bool patient = m_patience.isActive();
  const bool choosing = m_choosingRole || m_mode == CoreMode::None;

  m_btnRestart->setVisible(started && !choosing);
  m_btnStart->setVisible(!started && !choosing);
  m_btnStart->setText(m_mode == CoreMode::Client ? tr("Connect") : tr("Start sharing"));

  // the computers that should be here, and how each is doing
  QStringList expected;
  QStringList missing;
  QMap<QString, State> states;
  if (m_mode == CoreMode::Server) {
    if (usesExternalConfig()) {
      expected = m_clients;
    } else {
      for (const auto &computer : std::as_const(m_config).computers()) {
        if (!computer.isNull() && !computer.isServer())
          expected.append(computer.name());
      }
    }
    for (const auto &name : std::as_const(expected)) {
      const bool connected = m_clients.contains(name, Qt::CaseInsensitive);
      if (!connected)
        missing.append(name);
      if (isRunning())
        states.insert(name, connected ? State::Connected : patient ? State::Waiting : State::Missing);
    }
  }
  m_view->setStates(states);

  const auto list = [](const QStringList &names) { return QLocale().createSeparatedList(names); };
  QString unreachable;
  if (choosing) {
    setStatus("neutral", tr("How is this computer used?"), tr("Each computer has one role, which can be changed later."));
  } else if (m_process == ProcessState::Starting) {
    setStatus("neutral", tr("Starting..."), {});
  } else if (m_process == ProcessState::Stopping) {
    setStatus("neutral", tr("Stopping..."), {});
  } else if (m_process == ProcessState::RetryPending) {
    setStatus("neutral", tr("Trying again in a moment..."), {});
  } else if (m_mode == CoreMode::Client) {
    const auto host = m_lineHost->text();
    if (!isRunning()) {
      setStatus(
          "neutral", tr("Not connected"),
          host.isEmpty() ? tr("Say which computer to connect to.")
                         : tr("Connect to control this computer from %1.").arg(host)
      );
    } else if (m_connection == ConnectionState::Connected) {
      setStatus("good", tr("Connected to %1").arg(host), tr("Its keyboard and mouse also control this computer."));
    } else if (patient) {
      setStatus("neutral", tr("Connecting to %1...").arg(host), {});
    } else {
      setStatus("bad", tr("%1 can't be reached").arg(host), tr("This computer keeps trying to connect."));
      unreachable = host;
    }
  } else if (!isRunning()) {
    setStatus(
        "neutral", tr("Sharing is off"),
        expected.isEmpty() ? tr("Start it to use this keyboard and mouse on other computers.")
                           : tr("Start it to use this keyboard and mouse on %1.").arg(list(expected))
    );
  } else if (expected.isEmpty()) {
    setStatus(
        "neutral", tr("Waiting for a first computer"),
        tr("Open %1 on the other computer and have it connect to %2. It then shows up here.").arg(kDisplayName, self)
    );
  } else if (missing.isEmpty()) {
    setStatus("good", tr("Sharing is on"), tr("The keyboard and mouse of %1 also control %2.").arg(self, list(expected)));
  } else if (patient) {
    setStatus("neutral", tr("Waiting for %1...").arg(list(missing)), {});
  } else {
    setStatus(
        "bad", missing.size() == 1 ? tr("%1 can't be reached").arg(missing.first()) : tr("Some computers can't be reached"),
        missing.size() == expected.size() ? tr("It connects by itself as soon as it's back.")
                                          : tr("The others work. Missing: %1.").arg(list(missing))
    );
    unreachable = list(missing);
  }
  m_lblNote->setVisible(!m_lblNote->text().isEmpty());
  setAdvice(unreachable);
  updateDetails();
}

void HomePage::updateDetails()
{
  using State = ComputerLayoutView::State;
  const auto *computer = m_mode == CoreMode::Server ? m_view->currentComputer() : nullptr;
  const bool isSelf = computer == nullptr || computer->isServer();
  const bool external = m_mode == CoreMode::Server && usesExternalConfig();

  m_lblName->setText(isSelf ? Settings::value(Settings::Core::ComputerName).toString() : computer->name());

  QString state = tr("This computer");
  const char *tone = "neutral";
  if (!isSelf) {
    switch (m_view->stateOf(*computer)) {
    case State::Connected:
      state = tr("Connected");
      tone = "good";
      break;
    case State::Waiting:
      state = tr("Waiting...");
      break;
    case State::Missing:
      state = tr("Unreachable");
      tone = "bad";
      break;
    case State::Idle:
      state = tr("Not connected");
      break;
    }
  }
  m_lblState->setText(state);
  theme::setStyleProperty(m_lblState, "tone", tone);

  // a client that never connected hasn't said what screens it has
  const bool known = isSelf || computer->hasMonitors();
  const auto monitors = computer ? computer->monitors() : localMonitors();
  QStringList screens;
  for (qsizetype i = 0; i < monitors.size() && known; ++i) {
    const auto size = tr("%1 × %2").arg(monitors.at(i).width()).arg(monitors.at(i).height());
    screens.append(monitors.size() == 1 ? size : tr("Screen %1: %2").arg(i + 1).arg(size));
  }
  m_lblScreens->setText(known ? screens.join(QLatin1Char('\n')) : tr("Known once it has connected"));

  const bool hasAddress = isSelf && !m_lblAddress->text().isEmpty();
  m_lblAddressLabel->setVisible(hasAddress);
  m_lblAddress->setVisible(hasAddress);

  m_lblRole->setText(
      m_mode == CoreMode::Client ? tr("Controlled from another computer") : tr("Shares its keyboard and mouse")
  );
  for (auto *widget : std::initializer_list<QWidget *>{m_lblRoleLabel, m_lblRole, m_btnRole, m_btnRename})
    widget->setVisible(isSelf);
  m_btnRename->setEnabled(m_process == ProcessState::Stopped);
  m_btnRename->setToolTip(m_btnRename->isEnabled() ? QString() : tr("Turn sharing off to rename it"));
  m_btnEdit->setVisible(computer != nullptr && !external);
  m_btnRemove->setVisible(!isSelf && !external);
  m_copyPaste->setVisible(m_mode == CoreMode::Server && !external);
}

void HomePage::updateCopyPaste()
{
  const bool writable = Settings::isWritable();
  const bool text = Settings::value(Settings::Server::EnableClipboard).toBool();
  const int limit = Settings::value(Settings::Server::FileCopyLimit).toInt();
  if (limit > 0)
    m_fileLimit = limit;
  m_swText->setChecked(text);
  m_swText->setEnabled(writable);
  // files go along with the rest of the clipboard
  m_swFiles->setChecked(text && limit > 0);
  m_swFiles->setEnabled(writable && text);
  m_lblFilesNote->setText(limit > 0 ? tr("Up to %1 MB per copy").arg(limit) : tr("Not copied"));
}
