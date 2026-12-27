/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "Theme.h"

#include "StyleUtils.h"
#include "common/Settings.h"

#include <QApplication>
#include <QBuffer>
#include <QFontMetrics>
#include <QGroupBox>
#include <QHelpEvent>
#include <QImageReader>
#include <QMap>
#include <QLayout>
#include <QPalette>
#include <QPixmap>
#include <QProxyStyle>
#include <QStyle>
#include <QStyleHints>
#include <QStyleOptionComplex>
#include <QTabWidget>
#include <QTextDocument>
#include <QToolTip>
#include <QWidget>

namespace deskflow::gui::theme {

namespace {

const Colors kLight = {
    .background = QColor(0xF4F6F8),
    .panel = QColor(0xFFFFFF),
    .sidebar = QColor(0xE9EDF2),
    .hover = QColor(0xEEF2F6),
    .ink = QColor(0x17212E),
    .soft = QColor(0x566475),
    .line = QColor(0xD8DEE5),
    .border = QColor(0xA9B5C1),
    .accent = QColor(0x0A5E8C),
    .accentInk = QColor(0xFFFFFF),
    .accentBackground = QColor(0xE3EFF6),
    .good = QColor(0x1B7F4B),
    .bad = QColor(0xB3261E),
    .badBackground = QColor(0xFBEAE8),
    .screen = QColor(0xDCE5ED),
    .screenBorder = QColor(0x8798A9),
};

const Colors kDark = {
    .background = QColor(0x252C35),
    .panel = QColor(0x2D3540),
    .sidebar = QColor(0x1F252D),
    .hover = QColor(0x38424E),
    .ink = QColor(0xEDF1F5),
    .soft = QColor(0xAAB6C3),
    .line = QColor(0x414C59),
    .border = QColor(0x66758A),
    .accent = QColor(0x8CC4F0),
    .accentInk = QColor(0x122230),
    .accentBackground = QColor(0x34485A),
    .good = QColor(0x6FCF97),
    .bad = QColor(0xFF9C92),
    .badBackground = QColor(0x4A3336),
    .screen = QColor(0x3A4552),
    .screenBorder = QColor(0x8292A3),
};

// drawn on an 18 by 18 grid
const QMap<QString, QByteArray> &iconShapes()
{
  static const QMap<QString, QByteArray> shapes = {
      {QStringLiteral("screens"),
       R"(<rect x="1.5" y="6" width="6.5" height="6"/><rect x="8" y="3" width="8.5" height="9"/>)"},
      {QStringLiteral("clipboard"),
       R"(<rect x="3.5" y="3.5" width="11" height="12.5" rx="1"/><path d="M6.5 2h5v3h-5zM6.5 9h5M6.5 12h5"/>)"},
      {QStringLiteral("keyboard"),
       R"(<rect x="1.5" y="4.5" width="15" height="9.5" rx="1"/><path d="M4.5 7.5h.1M7.5 7.5h.1M10.5 7.5h.1M13.5 7.5h.1M5.5 11h7"/>)"},
      {QStringLiteral("mouse"), R"(<rect x="4.5" y="2" width="9" height="14" rx="4.5"/><path d="M9 5v3"/>)"},
      {QStringLiteral("lock"),
       R"(<rect x="3.5" y="8" width="11" height="8" rx="1"/><path d="M6 8V5.5a3 3 0 0 1 6 0V8"/>)"},
      {QStringLiteral("sliders"),
       R"(<path d="M2 5h6M12 5h4M2 13h3M9 13h7"/><circle cx="10" cy="5" r="2"/><circle cx="7" cy="13" r="2"/>)"},
      {QStringLiteral("log"), R"(<path d="M3 4h12M3 9h12M3 14h7"/>)"},
      {QStringLiteral("help"),
       R"(<circle cx="9" cy="9" r="7"/><path d="M6.8 7.2a2.2 2.2 0 1 1 3.4 1.9c-.8.5-1.2.9-1.2 1.7M9 13.1v.1"/>)"},
      {QStringLiteral("check"), R"(<path d="M3.5 9.5l3.5 3.5 7.5-8"/>)"},
      {QStringLiteral("warning"), R"(<path d="M9 2.5L16.5 15.5h-15zM9 7.5v3.5M9 13.2v.1"/>)"},
      {QStringLiteral("download"), R"(<path d="M9 3v8M5.5 8L9 11.5 12.5 8M3 15h12"/>)"},
      {QStringLiteral("shield"), R"(<path d="M9 2l6 2v4.5c0 3.5-2.4 6-6 7.5-3.6-1.5-6-4-6-7.5V4z"/>)"},
      {QStringLiteral("shield-check"),
       R"(<path d="M9 2l6 2v4.5c0 3.5-2.4 6-6 7.5-3.6-1.5-6-4-6-7.5V4zM6.3 9l2 2 3.4-3.8"/>)"},
      {QStringLiteral("export"), R"(<path d="M9 11.5v-8M5.5 6.5L9 3l3.5 3.5M3 10.5V15h12v-4.5"/>)"},
      {QStringLiteral("laptop"), R"(<rect x="3.5" y="3.5" width="11" height="8" rx="1"/><path d="M1.5 14.5h15"/>)"},
      {QStringLiteral("file"), R"(<path d="M4 2h6.5L14 5.5V16H4zM10.5 2v3.5H14"/>)"},
      {QStringLiteral("picture"),
       R"(<rect x="2" y="3" width="14" height="12" rx="1"/><path d="M2 12.5l4-4 3.5 3.5 2.5-2.5 4 4"/><circle cx="11.5" cy="6.5" r="1"/>)"},
      {QStringLiteral("power"), R"(<path d="M9 2v6.5M5.2 4.8a6 6 0 1 0 7.6 0"/>)"},
      {QStringLiteral("add"), R"(<path d="M9 3.5v11M3.5 9h11"/>)"},
  };
  return shapes;
}

QPixmap drawIcon(const QString &name, const QColor &color, int size)
{
  auto svg = QByteArrayLiteral(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 18 18" width="18" height="18" )"
                               R"(fill="none" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" stroke=")"
             ) +
             color.name().toLatin1() + "\">" + iconShapes().value(name) + "</svg>";
  QBuffer buffer(&svg);
  buffer.open(QIODevice::ReadOnly);
  QImageReader reader(&buffer, "svg");
  reader.setScaledSize(QSize(size, size));
  return QPixmap::fromImage(reader.read());
}

//! Fusion, with outlines of fields and boxes that show on a dark background too
class Style : public QProxyStyle
{
public:
  Style() : QProxyStyle(QStringLiteral("fusion"))
  {
  }

