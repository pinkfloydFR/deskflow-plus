/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ComputerLayoutTests.h"

#include "common/Settings.h"
#include "gui/config/ServerConfig.h"
#include "gui/HomePage.h"
#include "gui/widgets/ComputerLayoutView.h"

#include <QGraphicsItem>

namespace {

const Computer *find(const ServerConfig &config, const QString &name)
{
  for (const auto &computer : config.computers()) {
    if (computer.name() == name)
      return &computer;
  }
  return nullptr;
}

// the canvas item drawn at the given layout rectangle
QGraphicsItem *itemAt(const ComputerLayoutView *view, const QRect &rect)
{
  for (auto *item : view->scene()->items()) {
    if (item->sceneBoundingRect() == QRectF(rect))
      return item;
  }
  return nullptr;
}

// press on the middle of an item and drag it by some screen pixels
void drag(ComputerLayoutView *view, const QGraphicsItem *item, const QPoint &by)
{
  const auto start = view->mapFromScene(item->sceneBoundingRect().center());
  QTest::mousePress(view->viewport(), Qt::LeftButton, {}, start);
  QTest::mouseMove(view->viewport(), start + by / 2);
  QTest::mouseMove(view->viewport(), start + by);
  QTest::mouseRelease(view->viewport(), Qt::LeftButton, {}, start + by);
}

} // namespace

void ComputerLayoutTests::initTestCase()
{
  QDir dir;
  QVERIFY(dir.mkpath(m_settingsPath));

  // settings from before the free-form layout: laptop left of the server and tv above it in the 5 wide grid
  QFile file(m_settingsFile);
  QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
  file.write(R"([core]
coreMode=2
computerName=server
[computer_server]
name=server
[computer_laptop]
name=laptop
[computer_tv]
name=tv
[internalConfig]
screens\size=15
screens\3\name=tv
screens\7\name=laptop
screens\8\name=server
)");
  file.close();

  Settings::setSettingsFile(m_settingsFile);
  Settings::setStateFile(m_stateFile);
}

void ComputerLayoutTests::legacyGridBecomesTouchingLayout()
{
  ServerConfig config;
  const auto *server = find(config, "server");
  const auto *laptop = find(config, "laptop");
  const auto *tv = find(config, "tv");
  QVERIFY(server && laptop && tv);
  QVERIFY(server->hasLayout() && laptop->hasLayout() && tv->hasLayout());

  const auto &s = server->layoutRect();
  const auto &l = laptop->layoutRect();
  const auto &t = tv->layoutRect();

  // the laptop's right edge is the server's left edge, and they share some height
  QCOMPARE(l.x() + l.width(), s.x());
  QVERIFY(l.top() < s.bottom() && s.top() < l.bottom());

  // the tv's bottom edge is the server's top edge, and they share some width
  QCOMPARE(t.y() + t.height(), s.y());
  QVERIFY(t.left() < s.right() && s.left() < t.right());
}

void ComputerLayoutTests::writesLayoutSection()
{
  ServerConfig config;
  QString text;
  QTextStream stream(&text);
  stream << config;

  QVERIFY(text.contains("section: layout"));
  QVERIFY(!text.contains("section: links"));
  for (const auto &name : {QStringLiteral("server"), QStringLiteral("laptop"), QStringLiteral("tv")}) {
    const auto rect = find(config, name)->layoutRect();
    const auto line =
        QStringLiteral("\t%1 = %2,%3,%4,%5").arg(name).arg(rect.x()).arg(rect.y()).arg(rect.width()).arg(rect.height());
    QVERIFY2(text.contains(line), qPrintable(line));
  }
}

void ComputerLayoutTests::pageShowsEveryComputer()
{
  ServerConfig config;
  HomePage page(config);
  page.setMode(Settings::CoreMode::Server);
  page.resize(1100, 700);
  page.show();
  QVERIFY(QTest::qWaitForWindowExposed(&page));

  const auto *view = page.findChild<ComputerLayoutView *>();
  QVERIFY(view != nullptr);
  QCOMPARE(view->scene()->items().size(), 3);

  // every computer is fitted into the view
  const auto visible = view->mapToScene(view->viewport()->rect()).boundingRect();
  for (const auto *item : view->scene()->items())
    QVERIFY(visible.contains(item->sceneBoundingRect()));

  if (const auto snapshot = qEnvironmentVariable("DESKFLOW_LAYOUT_SNAPSHOT"); !snapshot.isEmpty())
    page.grab().save(snapshot);
}

