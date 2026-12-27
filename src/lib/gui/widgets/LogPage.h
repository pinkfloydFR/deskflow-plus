/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "gui/ActivityLog.h"

#include <QTimer>
#include <QWidget>

class LogWidget;
class QLabel;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class QTabBar;
class QVBoxLayout;
class SearchWidget;

//! What happened between the computers, in plain words, and the technical log it's read from
class LogPage : public QWidget
{
  Q_OBJECT

public:
  explicit LogPage(QWidget *parent = nullptr);
  void appendLine(const QString &line);
  //! Lines from before the app was opened
  void addHistory(const QStringList &lines);
  //! Everything the technical log shows
  QString text() const;

Q_SIGNALS:
  void saveRequested();

protected:
  void changeEvent(QEvent *event) override;
  void showEvent(QShowEvent *event) override;

private:
  using Activity = deskflow::gui::Activity;

  enum Tab
  {
    Everything,
    Connections,
    Clipboard,
    Problems,
    Technical
  };

  void updateText();
  void updateTabs();
  //! Fills the list again, a moment later as lines come in bursts
  void refreshSoon();
  void refresh();
  bool isWanted(const Activity &activity) const;
  QWidget *makeRow(const Activity &activity);
  void showDetails(const QString &line);

  static QString iconName(const Activity &activity);
  static QString titleOf(const Activity &activity);
  static QString noteOf(const Activity &activity);
  static QString dayText(const QDate &day);
  static QString durationText(qint64 seconds);

  deskflow::gui::ActivityLog m_activity;
  QTimer m_refresh;
  LogWidget *m_log = nullptr;
  QLabel *m_lblTitle = nullptr;
  QLabel *m_lblNote = nullptr;
  SearchWidget *m_search = nullptr;
  QPushButton *m_btnSave = nullptr;
  QTabBar *m_tabs = nullptr;
  QStackedWidget *m_views = nullptr;
  QScrollArea *m_scroll = nullptr;
};
