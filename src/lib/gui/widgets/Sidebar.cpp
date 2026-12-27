/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "Sidebar.h"

#include "ToggleSwitch.h"
#include "gui/Theme.h"

#include <QEvent>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QVBoxLayout>

using namespace deskflow::gui;

Sidebar::Sidebar(QWidget *parent)
    : QFrame(parent),
      m_lblSharing{new QLabel(this)},
      m_lblStatus{new QLabel(this)},
      m_switch{new ToggleSwitch(this)}
{
  setObjectName(QStringLiteral("sidebar"));
  setFixedWidth(236);

  auto *entries = new QVBoxLayout;
  entries->setContentsMargins(10, 14, 10, 10);
  entries->setSpacing(4);
  for (const auto page :
       {Page::Screens, Page::Clipboard, Page::Hotkeys, Page::Input, Page::Network, Page::Application, Page::Log}) {
    auto *button = addEntry();
    button->setCheckable(true);
    m_entries.insert(page, button);
    entries->addWidget(button);
    connect(button, &QPushButton::clicked, this, [this, page] {
      setCurrent(m_current);
      if (page != m_current)
        Q_EMIT pageRequested(page);
    });
  }
  entries->addStretch();
  m_btnTools = addEntry();
  entries->addWidget(m_btnTools);

  auto *sharing = new QFrame(this);
  sharing->setObjectName(QStringLiteral("sharing"));
  auto *text = new QVBoxLayout;
  text->setSpacing(0);
  m_lblStatus->setProperty("role", "note");
  m_lblStatus->setWordWrap(true);
  text->addWidget(m_lblSharing);
  text->addWidget(m_lblStatus);
  auto *row = new QHBoxLayout(sharing);
  row->setContentsMargins(22, 12, 14, 12);
  row->addLayout(text, 1);
  row->addWidget(m_switch);
  // a click asks, and the switch then shows what came of it
  connect(m_switch, &QAbstractButton::clicked, this, &Sidebar::sharingToggled);

  auto *all = new QVBoxLayout(this);
  all->setContentsMargins(0, 0, 0, 0);
  all->setSpacing(0);
  all->addLayout(entries, 1);
  all->addWidget(sharing);

  updateText();
  updateIcons();
  setCurrent(Page::Screens);
}

QPushButton *Sidebar::addEntry()
{
  auto *button = new QPushButton(this);
  button->setProperty("kind", "nav");
  button->setIconSize(QSize(18, 18));
  button->setCursor(Qt::PointingHandCursor);
  return button;
}

void Sidebar::setCurrent(Page page)
{
  m_current = page;
  for (const auto &[entry, button] : m_entries.asKeyValueRange())
    button->setChecked(entry == page);
}

void Sidebar::setMode(Settings::CoreMode mode)
{
  const bool isServer = mode == Settings::CoreMode::Server;
  // the server's settings are what every computer follows
  m_entries.value(Page::Clipboard)->setVisible(isServer);
  m_entries.value(Page::Hotkeys)->setVisible(isServer);
  m_entries.value(Page::Input)->setVisible(isServer || mode == Settings::CoreMode::Client);
}

void Sidebar::setToolsMenu(QMenu *menu)
{
  // a button with a menu of its own would line up its text differently from the others
  connect(m_btnTools, &QPushButton::clicked, menu, [this, menu] {
    menu->popup(m_btnTools->mapToGlobal(QPoint(0, -menu->sizeHint().height())));
  });
}

void Sidebar::setSharing(bool on, const QString &status)
{
  m_switch->setChecked(on);
  m_lblStatus->setText(status);
}

void Sidebar::setSharingEnabled(bool enabled)
{
  m_switch->setEnabled(enabled);
}

void Sidebar::changeEvent(QEvent *event)
{
  QFrame::changeEvent(event);
  if (event->type() == QEvent::LanguageChange)
    updateText();
  else if (event->type() == QEvent::PaletteChange)
    updateIcons();
}

void Sidebar::updateText()
{
  // two spaces keep the text off the icon, which style sheets can't space
  const auto setText = [](QPushButton *button, const QString &text) { button->setText(QStringLiteral("  ") + text); };
  setText(m_entries.value(Page::Screens), tr("Screens"));
  setText(m_entries.value(Page::Clipboard), tr("Copy and paste"));
  setText(m_entries.value(Page::Hotkeys), tr("Hotkeys"));
  setText(m_entries.value(Page::Input), tr("Mouse and keyboard"));
  setText(m_entries.value(Page::Network), tr("Network and security"));
  setText(m_entries.value(Page::Application), tr("Application"));
  setText(m_entries.value(Page::Log), tr("Log"));
  setText(m_btnTools, tr("Help and tools"));
  m_lblSharing->setText(tr("Sharing"));
  m_switch->setAccessibleName(tr("Sharing"));
}

void Sidebar::updateIcons()
{
  const auto &colors = theme::colors();
  const QMap<Page, QString> names = {
      {Page::Screens, QStringLiteral("screens")},   {Page::Clipboard, QStringLiteral("clipboard")},
      {Page::Hotkeys, QStringLiteral("keyboard")},  {Page::Input, QStringLiteral("mouse")},
      {Page::Network, QStringLiteral("lock")},      {Page::Application, QStringLiteral("sliders")},
      {Page::Log, QStringLiteral("log")},
  };
  for (const auto &[page, button] : m_entries.asKeyValueRange())
    button->setIcon(theme::icon(names.value(page), colors.ink, colors.accent));
  if (m_btnTools)
    m_btnTools->setIcon(theme::icon(QStringLiteral("help"), colors.ink));
}
