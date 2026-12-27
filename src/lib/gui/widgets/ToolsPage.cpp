/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ToolsPage.h"

#include "common/Constants.h"
#include "common/PlatformInfo.h"
#include "common/UpdateRelease.h"
#include "gui/Theme.h"

#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

using namespace deskflow::gui;

ToolsPage::ToolsPage(QWidget *parent)
    : QWidget(parent),
      m_lblTitle{new QLabel(this)},
      m_lblNote{new QLabel(this)},
      m_btnAbout{new QPushButton(this)},
      m_btnQuit{new QPushButton(this)}
{
  m_lblTitle->setProperty("role", "title");
  m_lblNote->setProperty("role", "note");

  auto *header = new QFrame(this);
  header->setObjectName(QStringLiteral("header"));
  auto *titles = new QVBoxLayout(header);
  titles->setContentsMargins(24, 18, 24, 18);
  titles->setSpacing(2);
  titles->addWidget(m_lblTitle);
  titles->addWidget(m_lblNote);

  auto *content = new QWidget;
  m_update = makeRow(content);
  m_admin = makeRow(content);
  m_export = makeRow(content);
  m_help = makeRow(content);
  m_update.note->setVisible(deskflow::updates::isSupported());
  m_update.button->setVisible(deskflow::updates::isSupported());
  // only Windows keeps its admin windows to itself
  m_admin.frame->setVisible(deskflow::platform::isWindows());

  auto *rows = new QVBoxLayout(content);
  rows->setContentsMargins(0, 0, 0, 0);
  rows->setSpacing(0);
  for (const auto &row : {m_update, m_admin, m_export, m_help})
    rows->addWidget(row.frame);
  rows->addStretch();

  auto *scroll = new QScrollArea(this);
  scroll->setWidgetResizable(true);
  scroll->setFrameShape(QFrame::NoFrame);
  scroll->setWidget(content);

  auto *footer = new QFrame(this);
  footer->setObjectName(QStringLiteral("footer"));
  m_btnAbout->setProperty("kind", "link");
  auto *buttons = new QHBoxLayout(footer);
  buttons->setContentsMargins(24, 12, 24, 12);
  buttons->addWidget(m_btnAbout);
  buttons->addStretch();
  buttons->addWidget(m_btnQuit);

  auto *all = new QVBoxLayout(this);
  all->setContentsMargins(0, 0, 0, 0);
  all->setSpacing(0);
  all->addWidget(header);
  all->addWidget(scroll, 1);
  all->addWidget(footer);

  connect(m_update.button, &QPushButton::clicked, this, &ToolsPage::updateButtonClicked);
  connect(m_admin.button, &QPushButton::clicked, this, &ToolsPage::adminWindowsRequested);
  connect(m_export.button, &QPushButton::clicked, this, &ToolsPage::exportRequested);
  connect(m_help.button, &QPushButton::clicked, this, &ToolsPage::helpRequested);
  connect(m_btnAbout, &QPushButton::clicked, this, &ToolsPage::aboutRequested);
  connect(m_btnQuit, &QPushButton::clicked, this, &ToolsPage::quitRequested);

  updateText();
  updateIcons();
}

ToolsPage::Row ToolsPage::makeRow(QWidget *parent)
{
  Row row;
  row.frame = new QFrame(parent);
  row.frame->setProperty("role", "row");
  row.icon = new QLabel(row.frame);
  row.icon->setFixedSize(20, 20);
  row.title = new QLabel(row.frame);
  row.title->setProperty("role", "heading");
  row.note = new QLabel(row.frame);
  row.note->setProperty("role", "note");
  row.note->setWordWrap(true);
  row.button = new QPushButton(row.frame);

  auto *text = new QVBoxLayout;
  text->setSpacing(2);
  text->addWidget(row.title);
  text->addWidget(row.note);
  auto *layout = new QHBoxLayout(row.frame);
  layout->setContentsMargins(24, 16, 24, 16);
  layout->setSpacing(16);
  layout->addWidget(row.icon);
  layout->addLayout(text, 1);
  layout->addWidget(row.button);
  return row;
}

void ToolsPage::setVersion(const QString &version)
{
  m_version = version;
  updateText();
}

void ToolsPage::setUpToDate()
{
  m_checked = QDateTime::currentDateTime();
  m_newVersion.clear();
  setUpdateState(UpdateState::UpToDate);
}

void ToolsPage::setUpdateAvailable(const QString &version)
{
  m_checked = QDateTime::currentDateTime();
  m_newVersion = version;
  setUpdateState(UpdateState::Available);
}

