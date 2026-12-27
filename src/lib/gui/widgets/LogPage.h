/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QWidget>

class LogWidget;
class QLabel;
class QPushButton;
class SearchWidget;

//! The log, as a page of the main window
class LogPage : public QWidget
{
  Q_OBJECT

public:
  explicit LogPage(QWidget *parent = nullptr);
  void appendLine(const QString &line);
  //! Everything the log shows
  QString text() const;

Q_SIGNALS:
  void saveRequested();

protected:
  void changeEvent(QEvent *event) override;

private:
  void updateText();

  LogWidget *m_log = nullptr;
  QLabel *m_lblTitle = nullptr;
  QLabel *m_lblNote = nullptr;
  SearchWidget *m_search = nullptr;
  QPushButton *m_btnSave = nullptr;
};