  void drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter, const QWidget *widget)
      const override
  {
    switch (element) {
    case PE_IndicatorCheckBox:
    case PE_IndicatorRadioButton:
    case PE_FrameLineEdit: {
      const Outlined outlined(option);
      QProxyStyle::drawPrimitive(element, option, painter, widget);
      break;
    }
    default:
      QProxyStyle::drawPrimitive(element, option, painter, widget);
    }
  }

  void drawComplexControl(
      ComplexControl control, const QStyleOptionComplex *option, QPainter *painter, const QWidget *widget
  ) const override
  {
    if (control != CC_ComboBox && control != CC_SpinBox) {
      QProxyStyle::drawComplexControl(control, option, painter, widget);
      return;
    }
    const Outlined outlined(option);
    QProxyStyle::drawComplexControl(control, option, painter, widget);
  }

private:
  //! Fusion makes its outlines from the window's colour, darkened by 40%, so that's what is changed for a while
  class Outlined
  {
  public:
    explicit Outlined(const QStyleOption *option)
        : m_option{const_cast<QStyleOption *>(option)},
          m_palette{option->palette}
    {
      const bool enabled = option->state.testFlag(State_Enabled);
      m_option->palette.setColor(QPalette::Window, (enabled ? colors().border : colors().line).lighter(140));
    }
    ~Outlined()
    {
      m_option->palette = m_palette;
    }
    Q_DISABLE_COPY_MOVE(Outlined)

  private:
    QStyleOption *m_option;
    QPalette m_palette;
  };
};

//! Breaks tips into short lines, as Qt shows plain text on a single one however long it is
class ToolTipWrapper : public QObject
{
public:
  using QObject::QObject;

