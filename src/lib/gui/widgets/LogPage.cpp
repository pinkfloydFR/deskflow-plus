/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "LogPage.h"

#include "LogWidget.h"
#include "SearchWidget.h"
#include "gui/Theme.h"

#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QTabBar>
#include <QVBoxLayout>

using namespace deskflow::gui;
using Kind = Activity::Kind;

LogPage::LogPage(QWidget *parent)
    : QWidget(parent),
      m_log{new LogWidget(this)},
      m_lblTitle{new QLabel(this)},
      m_lblNote{new QLabel(this)},
      m_search{new SearchWidget(this)},
      m_btnSave{new QPushButton(this)},
      m_tabs{new QTabBar(this)},
      m_views{new QStackedWidget(this)},
      m_scroll{new QScrollArea(this)}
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
  headerRow->addWidget(m_btnSave);

  m_tabs->setDrawBase(false);
  m_tabs->setExpanding(false);
  for (int i = Everything; i <= Technical; ++i)
    m_tabs->addTab(QString());
  auto *tabRow = new QFrame(this);
  tabRow->setProperty("role", "row");
  auto *tabLayout = new QHBoxLayout(tabRow);
  tabLayout->setContentsMargins(24, 4, 24, 0);
  tabLayout->addWidget(m_tabs, 1, Qt::AlignBottom);
  tabLayout->addWidget(m_search);

  m_scroll->setWidgetResizable(true);
  m_scroll->setFrameShape(QFrame::NoFrame);
  auto *technical = new QWidget(this);
  auto *technicalLayout = new QVBoxLayout(technical);
  technicalLayout->setContentsMargins(24, 18, 24, 18);
  technicalLayout->addWidget(m_log);
  m_views->addWidget(m_scroll);
  m_views->addWidget(technical);

  auto *all = new QVBoxLayout(this);
  all->setContentsMargins(0, 0, 0, 0);
  all->setSpacing(0);
  all->addWidget(header);
  all->addWidget(tabRow);
  all->addWidget(m_views, 1);

  m_refresh.setSingleShot(true);
  m_refresh.setInterval(150);
  connect(&m_refresh, &QTimer::timeout, this, &LogPage::refresh);
  connect(&m_activity, &ActivityLog::changed, this, &LogPage::refreshSoon);
  connect(m_tabs, &QTabBar::currentChanged, this, [this](int tab) {
    const bool technicalShown = tab == Technical;
    m_views->setCurrentIndex(technicalShown ? 1 : 0);
    m_search->setVisible(technicalShown);
    if (!technicalShown) {
      refresh();
      m_scroll->verticalScrollBar()->setValue(0);
    }
  });
  // the tabs stay where they are as it comes and goes
  auto searchPolicy = m_search->sizePolicy();
  searchPolicy.setRetainSizeWhenHidden(true);
  m_search->setSizePolicy(searchPolicy);
  m_search->hide();

  updateText();
}

void LogPage::appendLine(const QString &line)
{
  m_log->appendLine(line);
  m_activity.addLine(line);
}

void LogPage::addHistory(const QStringList &lines)
{
  if (lines.isEmpty())
    return;
  m_log->appendLines(lines);
  m_activity.addLines(lines);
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
  else if (event->type() == QEvent::PaletteChange && m_scroll)
    refreshSoon();
}

void LogPage::showEvent(QShowEvent *event)
{
  QWidget::showEvent(event);
  refresh();
}

void LogPage::updateText()
{
  m_lblTitle->setText(tr("Log"));
  m_lblNote->setText(tr("What happened between your computers."));
  m_btnSave->setText(tr("Save..."));
  updateTabs();
  refreshSoon();
}

