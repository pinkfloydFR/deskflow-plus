/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QAbstractButton>

//! An on/off switch, for settings that apply as soon as they're flipped
class ToggleSwitch : public QAbstractButton
{
  Q_OBJECT

public:
  explicit ToggleSwitch(QWidget *parent = nullptr);

  QSize sizeHint() const override;

protected:
  void paintEvent(QPaintEvent *event) override;
};
