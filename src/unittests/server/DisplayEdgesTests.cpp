// Created for Deskflow Edges by Albert7519 on 2026-12-27.
// SPDX-FileCopyrightText: 2026 Albert7519
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
#include "DisplayEdgesTests.h"

#include "arch/Arch.h"
#include "common/Settings.h"
#include "server/Config.h"
#include "common/DisplayEdges.h"

#include <QTemporaryDir>
#include <sstream>

using namespace deskflow::server;

void DisplayEdgesTests::concaveDesktop()
{
  // A 1600x1200 display with a 900x800 laptop at its lower right.
  const DisplayEdges layout{{{{0, 1600}, {0, 1200}}, {{1600, 2500}, {600, 1400}}}};
  const Span width{0, 2500};
  const Span height{0, 1400};
  for (int y = 0; y < 1200; ++y) {
    const auto row = layout.row(y);
    QVERIFY(row);
    // The upper edge exits right, but both sides of the local seam stay local.
    QCOMPARE(row->project(1599, width, 1), y < 600 ? 2499 : 1599);
    QCOMPARE(row->project(1598, width, 1), 1598);
    if (y >= 600)
      QCOMPARE(row->project(1600, width, 1), 1600);
    else
      QCOMPARE(row->enterHigh(0, 1), 1598);
  }
  for (int x = 1600; x < 2500; ++x) {
    const auto column = layout.column(x);
    QVERIFY(column);
    QCOMPARE(column->project(600, height, 1), 0);
    QCOMPARE(column->project(601, height, 1), 601);
    QCOMPARE(column->enterLow(0, 1), 601);
    QCOMPARE(column->enterLow(13, 1), 613);
    QCOMPARE(column->enterLow(9000, 1), 1399);
  }
}

void DisplayEdgesTests::negativeOrigins()
{
  const DisplayEdges layout{{{{-1200, 0}, {-300, 500}}, {{0, 1600}, {0, 1000}}}};
  const auto row = layout.row(800);
  const auto column = layout.column(-50);
  QVERIFY(row && column);
  QCOMPARE(row->project(0, {-1200, 1600}, 1), -1200);
  QCOMPARE(row->enterLow(0, 1), 1);
  QCOMPARE(column->project(499, {-300, 1000}, 1), 999);
  QCOMPARE(column->enterHigh(0, 1), 498);
  QCOMPARE(column->enterHigh(9999, 1), -300);
}

void DisplayEdgesTests::missingAndMirroredDisplays()
{
  DisplayEdges layout;
  QVERIFY(!layout.row(0));
  layout.displays = {{{0, 1}, {0, 1}}, {{0, 1}, {0, 1}}, {{4, 9}, {4, 9}}};
  QVERIFY(!layout.column(2));
  QVERIFY(!layout.row(9));
  const auto row = layout.row(0);
  QVERIFY(row);
  QCOMPARE(row->enterLow(0, 1), 0);
  QCOMPARE(row->enterHigh(4, 1), 0);
}

