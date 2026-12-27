/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "common/Settings.h"

#include <QFrame>
#include <QMap>

class QLabel;
class QMenu;
class QPushButton;
class ToggleSwitch;

//! The main window's menu: its pages, and under them the switch that starts and stops sharing
class Sidebar : public QFrame
{
  Q_OBJECT

public:
  enum class Page
  {
    Screens,
    Clipboard,
    Hotkeys,
    Input,
    Network,
    Application,
    Log
  };

  explicit Sidebar(QWidget *parent = nullptr);

  //! Marks the page that's open. Clicking only asks for a page, as the open one may not want to close
  void setCurrent(Page page);
  Page current() const
  {
    return m_current;
  }

  //! Leaves out the pages that only matter to the other mode
  void setMode(Settings::CoreMode mode);

  //! The entries under Help and tools
  void setToolsMenu(QMenu *menu);

  void setSharing(bool on, const QString &status);
  void setSharingEnabled(bool enabled);

Q_SIGNALS:
  void pageRequested(Sidebar::Page page);
  void sharingToggled(bool on);

protected:
  void changeEvent(QEvent *event) override;

private:
  QPushButton *addEntry();
  void updateText();
  void updateIcons();

  QMap<Page, QPushButton *> m_entries;
  Page m_current = Page::Screens;
  QPushButton *m_btnTools = nullptr;
  QLabel *m_lblSharing = nullptr;
  QLabel *m_lblStatus = nullptr;
  ToggleSwitch *m_switch = nullptr;
};
