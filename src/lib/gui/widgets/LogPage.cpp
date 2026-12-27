/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "LogPage.h"

#include "LogWidget.h"
#include "SearchWidget.h"

#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

LogPage::LogPage(QWidget *parent)
    : QWidget(parent),
      m_log{new LogWidget(this)},
      m_lblTitle{new QLabel(this)},
      m_lblNote{new QLabel(this)},
      m_search{new SearchWidget(this)},
      m_btnSave{new QPushButton(this)}
{
  connect(m_search, &SearchWidget::findNext, m_log, &LogWidget::findNext);
  connect(m_search, &SearchWidget::findPrevious, m_log, &LogWidget::findPrevious);
  connect(m_btnSave, &QPushButton::clicked, this, &LogPage::saveRequested);

  m_lblTitle->setProperty("role", "title");
  m_lblNote->setProperty("role", "note");
  m_lblNote->setWordWrap(true);

  auto *header = new QFrame(this);
  header->setObjectName(QStringLiteral("header"));
  auto *titles = new QVBoxLayout;
  titles->setSpacing(2);
  titles->addWidget(m_lblTitle);
  titles->addWidget(m_lblNote);
  auto *headerRow = new QHBoxLayout(header);
  headerRow->setContentsMargins(24, 18, 24, 18);
  headerRow->setSpacing(10);
  headerRow->addLayout(titles, 1);
  headerRow->addWidget(m_search);
  headerRow->addWidget(m_btnSave);

  auto *body = new QVBoxLayout;
  body->setContentsMargins(24, 18, 24, 18);
  body->addWidget(m_log);

  auto *all = new QVBoxLayout(this);
  all->setContentsMargins(0, 0, 0, 0);
  all->setSpacing(0);
  all->addWidget(header);
  all->addLayout(body, 1);

  updateText();
}

void LogPage::appendLine(const QString &line)
{
  m_log->appendLine(line);
}

QString LogPage::text() const
{
  return m_log->text();
}

void LogPage::changeEvent(QEvent *event)
{
  QWidget::changeEvent(event);
  if (event->type() == QEvent::LanguageChange)
    updateText();
}

void LogPage::updateText()
{
  m_lblTitle->setText(tr("Log"));
  m_lblNote->setText(tr("What the app has done since it was opened."));
  m_btnSave->setText(tr("Save..."));
}