void ComputerLayoutTests::dragMovesComputer()
{
  ServerConfig config;
  HomePage page(config);
  page.setMode(Settings::CoreMode::Server);
  page.resize(1100, 700);
  page.show();
  QVERIFY(QTest::qWaitForWindowExposed(&page));
  auto *view = page.findChild<ComputerLayoutView *>();

  auto *laptop = itemAt(view, find(config, "laptop")->layoutRect());
  QVERIFY(laptop != nullptr);
  const auto before = laptop->pos();

  // down and away from everything, into empty space
  drag(view, laptop, QPoint(-40, 120));
  QVERIFY(laptop->pos().x() < before.x());
  QVERIFY(laptop->pos().y() > before.y());
}

void ComputerLayoutTests::dragOntoAnotherSpringsBack()
{
  ServerConfig config;
  HomePage page(config);
  page.setMode(Settings::CoreMode::Server);
  page.resize(1100, 700);
  page.show();
  QVERIFY(QTest::qWaitForWindowExposed(&page));
  auto *view = page.findChild<ComputerLayoutView *>();

  auto *laptop = itemAt(view, find(config, "laptop")->layoutRect());
  const auto *server = itemAt(view, find(config, "server")->layoutRect());
  QVERIFY(laptop != nullptr && server != nullptr);
  const auto before = laptop->pos();

  // drop the laptop right on top of the server
  const auto by = view->mapFromScene(server->sceneBoundingRect().center()) -
                  view->mapFromScene(laptop->sceneBoundingRect().center());
  drag(view, laptop, by);
  QCOMPARE(laptop->pos(), before);
}

void ComputerLayoutTests::reportedMonitorsGrowAwayFromServer()
{
  ServerConfig config;
  const auto server = find(config, "server")->layoutRect();
  const auto before = find(config, "laptop")->layoutRect();

  // the laptop, left of the server, turns out to have a portrait monitor left of its main one
  const QList<QRect> monitors = {QRect(-1080, -400, 1080, 1920), QRect(0, 0, 1920, 1080)};
  QVERIFY(config.updateComputerMonitors("laptop", monitors));

  const auto *laptop = find(config, "laptop");
  const auto after = laptop->layoutRect();
  QCOMPARE(after.size(), QSize(3000, 1920));

  // it grew leftwards, so it still touches the server
  QCOMPARE(after.x() + after.width(), server.x());
  QCOMPARE(after.x() + after.width(), before.x() + before.width());
  QCOMPARE(laptop->monitors().at(0), QRect(0, 0, 1080, 1920));
  QCOMPARE(laptop->monitors().at(1), QRect(1080, 400, 1920, 1080));

  // the same report again changes nothing
  QVERIFY(!config.updateComputerMonitors("laptop", monitors));
}

void ComputerLayoutTests::reportedMonitorsIgnoredForServerAndUnknown()
{
  ServerConfig config;
  const auto server = find(config, "server")->layoutRect();
  QVERIFY(!config.updateComputerMonitors("server", {QRect(0, 0, 640, 480)}));
  QCOMPARE(find(config, "server")->layoutRect(), server);

  QVERIFY(!config.updateComputerMonitors("nobody", {QRect(0, 0, 640, 480)}));
  QVERIFY(!config.updateComputerMonitors("laptop", {}));
}

void ComputerLayoutTests::localMonitorComesBack()
{
  ServerConfig config;
  const QRect main(0, 0, 1920, 1200);
  const QRect second(1920, -240, 2560, 1440);

  QVERIFY(config.updateLocalMonitors({main, second}));
  const auto both = find(config, "server")->layoutRect();
  QCOMPARE(both.size(), QSize(4480, 1440));
  QCOMPARE(find(config, "server")->monitors().size(), 2);

  // the second monitor isn't up yet, as can happen at sign-in: the main one stays where it was
  QVERIFY(config.updateLocalMonitors({main}));
  const auto *server = find(config, "server");
  QCOMPARE(server->monitors().size(), 1);
  QCOMPARE(server->layoutRect(), QRect(both.topLeft() + QPoint(0, 240), main.size()));

  // and once it is, the layout is as it was
  QVERIFY(config.updateLocalMonitors({main, second}));
  QCOMPARE(find(config, "server")->layoutRect(), both);
  QCOMPARE(find(config, "server")->monitors().size(), 2);

  QVERIFY(!config.updateLocalMonitors({main, second}));
  QVERIFY(!config.updateLocalMonitors(QList<QRect>()));
}

QTEST_MAIN(ComputerLayoutTests)
