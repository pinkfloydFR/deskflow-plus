/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "SettingsPage.h"

#include "Theme.h"
#include "common/Constants.h"
#include "common/Settings.h"
#include "widgets/SettingsDialogButtonBox.h"

#include <QAbstractSpinBox>
#include <QComboBox>
#include <QDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QTabWidget>
#include <QVBoxLayout>

#include <algorithm>

SettingsPage::SettingsPage(const QString &title, const QString &note, QWidget *parent)
    : QWidget(parent),
      m_btnDefaults{new QPushButton(tr("Restore defaults"), this)},
      m_btnUndo{new QPushButton(tr("Undo changes"), this)},
      m_btnSave{new QPushButton(tr("Save"), this)}
{
  auto *lblTitle = new QLabel(title, this);
  lblTitle->setProperty("role", "title");
  auto *lblNote = new QLabel(note, this);
  lblNote->setProperty("role", "note");
  lblNote->setWordWrap(true);

  auto *header = new QFrame(this);
  header->setObjectName(QStringLiteral("header"));
  auto *titles = new QVBoxLayout(header);
  titles->setContentsMargins(24, 18, 24, 18);
  titles->setSpacing(2);
  titles->addWidget(lblTitle);
  titles->addWidget(lblNote);

  auto *content = new QWidget;
  m_content = new QVBoxLayout;
  m_content->setSpacing(8);
  m_content->setContentsMargins(24, 12, 24, 12);
  // lines of settings are hard to follow across a wide window
  auto *column = new QWidget(content);
  column->setMaximumWidth(760);
  column->setLayout(m_content);
  auto *row = new QHBoxLayout(content);
  row->setContentsMargins(0, 0, 0, 0);
  row->addWidget(column, 1, Qt::AlignTop);
  row->addStretch(0);

  auto *scroll = new QScrollArea(this);
  scroll->setWidgetResizable(true);
  scroll->setFrameShape(QFrame::NoFrame);
  scroll->setWidget(content);

  auto *footer = new QFrame(this);
  footer->setObjectName(QStringLiteral("footer"));
  auto *buttons = new QHBoxLayout(footer);
  buttons->setContentsMargins(24, 12, 24, 12);
  buttons->addWidget(m_btnDefaults);
  if (!Settings::isWritable()) {
    auto *lblReadOnly = new QLabel(tr("The settings file can't be written to"), this);
    lblReadOnly->setProperty("tone", "bad");
    lblReadOnly->setToolTip(Settings::settingsFile());
    buttons->addWidget(lblReadOnly);
  }
  buttons->addStretch();
  buttons->addWidget(m_btnUndo);
  buttons->addWidget(m_btnSave);
  m_btnSave->setProperty("kind", "primary");

  auto *all = new QVBoxLayout(this);
  all->setContentsMargins(0, 0, 0, 0);
  all->setSpacing(0);
  all->addWidget(header);
  all->addWidget(scroll, 1);
  all->addWidget(footer);

  connect(m_btnSave, &QPushButton::clicked, this, &SettingsPage::save);
  connect(m_btnUndo, &QPushButton::clicked, this, [this] {
    for (const auto &part : std::as_const(m_parts))
      Q_EMIT part.buttons->reset();
    updateButtons();
  });
  connect(m_btnDefaults, &QPushButton::clicked, this, [this] {
    for (const auto &part : std::as_const(m_parts))
      Q_EMIT part.buttons->restoreDefault();
    updateButtons();
  });
}

