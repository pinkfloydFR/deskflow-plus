/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "StatusBar.h"
#include "common/Constants.h"
#include "common/Settings.h"

#include <QEvent>
#include <QLabel>
#include <QPushButton>
#include <QTimer>

StatusBar::StatusBar(QWidget *parent)
    : QStatusBar{parent},
      m_btnFingerprint{new QPushButton(this)},
      m_lblSecurityIcon{new QLabel(this)},
      m_lblSecurity{new QLabel(this)},
      m_lblStatus{new QLabel(this)},
      m_btnUpdate{new QPushButton(this)},
      m_lblSlowConnection{new QLabel(this)},
      m_retryTimer{new QTimer(this)}
{
  static const auto btnHeight = height() - 2;
  static const auto btnSize = QSize(btnHeight, btnHeight);
  static const auto iconSize = QSize(fontMetrics().height() + 2, fontMetrics().height() + 2);

  m_btnFingerprint->setFlat(true);
  m_btnFingerprint->setIcon(QIcon::fromTheme(QStringLiteral("fingerprint")));
  m_btnFingerprint->setFixedSize(btnSize);
  m_btnFingerprint->setIconSize(iconSize);
  insertPermanentWidget(0, m_btnFingerprint);
  connect(m_btnFingerprint, &QPushButton::clicked, this, &StatusBar::requestShowMyFingerprints);

  m_lblSecurityIcon->setVisible(false);
  m_lblSecurityIcon->setFixedSize(iconSize);
  m_lblSecurityIcon->setScaledContents(true);
  insertPermanentWidget(1, m_lblSecurityIcon);
  m_lblSecurity->setVisible(false);

  setStatusText(tr("%1 is not running").arg(kDisplayName));
  insertPermanentWidget(2, m_lblStatus, 1);
  // the status takes all the room there is, so messages are shown in its place
  connect(this, &QStatusBar::messageChanged, this, [this](const QString &message) {
    m_lblStatus->setText(message.isEmpty() ? m_statusText : message);
  });

  m_lblSlowConnection->setVisible(false);
  insertPermanentWidget(3, m_lblSlowConnection);
  insertPermanentWidget(4, m_lblSecurity);

  m_btnUpdate->setVisible(false);
  m_btnUpdate->setFlat(true);
  m_btnUpdate->setLayoutDirection(Qt::RightToLeft);
  m_btnUpdate->setIcon(QIcon::fromTheme(QStringLiteral("software-updates-release")));
  m_btnUpdate->setFixedHeight(btnHeight);
  m_btnUpdate->setIconSize(iconSize);
  insertPermanentWidget(5, m_btnUpdate);
  connect(m_btnUpdate, &QPushButton::clicked, this, &StatusBar::requestUpdateVersion);

  m_retryTimer->setInterval(1000);
  m_retryTimer->setSingleShot(false);
  connect(m_retryTimer, &QTimer::timeout, this, &StatusBar::updateTimerLabel);

  setContentsMargins(8, 0, 16, 0);
  updateText();
  adjustSize();
}

// clang-format off
void StatusBar::setStatus(ConnectionState connectionState, ProcessState processState, bool isServer)
{
  if (m_retryTimer->isActive())
    m_retryTimer->stop();
  setSecurityIconVisible(false);
  switch (processState) {
    using enum ProcessState;
    case Starting:
      m_connectionInterval = -1;
      setStatusText(tr("%1 is starting...").arg(kDisplayName));
      break;

    case RetryPending:
      m_connectionInterval = -1;
      setStatusText(tr("%1 will retry in a moment...").arg(kDisplayName));
      break;

    case Stopping:
        m_connectionInterval = -1;
      setStatusText(tr("%1 is stopping...").arg(kDisplayName));
      break;

    case Stopped:
      m_connectionInterval = -1;
      setStatusText(tr("%1 is not running").arg(kDisplayName));
      break;

    case Started: {
      switch (connectionState) {
        using enum ConnectionState;

        case Listening: {
          if (isServer) {
            setSecurityIconVisible(true);
            setStatusText(tr("%1 is waiting for clients").arg(kDisplayName));
          }
          break;
        }

        case Connecting:
          updateTimerLabel();
          if (Settings::value(Settings::Client::DynamicConnectionRetry).toBool())
            m_retryTimer->start();
          break;

        case Connected: {
          setSecurityIconVisible(true);
          m_connectionInterval = -1;
          if (!isServer) {
            setStatusText(tr("%1 is connected as client of %2")
                                     .arg(kDisplayName, Settings::value(Settings::Client::RemoteHost).toString()));
          }
          break;
        }

        case Disconnected:
          setStatusText(tr("%1 is disconnected").arg(kDisplayName));
          m_connectionInterval = -1;
          break;
      }
    }
  }
}
// clang-format on
void StatusBar::setServerClients(const QStringList &clients)
{
  if (clients.isEmpty()) {
    setStatusText(tr("%1 is waiting for clients").arg(kDisplayName));
    m_lblStatus->setToolTip("");
    return;
  }
  const auto clientCount = static_cast<int>(clients.size());
  static const auto comma = QStringLiteral(", ");
  static const auto newLine = QStringLiteral("\n");
  //: Shown when in server mode and at least 1 client is connected
  //: %1 is replaced by the app name
  //: %2 will be a list of at least one client
  //: %n will be replaced by the number of clients (n is >=1), it is not requried to be in the translation
  const auto text = tr("%1 is connected, with %n client(s): %2", "", clientCount).arg(kDisplayName, clients.join(comma));
  setStatusText(text);

  const auto toolTipString = clientCount == 1 ? "" : tr("Clients:\n %1").arg(clients.join(newLine));
  m_lblStatus->setToolTip(toolTipString);
}

