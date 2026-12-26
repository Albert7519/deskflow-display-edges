// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
#include "DisplayEdgesTests.h"

#include "arch/Arch.h"
#include "common/Settings.h"
#include "server/Config.h"
#include "server/DisplayEdges.h"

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