void SettingsPage::addDialog(QDialog *dialog)
{
  auto *buttons = dialog->findChild<SettingsDialogButtonBox *>();
  Q_ASSERT(buttons);
  buttons->hide();
  connect(buttons, &SettingsDialogButtonBox::changed, this, &SettingsPage::updateButtons);
  m_parts.append({dialog, buttons});

  dialog->setModal(false);
  dialog->setWindowFlags(Qt::Widget);
  dialog->setMinimumSize(0, 0);
  dialog->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
  if (auto *layout = dialog->layout())
    layout->setContentsMargins(0, 0, 0, 0);

  deskflow::gui::theme::alignContents(dialog);

  // the line under the tabs is for when there are tabs
  for (auto *tabs : dialog->findChildren<QTabWidget *>()) {
    if (tabs->count() == 1)
      deskflow::gui::theme::setStyleProperty(tabs, "single", QStringLiteral("true"));
  }

  // in a dialog Enter presses its first button and Escape closes it, neither of which makes sense in a page
  dialog->installEventFilter(this);
  for (auto *button : dialog->findChildren<QPushButton *>())
    button->setAutoDefault(false);
  // scrolling the page shouldn't change the settings that pass under the cursor
  for (auto *field : dialog->findChildren<QWidget *>()) {
    if (qobject_cast<QAbstractSpinBox *>(field) || qobject_cast<QComboBox *>(field)) {
      field->setFocusPolicy(Qt::StrongFocus);
      field->installEventFilter(this);
    }
  }

  m_content->addWidget(dialog);
  dialog->show();
  updateButtons();
}

bool SettingsPage::isModified() const
{
  return std::ranges::any_of(m_parts, [](const Part &part) { return !part.saved && part.buttons->canSave(); });
}

bool SettingsPage::canLeave()
{
  if (!isModified())
    return true;

  QMessageBox message(this);
  message.setIcon(QMessageBox::Question);
  message.setWindowTitle(kDisplayName);
  message.setText(tr("Save the changes on this page?"));
  const auto *save = message.addButton(tr("Save"), QMessageBox::AcceptRole);
  const auto *dontSave = message.addButton(tr("Don't save"), QMessageBox::DestructiveRole);
  message.setEscapeButton(message.addButton(tr("Stay here"), QMessageBox::RejectRole));
  message.exec();

  if (message.clickedButton() == save)
    return this->save();
  if (message.clickedButton() != dontSave)
    return false;
  discard();
  return true;
}

bool SettingsPage::save()
{
  bool anySaved = false;
  // the one that can refuse what was entered is added last. asked first, it's all saved or none of it
  for (auto part = m_parts.rbegin(); part != m_parts.rend(); ++part) {
    if (part->saved || !part->buttons->canSave())
      continue;
    part->dialog->setResult(QDialog::Rejected);
    Q_EMIT part->buttons->accepted();
    part->saved = part->dialog->result() == QDialog::Accepted;
    if (!part->saved)
      return false;
    anySaved = true;
  }
  if (anySaved)
    Q_EMIT saved();
  return true;
}

void SettingsPage::discard()
{
  // some choices, such as the language, apply as they're made, and resetting puts those back
  for (const auto &part : std::as_const(m_parts)) {
    if (part.saved)
      continue;
    Q_EMIT part.buttons->reset();
    Q_EMIT part.buttons->rejected();
  }
}

bool SettingsPage::eventFilter(QObject *watched, QEvent *event)
{
  if (event->type() == QEvent::Wheel) {
    if (const auto *field = qobject_cast<QWidget *>(watched);
        field && !qobject_cast<const QDialog *>(field) && !field->hasFocus()) {
      event->ignore();
      return true;
    }
  }
  if (event->type() == QEvent::KeyPress && qobject_cast<QDialog *>(watched)) {
    const auto key = static_cast<QKeyEvent *>(event)->key();
    return key == Qt::Key_Escape || key == Qt::Key_Return || key == Qt::Key_Enter;
  }
  return QWidget::eventFilter(watched, event);
}

void SettingsPage::updateButtons()
{
  const bool modified = isModified();
  m_btnSave->setEnabled(modified);
  m_btnUndo->setEnabled(modified);
  m_btnDefaults->setEnabled(std::ranges::any_of(m_parts, [](const Part &part) {
    return part.buttons->canRestoreDefaults();
  }));
}
