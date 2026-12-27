/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QList>
#include <QWidget>

class QDialog;
class QPushButton;
class QVBoxLayout;
class SettingsDialogButtonBox;

//! A page of settings: one or more of the settings dialogs, without their frame and sharing one row of buttons
class SettingsPage : public QWidget
{
  Q_OBJECT

public:
  SettingsPage(const QString &title, const QString &note, QWidget *parent = nullptr);

  //! Takes the dialog in, which has to have a SettingsDialogButtonBox
  void addDialog(QDialog *dialog);

  bool isModified() const;

  //! Asks what to do with unsaved changes, if there are any
  //! @return false to stay on the page
  bool canLeave();

  //! Saves what was changed, and says so with saved()
  //! @return false if a dialog wouldn't take what was entered
  bool save();

Q_SIGNALS:
  void saved();

protected:
  bool eventFilter(QObject *watched, QEvent *event) override;

private:
  struct Part
  {
    QDialog *dialog;
    SettingsDialogButtonBox *buttons;
    // saving closes a dialog without it taking the saved values for its new starting point
    bool saved = false;
  };

  void updateButtons();
  void discard();

  QList<Part> m_parts;
  QVBoxLayout *m_content = nullptr;
  QPushButton *m_btnDefaults = nullptr;
  QPushButton *m_btnUndo = nullptr;
  QPushButton *m_btnSave = nullptr;
};
