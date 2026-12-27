/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include <QElapsedTimer>
#include <QTest>

class UserShellTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void init();
  void sameClipboard_isAskedOnce();
  void asking_doesNotWait();
  void changedClipboard_isAskedAgain();
  void unreadClipboard_isNotRemembered();
  void unknownVersion_isNeverRemembered();
};