  bool eventFilter(QObject *watched, QEvent *event) override
  {
    if (event->type() != QEvent::ToolTip)
      return false;
    auto *widget = qobject_cast<QWidget *>(watched);
    // Qt wraps the ones with formatting
    if (!widget || widget->toolTip().isEmpty() || Qt::mightBeRichText(widget->toolTip()))
      return false;
    const auto *help = static_cast<QHelpEvent *>(event);
    QToolTip::showText(help->globalPos(), wrapped(widget->toolTip()), widget, QRect(), widget->toolTipDuration());
    event->accept();
    return true;
  }

private:
  static QString wrapped(const QString &text)
  {
    const int maxWidth = 340;
    const QFontMetrics metrics(QToolTip::font());
    QStringList lines;
    for (const auto &paragraph : text.split(QLatin1Char('\n'))) {
      QString line;
      for (const auto &word : paragraph.split(QLatin1Char(' '))) {
        const auto longer = line.isEmpty() ? word : line + QLatin1Char(' ') + word;
        if (!line.isEmpty() && metrics.horizontalAdvance(longer) > maxWidth) {
          lines.append(line);
          line = word;
        } else {
          line = longer;
        }
      }
      lines.append(line);
    }
    return lines.join(QLatin1Char('\n'));
  }
};

QPalette makePalette(const Colors &c)
{
  QPalette palette;
  palette.setColor(QPalette::Window, c.panel);
  palette.setColor(QPalette::WindowText, c.ink);
  palette.setColor(QPalette::Base, c.panel);
  palette.setColor(QPalette::AlternateBase, c.background);
  palette.setColor(QPalette::ToolTipBase, c.panel);
  palette.setColor(QPalette::ToolTipText, c.ink);
  palette.setColor(QPalette::PlaceholderText, c.soft);
  palette.setColor(QPalette::Text, c.ink);
  palette.setColor(QPalette::Button, c.panel);
  palette.setColor(QPalette::ButtonText, c.ink);
  palette.setColor(QPalette::BrightText, c.bad);
  palette.setColor(QPalette::Light, c.panel.lighter(130));
  palette.setColor(QPalette::Midlight, c.line);
  palette.setColor(QPalette::Mid, c.border);
  palette.setColor(QPalette::Dark, c.border.darker(130));
  palette.setColor(QPalette::Shadow, c.border.darker(180));
  palette.setColor(QPalette::Highlight, c.accent);
  palette.setColor(QPalette::HighlightedText, c.accentInk);
  palette.setColor(QPalette::Accent, c.accent);
  palette.setColor(QPalette::Link, c.accent);
  palette.setColor(QPalette::LinkVisited, c.bad);

  // halfway to the background, so it reads as off in either theme
  const auto faded = QColor(
      (c.soft.red() + c.panel.red()) / 2, (c.soft.green() + c.panel.green()) / 2, (c.soft.blue() + c.panel.blue()) / 2
  );
  for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
    palette.setColor(QPalette::Disabled, role, faded);
  palette.setColor(QPalette::Disabled, QPalette::Highlight, c.line);
  return palette;
}

QString makeStyleSheet(const Colors &c, const QPalette &palette)
{
  auto sheet = QStringLiteral(R"(
QPushButton { min-height: 32px; padding: 0 14px; border: 1px solid @border; border-radius: 5px; background: @panel;
  color: @ink; font-weight: 600; }
QPushButton:hover { background: @hover; }
QPushButton:pressed { background: @line; }
QPushButton:focus { border-color: @accent; }
QPushButton:disabled { color: @faded; border-color: @line; background: @panel; }
QPushButton[flat="true"] { border: 1px solid transparent; background: transparent; padding: 0 6px; font-weight: 400; }
QPushButton[flat="true"]:hover { background: @hover; }
QPushButton[flat="true"]:focus { border-color: @accent; }
QPushButton[kind="primary"] { background: @accent; border-color: @accent; color: @accentInk; }
QPushButton[kind="primary"]:disabled { background: @line; border-color: @line; color: @faded; }
QPushButton[kind="link"] { border: 1px solid transparent; background: transparent; color: @accent; padding: 0;
  text-align: left; min-height: 24px; }
QPushButton[kind="link"]:hover { text-decoration: underline; }
QPushButton[kind="link"]:focus { border-color: @accent; }
QPushButton[kind="icon"] { padding: 0; min-width: 32px; }

QPushButton[kind="nav"] { min-height: 40px; text-align: left; padding: 0 12px; border: none;
  border-left: 3px solid transparent; border-radius: 5px; background: transparent; font-weight: 400; }
QPushButton[kind="nav"]:hover { background: @line; }
QPushButton[kind="nav"]:checked { background: @panel; color: @accent; font-weight: 600; border-left-color: @accent; }
QPushButton[kind="nav"]:focus { border-left-color: @accent; }
QPushButton[kind="nav"]::menu-indicator { image: none; width: 0; }

QLabel[role="title"] { font-size: 22px; font-weight: 600; }
QLabel[role="name"] { font-size: 18px; font-weight: 600; }
QLabel[role="heading"] { font-size: 15px; font-weight: 600; }
QLabel[role="note"] { color: @soft; font-size: 13px; }
QLabel[role="label"] { color: @soft; }
QLabel[role="day"] { color: @soft; font-weight: 600; padding: 14px 24px 6px 24px; border-bottom: 1px solid @line; }
QLabel[tone="good"] { color: @good; font-weight: 600; }
QLabel[tone="bad"] { color: @bad; font-weight: 600; }
QLabel[tone="neutral"] { color: @soft; font-weight: 600; }

QFrame#sidebar { background: @sidebar; border: none; border-right: 1px solid @line; }
QFrame#sharing { border: none; border-top: 1px solid @border; }
QFrame#header { background: @panel; border: none; border-bottom: 1px solid @line; }
QWidget#canvas { background: @background; }
QFrame#details { background: @panel; border: none; border-left: 1px solid @line; }
QFrame#rule { background: @line; border: none; max-height: 1px; min-height: 1px; }
QFrame#advice { background: @badBackground; border: 1px solid @bad; border-radius: 6px; }
QFrame[role="row"], QFrame[role="problem"] { border: none; border-bottom: 1px solid @line; }
QFrame[role="problem"] { background: @badBackground; }
QFrame#footer { border: none; border-top: 1px solid @line; }
QStatusBar { background: @panel; border-top: 1px solid @line; min-height: 36px; }
QStatusBar::item { border: none; }
QStatusBar QPushButton[flat="true"], QStatusBar QLabel { color: @soft; font-size: 13px; }

QRadioButton[card="true"] { border: 1px solid @border; border-radius: 6px; padding: 16px; spacing: 12px; }
QRadioButton[card="true"]:hover { background: @hover; }
QRadioButton[card="true"]:checked, QRadioButton[card="true"]:focus { border-color: @accent; }
QRadioButton[card="true"]:checked { background: @accentBackground; }

QTabWidget::pane { border: none; border-top: 1px solid @line; }
QTabWidget[single="true"]::pane { border: none; }
QTabBar::tab { padding: 8px 4px; margin-right: 20px; color: @soft; background: transparent; border: none;
  border-bottom: 3px solid transparent; }
QTabBar::tab:selected { color: @ink; border-bottom-color: @accent; }
QTabBar::tab:hover, QTabBar::tab:focus { color: @ink; }

QGroupBox { border: none; margin-top: 30px; padding: 0; font-weight: 600; }
QGroupBox[title=""] { margin-top: 0; }
QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left; padding: 6px 0 0 0; }
QGroupBox[checkable="false"]::title { left: -2px; }
QGroupBox QWidget { font-weight: 400; }
QGroupBox QPushButton { font-weight: 600; }

QScrollArea { border: none; background: transparent; }
QMenu, QMessageBox QLabel { font-size: 14px; }
QToolTip { background: @panel; color: @ink; border: 1px solid @border; padding: 4px; }
)");

