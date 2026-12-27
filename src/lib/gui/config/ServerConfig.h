/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2012 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "common/Constants.h"
#include "common/Hotkey.h"
#include "gui/config/ComputerConfig.h"
#include "gui/config/ComputerList.h"

#include <QList>

class QTextStream;
class QSettings;
class QString;
class QFile;
class HomePage;
class ServerConfigDialog;

class ServerConfig : public ComputerConfig
{
  friend class HomePage;
  friend class ServerConfigDialog;
  friend QTextStream &operator<<(QTextStream &outStream, const ServerConfig &config);

public:
  explicit ServerConfig(int columns = kServerGridWidth, int rows = kServerGridHeight);
  ~ServerConfig() = default;

  bool operator==(const ServerConfig &sc) const;

  const ComputerList &computers() const
  {
    return m_computers;
  }

  //
  // New methods
  //
  const HotkeyList &hotkeys() const
  {
    return m_Hotkeys;
  }

  bool save(const QString &fileName) const;
  bool computerExists(const QString &computerName) const;
  void save(QFile &file) const;
  bool isFull() const;
  void commit();
  int numComputers() const;
  QString getServerName() const;
  void updateServerName();
  QString configFile() const;
  bool useExternalConfig() const;
  void addClient(const QString &clientName);

  //! Puts this computer in the layout if it isn't there yet
  //! @return true if it had to be added
  bool ensureServer();

  //! commit(), and forget the settings of computers no longer in the layout
  void commitAndTidy();

  /**
   * @brief Apply the monitors a connected client reported, keeping where it sits in the layout.
   * A client that has grown into another computer is moved to a free spot touching the server.
   * @param computerName the client's name
   * @param monitors its monitors in its own desktop coordinates
   * @return true if anything changed
   */
  bool updateComputerMonitors(const QString &computerName, const QList<QRect> &monitors);

  /**
   * @brief Read this computer's monitors again and apply them to the server in the layout.
   * They are only otherwise read when the settings load, which at sign-in can be before every monitor is up.
   * @return true if anything changed
   */
  bool updateLocalMonitors();

  //! As updateLocalMonitors(), with the monitors given in desktop coordinates rather than read from the OS
  bool updateLocalMonitors(const QList<QRect> &monitors);

private:
  bool applyMonitors(Computer &computer, const QList<QRect> &monitors);
  void recall();
  void setupComputers();
  QSettingsProxy &settings();
  ComputerList &computers()
  {
    return m_computers;
  }
  void setComputers(const ComputerList &computers)
  {
    m_computers = computers;
  }
  void addComputer(const Computer &computer)
  {
    m_computers.append(computer);
  }
  void setConfigFile(const QString &configFile) const;
  void setUseExternalConfig(bool useExternalConfig) const;
  HotkeyList &hotkeys()
  {
    return m_Hotkeys;
  }
  void ensureLayout();
  bool findComputerName(const QString &name, int &index);
  bool fixNoServer(const QString &name, int &index);

private:
  HotkeyList m_Hotkeys;

  ComputerList m_computers;
  int m_columns;
  int m_rows;
};

QTextStream &operator<<(QTextStream &outStream, const ServerConfig &config);