void ToolsPage::setCheckFailed(const QString &reason)
{
  m_failure = reason;
  // a newer version that was found is still there to install
  setUpdateState(m_newVersion.isEmpty() ? UpdateState::Failed : UpdateState::Available);
}

void ToolsPage::setAdminWindows(bool supported)
{
  m_adminWindows = supported;
  updateText();
  updateIcons();
}

void ToolsPage::setServer(bool isServer)
{
  m_export.frame->setVisible(isServer);
}

void ToolsPage::setUpdateState(UpdateState state)
{
  m_updateState = state;
  updateText();
  updateIcons();
}

void ToolsPage::updateButtonClicked()
{
  if (m_updateState == UpdateState::Available) {
    Q_EMIT installRequested();
    return;
  }
  setUpdateState(UpdateState::Checking);
  Q_EMIT checkRequested();
}

void ToolsPage::changeEvent(QEvent *event)
{
  QWidget::changeEvent(event);
  if (event->type() == QEvent::LanguageChange)
    updateText();
  else if (event->type() == QEvent::PaletteChange && m_help.icon)
    updateIcons();
}

void ToolsPage::updateText()
{
  m_lblTitle->setText(tr("Help and tools"));
  m_lblNote->setText(tr("Updates, admin windows and help."));

  auto lastCheck = tr("Checks for new versions by itself, unless that's turned off under Application.");
  if (m_checked.isValid())
    lastCheck = tr("Last checked: %1").arg(QLocale().toString(m_checked, QLocale::ShortFormat));
  auto title = m_version;
  auto note = lastCheck;
  auto button = tr("Check now");
  switch (m_updateState) {
  case UpdateState::Unknown:
    break;
  case UpdateState::Checking:
    button = tr("Checking...");
    break;
  case UpdateState::UpToDate:
    title = tr("%1 is up to date").arg(m_version);
    break;
  case UpdateState::Available:
    title = tr("Version %1 is available").arg(m_newVersion);
    note = tr("You have %1.").arg(m_version);
    button = tr("Install %1").arg(m_newVersion);
    break;
  case UpdateState::Failed:
    note = tr("Couldn't check for updates: %1").arg(m_failure);
    button = tr("Try again");
    break;
  }
  m_update.title->setText(title);
  m_update.note->setText(note);
  m_update.button->setText(button);
  m_update.button->setEnabled(m_updateState != UpdateState::Checking);
  theme::setStyleProperty(
      m_update.button, "kind", m_updateState == UpdateState::Available ? QStringLiteral("primary") : QString()
  );

  m_admin.title->setText(m_adminWindows ? tr("Admin windows are supported") : tr("Admin windows aren't supported yet"));
  m_admin.note->setText(
      m_adminWindows ? tr("The shared mouse and keyboard work in them too.")
                     : tr("The shared mouse and keyboard stop working over them. Windows asks for permission once.")
  );
  m_admin.button->setText(tr("Enable"));
  m_admin.button->setVisible(!m_adminWindows);

  m_export.title->setText(tr("Server configuration"));
  m_export.note->setText(tr("Saves the layout and the server's settings to a file."));
  m_export.button->setText(tr("Export..."));

  m_help.title->setText(tr("Help"));
  m_help.note->setText(tr("How to use the app."));
  m_help.button->setText(tr("Open help"));

  m_btnAbout->setText(tr("About %1").arg(kDisplayName));
  m_btnQuit->setText(tr("Quit %1").arg(kDisplayName));
}

void ToolsPage::updateIcons()
{
  const auto &colors = theme::colors();
  const auto set = [this](const Row &row, const QString &name, const QColor &color) {
    row.icon->setPixmap(theme::icon(name, color).pixmap(QSize(18, 18), devicePixelRatioF()));
  };
  switch (m_updateState) {
  case UpdateState::UpToDate:
    set(m_update, QStringLiteral("check"), colors.good);
    break;
  case UpdateState::Failed:
    set(m_update, QStringLiteral("warning"), colors.bad);
    break;
  case UpdateState::Available:
    set(m_update, QStringLiteral("download"), colors.accent);
    break;
  default:
    set(m_update, QStringLiteral("download"), colors.ink);
    break;
  }
  set(m_admin, m_adminWindows ? QStringLiteral("shield-check") : QStringLiteral("shield"), m_adminWindows ? colors.good : colors.ink);
  set(m_export, QStringLiteral("export"), colors.ink);
  set(m_help, QStringLiteral("help"), colors.ink);
}