void LogPage::updateTabs()
{
  const auto problems = m_activity.problemCount();
  m_tabs->setTabText(Everything, tr("Everything"));
  m_tabs->setTabText(Connections, tr("Connections"));
  m_tabs->setTabText(Clipboard, tr("Copy and paste"));
  m_tabs->setTabText(Problems, problems == 0 ? tr("Problems") : tr("Problems (%1)").arg(problems));
  m_tabs->setTabText(Technical, tr("Technical log"));
}

void LogPage::refreshSoon()
{
  if (isVisible() && !m_refresh.isActive())
    m_refresh.start();
}

void LogPage::refresh()
{
  updateTabs();
  if (m_tabs->currentIndex() == Technical)
    return;

  auto *content = new QWidget;
  auto *rows = new QVBoxLayout(content);
  rows->setContentsMargins(0, 0, 0, 0);
  rows->setSpacing(0);

  QDate day;
  const auto &activities = m_activity.activities();
  for (auto activity = activities.crbegin(); activity != activities.crend(); ++activity) {
    if (!isWanted(*activity))
      continue;
    if (activity->time.date() != day) {
      day = activity->time.date();
      auto *heading = new QLabel(dayText(day), content);
      heading->setProperty("role", "day");
      heading->setIndent(0);
      rows->addWidget(heading);
    }
    rows->addWidget(makeRow(*activity));
  }

  if (day.isNull()) {
    auto *empty = new QLabel(
        m_tabs->currentIndex() == Problems ? tr("No problems.") : tr("Nothing has happened yet."), content
    );
    empty->setProperty("role", "note");
    empty->setContentsMargins(24, 18, 24, 18);
    rows->addWidget(empty);
  }
  rows->addStretch();

  // what's being read stays put when something new comes in above it
  auto *bar = m_scroll->verticalScrollBar();
  const auto fromEnd = bar->value() == 0 ? -1 : bar->maximum() - bar->value();
  m_scroll->setWidget(content);
  if (fromEnd >= 0) {
    m_scroll->widget()->layout()->activate();
    bar->setValue(qMax(0, bar->maximum() - fromEnd));
  }
}

bool LogPage::isWanted(const Activity &activity) const
{
  switch (m_tabs->currentIndex()) {
  case Connections:
    return activity.group() == Activity::Group::Connections;
  case Clipboard:
    return activity.group() == Activity::Group::Clipboard;
  case Problems:
    return activity.problem;
  default:
    return true;
  }
}

QWidget *LogPage::makeRow(const Activity &activity)
{
  auto *row = new QFrame;
  row->setProperty("role", activity.problem ? "problem" : "row");

  auto *time = new QLabel(QLocale().toString(activity.time.time(), QLocale::ShortFormat), row);
  time->setProperty("role", "label");
  time->setMinimumWidth(time->fontMetrics().horizontalAdvance(QStringLiteral("00:00")) + 8);

  const auto &colors = theme::colors();
  auto color = colors.ink;
  if (activity.problem)
    color = colors.bad;
  else if (activity.kind == Kind::Connected || activity.kind == Kind::Reconnected || activity.kind == Kind::Updated)
    color = colors.good;
  auto *icon = new QLabel(row);
  icon->setFixedSize(20, 20);
  icon->setPixmap(theme::icon(iconName(activity), color).pixmap(QSize(18, 18), devicePixelRatioF()));

  auto *title = new QLabel(titleOf(activity), row);
  title->setTextFormat(Qt::PlainText);
  title->setWordWrap(true);
  auto *text = new QVBoxLayout;
  text->setSpacing(2);
  text->addWidget(title);
  if (const auto words = noteOf(activity); !words.isEmpty()) {
    auto *note = new QLabel(words, row);
    note->setTextFormat(Qt::PlainText);
    note->setProperty("role", "note");
    note->setWordWrap(true);
    text->addWidget(note);
  }

  auto *layout = new QHBoxLayout(row);
  layout->setContentsMargins(24, 10, 24, 10);
  layout->setSpacing(16);
  layout->addWidget(time, 0, Qt::AlignTop);
  layout->addWidget(icon, 0, Qt::AlignTop);
  layout->addLayout(text, 1);
  if (activity.problem) {
    auto *details = new QPushButton(tr("Details"), row);
    details->setToolTip(tr("Shows this moment in the technical log."));
    connect(details, &QPushButton::clicked, this, [this, line = activity.line] { showDetails(line); });
    layout->addWidget(details);
  }
  return row;
}