void DisplayEdgesTests::cornerRouting()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  Settings::setSettingsFile(dir.filePath("routes.conf"));
  for (const auto corner : {"NE", "NW", "SE", "SW"}) {
    const bool right = corner[1] == 'E';
    const bool top = corner[0] == 'N';
    const int left = right ? 0 : -900;
    const int upper = top ? 0 : -200;
    const Display main{{0, 1600}, {0, 1200}};
    const Display laptop{{right ? 1600 : -900, right ? 2500 : 0}, {top ? 600 : -200, top ? 1400 : 600}};
    DisplayEdges g{{main, laptop}};
    for (int order = 0; order < 2; ++order) {
      std::reverse(g.displays.begin(), g.displays.end());
      auto plan = g.plan(corner);
      QVERIFY(plan && plan->horizontal && plan->vertical);
      Config links(nullptr);
      QVERIFY(links.connectCorner(*plan, "Host", "Peer"));
      using enum Direction;
      const auto outX = right ? Right : Left;
      const auto outY = top ? Top : Bottom;
      const auto backX = right ? Left : Right;
      const auto backY = top ? Bottom : Top;
      // Every logical pixel, including both ends of each local seam.
      for (int y = upper; y < upper + 1400; ++y) {
        const auto next = links.getNeighbor("Host", outX, (y - upper + .5f) / 1400, nullptr);
        QCOMPARE(!next.empty(), top ? y < 600 : y >= 600);
      }
      for (int x = left; x < left + 2500; ++x) {
        const auto next = links.getNeighbor("Host", outY, (x - left + .5f) / 2500, nullptr);
        QCOMPARE(!next.empty(), right ? x >= 1600 : x < 0);
      }
      for (int size : {768, 1080, 1440, 2160, 3840}) {
        for (int i = 0; i < size; ++i) {
          const float fraction = (i + .5f) / size;
          float mapped = 0;
          QCOMPARE(links.getNeighbor("Peer", backX, fraction, &mapped), "Host");
          int y = upper + int(mapped * 1400);
          QVERIFY(main.y.contains(y));
          const auto row = g.row(y);
          QVERIFY(row);
          QCOMPARE(right ? row->enterHigh(0, 1) : row->enterLow(0, 1), right ? 1598 : 1);
          QCOMPARE(links.getNeighbor("Peer", backY, fraction, &mapped), "Host");
          int x = left + int(mapped * 2500);
          QVERIFY(laptop.x.contains(x));
          const auto column = g.column(x);
          QVERIFY(column);
          QCOMPARE(top ? column->enterLow(0, 1) : column->enterHigh(0, 1), top ? 601 : 598);
        }
      }
    }
  }
}

void DisplayEdgesTests::docking()
{
  DisplayEdges g{{{{0, 1920}, {0, 1080}}, {{1920, 3200}, {540, 1340}}}};
  QVERIFY(!g.plan("unknown"));
  auto dual = g.plan("NE");
  QVERIFY(dual && dual->horizontal && dual->vertical);
  g.displays.pop_back();
  auto desktop = g.plan("NE");
  QVERIFY(desktop && desktop->horizontal && !desktop->vertical);
  g.laptopOnly = true;
  auto laptop = g.plan("NE");
  QVERIFY(laptop && !laptop->horizontal && laptop->vertical);
  g.displays.clear();
  QVERIFY(!g.plan("NE"));
}

void DisplayEdgesTests::configuration()
{
  Arch arch;
#ifdef Q_OS_WIN
  arch.init();
#endif
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  Settings::setSettingsFile(dir.filePath("test.conf"));
  Settings::setValue("computer_1/name", "Host");
  Settings::setValue("computer_2/name", "Peer");
  Config config(nullptr);
  QVERIFY(!config.useDisplayEdges());
  std::istringstream input(
      "section: links\nHost:\nright(0,37.5) = Peer\nup(60,100) = Peer\n"
      "Peer:\nleft = Host(0,37.5)\ndown = Host(60,100)\nend\n"
      "section: options\nuseDisplayEdges = true\nend\n"
  );
  input >> config;
  QVERIFY(config.useDisplayEdges());
  float mapped = 0;
  QCOMPARE(config.getNeighbor("Host", Direction::Right, 0.1875f, &mapped), "Peer");
  QCOMPARE(mapped, 0.5f);
  QVERIFY(config.getNeighbor("Host", Direction::Right, 0.38f, nullptr).empty());
  QCOMPARE(config.getNeighbor("Peer", Direction::Bottom, 0.5f, &mapped), "Host");
  QCOMPARE(mapped, 0.8f);
  std::stringstream saved;
  saved << config;
  Config loaded(nullptr);
  saved >> loaded;
  QVERIFY(loaded.useDisplayEdges());
  QVERIFY(loaded.getNeighbor("Host", Direction::Right, 0.376f, nullptr).empty());
  std::istringstream invalid("section: options\nuseDisplayEdges = maybe\nend\n");
  QVERIFY_THROWS_EXCEPTION(ServerConfigReadException, invalid >> loaded);
  QVERIFY(loaded.useDisplayEdges());
}

QTEST_MAIN(DisplayEdgesTests)
