/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "common/NetworkProtocol.h"
#include "config/ServerConfig.h"

#include <QDialog>

#include <optional>

class SettingsDialogButtonBox;
class QItemSelection;

namespace Ui {
class ServerConfigDialog;
}

class ServerConfigDialog : public QDialog
{
  Q_OBJECT

public:
  enum class Section
  {
    Hotkeys,
    Clipboard,
    Switching,
    Network
  };

  ServerConfigDialog(QWidget *parent, ServerConfig &config);
  ~ServerConfigDialog() override;

  //! Leaves only this section, for a page of the main window
  void showOnly(Section section);

private:
  //! Whether this section can be seen, as restoring the defaults leaves the others alone
  bool shows(Section section) const
  {
    return !m_onlySection || *m_onlySection == section;
  }

protected:
  void addHotkey();
  void editHotkey();
  void removeHotkey();
  void listHotkeysSelectionChanged(const QItemSelection &selected, [[maybe_unused]] const QItemSelection &deselected);

  void addAction();
  void editAction();
  void removeAction();
  void listActionsSelectionChanged(const QItemSelection &selected, [[maybe_unused]] const QItemSelection &deselected);

  void toggleSwitchDoubleTap(bool enable);
  void setSwitchDoubleTap(int within);
  void toggleBlockCorners(bool enable);
  void setBlockCornerSize(int size);

  void toggleSwitchDelay(bool enable);
  void setSwitchDelay(int delay);

  void toggleDefaultLockToComputerState(bool state);
  void toggleLockToComputer(bool disabled);
  void toggleWin32Foreground(bool enabled);

  void toggleClipboard(bool enabled);
  void setFileCopyLimit(int limit);
  void setClipboardLimit(int limit);

  void toggleHeartbeat(bool enabled);
  void setHeartbeat(int rate);

  void toggleRelativeMouseMoves(bool enabled);
  void toggleProtocol();

  void toggleExternalConfig(bool enable = false);
  bool browseConfigFile();

  ServerConfig &serverConfig()
  {
    return m_serverConfig;
  }

private:
  void save();
  void cancel();
  void loadFromConfig();
  void resetFromSettings();
  void refreshControls();
  void initConnections() const;
  void updateControls() const;
  void restoreFromDefaults();
  void setServerConfig();
  bool isGeneralConfigModified() const;
  bool isGeneralConfigDefault() const;
  void setButtonBoxEnabledButtons() const;
  std::unique_ptr<Ui::ServerConfigDialog> ui;
  ServerConfig &m_originalServerConfig;
  NetworkProtocol m_protocol;
  bool m_enableClipboard;
  bool m_enableHeartbeat;
  int m_heartbeatRate;
  int m_switchDelay;
  int m_switchDoubleTap;
  uint m_clipboardSize;
  int m_fileCopyLimit = 0;
  bool m_relativeMouseMoves;
  bool m_enableSwitchDelay;
  bool m_enableSwitchDoubleTap;
  bool m_blockCorners = false;
  int m_blockCornerSize = 100;
  bool m_originalServerConfigIsExternal;
  bool m_win32keepForeground;
  bool m_disableLockToComputer;
  bool m_defaultLockToComputerState;
  QString m_originalServerConfigUsesExternalFile;
  std::optional<Section> m_onlySection;
  ServerConfig m_serverConfig;
  SettingsDialogButtonBox *m_buttonBox = nullptr;
};