  // longest names first, so @accentInk isn't read as @accent
  const QList<std::pair<QString, QColor>> names = {
      {QStringLiteral("@accentBackground"), c.accentBackground},
      {QStringLiteral("@accentInk"), c.accentInk},
      {QStringLiteral("@accent"), c.accent},
      {QStringLiteral("@badBackground"), c.badBackground},
      {QStringLiteral("@bad"), c.bad},
      {QStringLiteral("@background"), c.background},
      {QStringLiteral("@border"), c.border},
      {QStringLiteral("@faded"), palette.color(QPalette::Disabled, QPalette::ButtonText)},
      {QStringLiteral("@good"), c.good},
      {QStringLiteral("@hover"), c.hover},
      {QStringLiteral("@ink"), c.ink},
      {QStringLiteral("@line"), c.line},
      {QStringLiteral("@panel"), c.panel},
      {QStringLiteral("@sidebar"), c.sidebar},
      {QStringLiteral("@soft"), c.soft},
  };
  for (const auto &[name, color] : names)
    sheet.replace(name, color.name());
  return sheet;
}

//! Repaints everything in the colours of the scheme in use
void apply()
{
  const auto palette = makePalette(colors());
  QApplication::setPalette(palette);
  updateIconTheme();
  qApp->setStyleSheet(makeStyleSheet(colors(), palette));
}

