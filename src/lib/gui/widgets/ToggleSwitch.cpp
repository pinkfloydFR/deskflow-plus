/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ToggleSwitch.h"

#include "gui/Theme.h"

#include <QPainter>

ToggleSwitch::ToggleSwitch(QWidget *parent) : QAbstractButton(parent)
{
  setCheckable(true);
  setCursor(Qt::PointingHandCursor);
  setFocusPolicy(Qt::StrongFocus);
  setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

QSize ToggleSwitch::sizeHint() const
{
  // the switch, and room around it for the focus ring
  return {46, 28};
}

void ToggleSwitch::paintEvent(QPaintEvent *)
{
  const auto &colors = deskflow::gui::theme::colors();
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing);
  if (!isEnabled())
    painter.setOpacity(0.45);

  const QRectF track((width() - 40) / 2.0, (height() - 22) / 2.0, 40, 22);
  if (isChecked()) {
    painter.setPen(Qt::NoPen);
    painter.setBrush(colors.accent);
    painter.drawRoundedRect(track, 11, 11);
    painter.setBrush(colors.accentInk);
    painter.drawEllipse(QRectF(track.right() - 19, track.top() + 3, 16, 16));
  } else {
    painter.setPen(QPen(colors.soft, 1.5));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(track.adjusted(0.75, 0.75, -0.75, -0.75), 10.25, 10.25);
    painter.setPen(Qt::NoPen);
    painter.setBrush(colors.soft);
    painter.drawEllipse(QRectF(track.left() + 4, track.top() + 4, 14, 14));
  }

  if (hasFocus()) {
    painter.setPen(QPen(colors.accent, 1.5));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(track.adjusted(-2.25, -2.25, 2.25, 2.25), 13.25, 13.25);
  }
}