void LogPage::showDetails(const QString &line)
{
  m_tabs->setCurrentIndex(Technical);
  m_log->showLine(line);
}

QString LogPage::iconName(const Activity &activity)
{
  if (activity.problem)
    return QStringLiteral("warning");
  switch (activity.kind) {
  case Kind::Copied:
    return QStringLiteral("clipboard");
  case Kind::CopiedImage:
    return QStringLiteral("picture");
  case Kind::Files:
  case Kind::FilesReceived:
    return QStringLiteral("file");
  case Kind::Updating:
  case Kind::Updated:
    return QStringLiteral("download");
  case Kind::Started:
  case Kind::Restarted:
  case Kind::Stopped:
  case Kind::Quit:
    return QStringLiteral("power");
  default:
    return QStringLiteral("laptop");
  }
}

QString LogPage::titleOf(const Activity &activity)
{
  const auto name = activity.computer.isEmpty() ? tr("The server") : activity.computer;
  switch (activity.kind) {
  case Kind::Connected:
    if (activity.toServer)
      return activity.computer.isEmpty() ? tr("Connected to the server") : tr("Connected to %1").arg(name);
    return tr("%1 connected").arg(name);
  case Kind::Disconnected:
    return tr("%1 disconnected").arg(name);
  case Kind::Reconnected:
    if (activity.count > 1)
      return tr("%1 disconnected and came back %2 times").arg(name).arg(activity.count);
    return tr("%1 disconnected, then came back").arg(name);
  case Kind::Unreachable:
    return activity.problem ? tr("%1 can't be reached").arg(name) : tr("%1 couldn't be reached").arg(name);
  case Kind::NameInUse:
    return activity.toServer ? tr("%1 refused the connection").arg(name) : tr("%1 is already connected").arg(name);
  case Kind::NotTrusted:
    return tr("A computer that isn't trusted was refused");
  case Kind::NotInLayout:
    return tr("%1 was refused").arg(name);
  case Kind::Incompatible:
    return tr("%1 has a version that doesn't work with this one").arg(name);
  case Kind::Slow:
    return activity.problem ? tr("The connection to %1 is slow").arg(name)
                            : tr("The connection to %1 was slow").arg(name);
  case Kind::MouseLate:
  case Kind::MouseBusy:
    return activity.count > 1 ? tr("The mouse stuttered %1 times").arg(activity.count) : tr("The mouse stuttered");
  case Kind::Copied:
    return activity.count > 1 ? tr("Copied %1 times on %2").arg(activity.count).arg(name) : tr("Copied on %1").arg(name);
  case Kind::CopiedImage:
    return activity.count > 1 ? tr("%1 pictures copied on %2").arg(activity.count).arg(name)
                              : tr("Picture copied on %1").arg(name);
  case Kind::TooLarge:
    return tr("Too large to be copied to the other computers");
  case Kind::Files:
    return activity.amount == 1 ? tr("1 file sent from %1 to %2").arg(activity.computer, activity.other)
                                : tr("%1 files sent from %2 to %3").arg(activity.amount).arg(activity.computer, activity.other);
  case Kind::FilesReceived:
    return activity.amount == 1 ? tr("1 file or folder received") : tr("%1 files or folders received").arg(activity.amount);
  case Kind::FilesFailed:
    return activity.other.isEmpty() ? tr("The files couldn't be copied")
                                    : tr("The files couldn't be copied to %1").arg(activity.other);
  case Kind::FilesPaused:
    return tr("The files copied here couldn't be read");
  case Kind::Started:
    return tr("Sharing started");
  case Kind::Restarted:
    return tr("Sharing restarted");
  case Kind::Stopped:
    return tr("Sharing stopped");
  case Kind::Quit:
    return tr("The app was closed");
  case Kind::StartFailed:
    return tr("Sharing couldn't start");
  case Kind::Updating:
    return tr("Installing version %1").arg(activity.detail);
  case Kind::Updated:
    return activity.detail.isEmpty() ? tr("New version installed") : tr("Version %1 installed").arg(activity.detail);
  case Kind::UpdateFailed:
    return tr("The new version couldn't be installed");
  }
  return {};
}