//! Hands the setting to Qt, which draws the title bar to match and works out what the system uses
void applySetting()
{
  auto scheme = Qt::ColorScheme::Unknown;
  switch (modeFromString(Settings::value(Settings::Gui::Theme).toString())) {
  case Mode::Light:
    scheme = Qt::ColorScheme::Light;
    break;
  case Mode::Dark:
    scheme = Qt::ColorScheme::Dark;
    break;
  case Mode::System:
    break;
  }
  QGuiApplication::styleHints()->setColorScheme(scheme);
  apply();
}

} // namespace

Mode modeFromString(const QString &mode)
{
  if (mode == QStringLiteral("light"))
    return Mode::Light;
  if (mode == QStringLiteral("dark"))
    return Mode::Dark;
  return Mode::System;
}

QString modeToString(Mode mode)
{
  switch (mode) {
  case Mode::Light:
    return QStringLiteral("light");
  case Mode::Dark:
    return QStringLiteral("dark");
  case Mode::System:
    break;
  }
  return QStringLiteral("system");
}

void install()
{
  QApplication::setStyle(new Style);
  qApp->installEventFilter(new ToolTipWrapper(qApp));
#ifdef Q_OS_WIN
  auto font = QApplication::font();
  font.setPointSizeF(10.5);
  QApplication::setFont(font);
#endif

  QObject::connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, qApp, [] { apply(); });
  QObject::connect(Settings::instance(), &Settings::settingsChanged, qApp, [](const QString &key) {
    if (key == Settings::Gui::Theme)
      applySetting();
  });
  applySetting();
}

bool isDark()
{
  return QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
}

const Colors &colors()
{
  return isDark() ? kDark : kLight;
}

void setStyleProperty(QWidget *widget, const char *name, const QString &value)
{
  if (widget->property(name).toString() == value)
    return;
  widget->setProperty(name, value);
  widget->style()->unpolish(widget);
  widget->style()->polish(widget);
}

void alignContents(QWidget *dialog)
{
  const auto setSides = [](const QWidget *widget, int left) {
    if (auto *layout = widget->layout()) {
      const auto margins = layout->contentsMargins();
      layout->setContentsMargins(left, margins.top(), 0, margins.bottom());
    }
  };
  for (const auto *tabs : dialog->findChildren<QTabWidget *>()) {
    for (int i = 0; i < tabs->count(); ++i)
      setSides(tabs->widget(i), 0);
  }
  for (auto *group : dialog->findChildren<QGroupBox *>()) {
    // Qt leaves room for the ampersand of a title it doesn't show, which moves the title off the edge
    if (!group->isCheckable())
      group->setTitle(group->title().remove(QLatin1Char('&')));
    const auto *style = group->style();
    const auto box = style->pixelMetric(QStyle::PM_IndicatorWidth, nullptr, group) +
                     style->pixelMetric(QStyle::PM_CheckBoxLabelSpacing, nullptr, group);
    setSides(group, group->isCheckable() ? box : 0);
  }
}

QIcon icon(const QString &name, const QColor &color, const QColor &checkedColor)
{
  QIcon result;
  // enough sizes to stay sharp at any display scale
  for (const auto size : {18, 27, 36, 54}) {
    result.addPixmap(drawIcon(name, color, size), QIcon::Normal, QIcon::Off);
    if (checkedColor.isValid())
      result.addPixmap(drawIcon(name, checkedColor, size), QIcon::Normal, QIcon::On);
  }
  return result;
}

} // namespace deskflow::gui::theme