void StatusBar::setSecurityIconVisible(bool visible)
{
  m_lblSecurityIcon->setVisible(visible);
  m_lblSecurity->setVisible(visible);
}

void StatusBar::setConnectionInterval(int newInterval)
{
  m_connectionInterval = newInterval;
}

bool StatusBar::securityIconVisible() const
{
  return !m_lblSecurityIcon->isHidden();
}

void StatusBar::setBtnFingerprintVisible(bool visible)
{
  m_btnFingerprint->setVisible(visible);
}

void StatusBar::updateFound(const QString &version)
{
  m_btnUpdate->setVisible(true);
  m_btnUpdate->setToolTip(tr("A new version v%1 is available").arg(version));
}

void StatusBar::setSlowConnections(const QMap<QString, int> &computers)
{
  m_slowConnections = computers;
  updateText();
}

void StatusBar::changeEvent(QEvent *e)
{
  QStatusBar::changeEvent(e);
  if (e->type() == QEvent::LanguageChange)
    updateText();
  else if (e->type() == QEvent::PaletteChange)
    setSecurityIcon(m_encrypted);
}

void StatusBar::setStatusText(const QString &text)
{
  m_statusText = text;
  if (currentMessage().isEmpty())
    m_lblStatus->setText(text);
}

void StatusBar::updateText()
{
  m_btnFingerprint->setToolTip(tr("View local fingerprint"));
  m_btnUpdate->setText(tr("Update available"));

  m_lblSlowConnection->setVisible(!m_slowConnections.isEmpty());
  if (!m_slowConnections.isEmpty()) {
    m_lblSlowConnection->setText(
        m_slowConnections.size() == 1 ? tr("Slow connection to %1").arg(m_slowConnections.firstKey())
                                      : tr("Slow connections")
    );
    QStringList lines;
    for (const auto &[name, ms] : m_slowConnections.asKeyValueRange())
      lines.append(tr("%1: %2 ms there and back, which makes the mouse stutter").arg(name).arg(ms));
    lines.append(tr("A wired connection, or turning off Wi-Fi power saving, usually helps."));
    m_lblSlowConnection->setToolTip(lines.join(QLatin1Char('\n')));
  }
  setSecurityLevel(m_securityLevel);
}

void StatusBar::updateTimerLabel()
{
  QString text;
  if (m_connectionInterval < 2 || !Settings::value(Settings::Client::DynamicConnectionRetry).toBool()) {
    text = tr("%1 is connecting...").arg(kDisplayName);
  } else {
    text = tr("%1 is waiting %2 seconds before the next retry").arg(kDisplayName, QString::number(m_connectionInterval));
    m_connectionInterval--;
  }
  setStatusText(text);
}

void StatusBar::setSecurityIcon(bool encrypted)
{
  const auto icon = QIcon::fromTheme(encrypted ? QIcon::ThemeIcon::SecurityHigh : QIcon::ThemeIcon::SecurityLow);
  m_lblSecurityIcon->setPixmap(icon.pixmap(QSize(32, 32)));
  m_encrypted = encrypted;
  setSecurityLevel(m_securityLevel);
}

void StatusBar::setSecurityLevel(const QString &securityLevel)
{
  m_securityLevel = securityLevel;
  const auto txt = m_encrypted ? tr("%1 Encryption Enabled").arg(m_securityLevel) : tr("Encryption Disabled");
  m_lblSecurityIcon->setToolTip(txt);
  m_lblSecurity->setToolTip(txt);
  m_lblSecurity->setText(m_encrypted ? tr("Encrypted connection") : tr("Encryption is off"));
}