QString LogPage::noteOf(const Activity &activity)
{
  const auto lasted = durationText(activity.time.secsTo(activity.until));
  switch (activity.kind) {
  case Kind::Connected:
    return activity.encrypted ? tr("Encrypted connection") : QString();
  case Kind::Reconnected:
    return activity.count > 1 ? tr("Over %1").arg(lasted) : tr("Away for %1").arg(lasted);
  case Kind::Unreachable:
    return activity.problem ? tr("Check that it's on, awake and on the same network. This computer keeps trying.")
                            : tr("For %1").arg(lasted);
  case Kind::NameInUse:
    return activity.toServer
               ? tr("It thinks this computer is still connected. If this lasts, another computer has the same name.")
               : tr("If this lasts, two computers have the same name.");
  case Kind::NotTrusted:
    return tr("If it's one of yours, connect it again and accept its fingerprint.");
  case Kind::NotInLayout:
    return tr("It isn't in the layout. Add it under Screens to let it in.");
  case Kind::Incompatible:
    return tr("Install the same version on both computers.");
  case Kind::Slow:
    return activity.problem ? tr("Messages take %1 ms to go there and back.").arg(activity.amount)
                            : tr("For %1").arg(lasted);
  case Kind::MouseLate:
    return tr("Its moves arrived late from the server, by %1 ms at worst. The network or a busy server can cause it.").arg(activity.amount);
  case Kind::MouseBusy:
    return tr("This computer was busy, for %1 ms at worst.").arg(activity.amount);
  case Kind::TooLarge:
    return tr("The limit is %1 MB. It can be raised under Copy and paste.").arg(qMax(1, activity.amount / 1024));
  case Kind::Files:
  case Kind::FilesReceived:
    return activity.count > 1 ? tr("%1 times").arg(activity.count) : QString();
  case Kind::FilesFailed:
    return tr("Copy them again. Details says what went wrong.");
  case Kind::FilesPaused:
    return tr("This window didn't answer in time. Copy them again in half a minute.");
  case Kind::StartFailed:
    return tr("Another app may be using the same port. Details says what went wrong.");
  case Kind::Updated:
    return tr("The app restarted by itself.");
  case Kind::UpdateFailed:
    return tr("Try again under Help and tools. Details says what went wrong.");
  default:
    return {};
  }
}

QString LogPage::dayText(const QDate &day)
{
  const auto today = QDate::currentDate();
  if (day == today)
    return tr("Today");
  if (day == today.addDays(-1))
    return tr("Yesterday");
  auto text = QLocale().toString(day, QLocale::LongFormat);
  if (!text.isEmpty())
    text[0] = text.at(0).toUpper();
  return text;
}

QString LogPage::durationText(qint64 seconds)
{
  if (seconds < 2)
    return tr("1 second");
  if (seconds < 60)
    return tr("%1 seconds").arg(seconds);
  const auto minutes = seconds / 60;
  if (minutes == 1)
    return tr("1 minute");
  if (minutes < 60)
    return tr("%1 minutes").arg(minutes);
  if (minutes < 48 * 60)
    return tr("%1 h %2 min").arg(minutes / 60).arg(minutes % 60);
  return tr("%1 days").arg(minutes / 60 / 24);
}
