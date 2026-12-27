/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include <QTest>

class ActivityLogTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void connected_secured();
  void awayShortly_isOneInterruption();
  void awayRepeatedly_isCounted();
  void awayLong_isTwoEvents();
  void restart_hidesDepartures();
  void files_replaceTheCopy();
  void copies_areCounted();
  void picture_isRecognised();
  void emptyClipboard_isIgnored();
  void update_isOneEvent();
  void unreachable_endsWhenConnected();
  void nameInUse_goesOnceLetIn();
  void stutter_onlyWhenNoticeable();
  void slow_endsWhenQuick();
  void transferStopped_isAProblem();
  void fileTail_followsARenamedLog();
  void shutdown_isNotAFailure();
  void boot_isOneStart();
  void copyFromBefore_isIgnored();
  void otherLines_areIgnored();
};
