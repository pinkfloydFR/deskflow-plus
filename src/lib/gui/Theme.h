/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QColor>
#include <QIcon>
#include <QString>

class QWidget;

// The app's colours, in light and dark. Follows the system unless the user picked one.
namespace deskflow::gui::theme {

//! What the theme setting says
enum class Mode
{
  System,
  Light,
  Dark
};

struct Colors
{
  QColor background;
  QColor panel;
  QColor sidebar;
  QColor hover;
  QColor ink;
  QColor soft;
  QColor line;
  QColor border;
  QColor accent;
  QColor accentInk; //!< text on the accent colour
  QColor accentBackground;
  QColor good;
  QColor bad;
  QColor badBackground;
  QColor screen;
  QColor screenBorder;
};

Mode modeFromString(const QString &mode);
QString modeToString(Mode mode);

//! Applies the theme setting, and from then on follows the setting and the system
void install();

bool isDark();

//! The colours in use now
const Colors &colors();

//! Sets a property the style sheet goes by, and restyles the widget if that changed it
void setStyleProperty(QWidget *widget, const char *name, const QString &value);

//! Lines up what's in the tabs and groups of \p dialog with their titles, and what goes with a checkable group
//! with that group's text
void alignContents(QWidget *dialog);

//! One of the app's line icons, drawn in \p color, and in \p checkedColor when its button is checked
QIcon icon(const QString &name, const QColor &color, const QColor &checkedColor = QColor());

} // namespace deskflow::gui::theme
