// Created for Deskflow Edges by Albert7519 on 2026-12-27.
// SPDX-FileCopyrightText: 2026 Albert7519
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
#include "../deskflow/MockEventQueue.h"
#include "arch/Arch.h"
#include "base/Log.h"
#include "common/Settings.h"
#include "server/PrimaryClient.h"
#include "server/Server.h"

#include <QTemporaryDir>
#include <QTest>

using namespace deskflow::server;

namespace {
// Both endpoints record protocol actions in memory. No cursor or key events
// are posted to the machine running the test.
class Endpoint : public PrimaryClient
{
public:
  Endpoint(const std::string &name, int w, int h) : PrimaryClient(name, nullptr), width(w), height(h) {}
  int width;
  int height;
  int entries = 0;
  int lastX = -1;
  int lastY = -1;
  bool locked = false;
  bool leave() override { return true; }
  void enter(int32_t x, int32_t y, uint32_t, KeyModifierMask, bool) override
  {
    ++entries;
    lastX = x;
    lastY = y;
  }
  void getShape(int32_t &x, int32_t &y, int32_t &w, int32_t &h) const override
  {
    x = y = 0;
    w = width;
    h = height;
  }
  void getCursorPos(int32_t &x, int32_t &y) const override { x = y = 100; }
  void *getEventTarget() const override { return const_cast<Endpoint *>(this); }
  void enable() override {}
  void disable() override {}
  void resetOptions() override {}
  void setOptions(const OptionsList &) override {}
  void reconfigure(uint32_t) override {}
  void mouseMove(int32_t, int32_t) override {}
  bool isLockedToComputer() const override { return locked; }
  int32_t getJumpZoneSize() const override { return 1; }
  uint32_t registerHotKey(KeyID, KeyModifierMask) override { return 1; }
  void unregisterHotKey(uint32_t) override {}
  KeyModifierMask getToggleMask() const override { return 0; }
  std::string getSecureInputApp() const override { return {}; }
};
} // namespace

class RoutingTests : public QObject
{
  Q_OBJECT
  Arch arch;
  Log log;

private Q_SLOTS:
#ifdef Q_OS_WIN
  void initTestCase() { arch.init(); }
#endif

  void geometryAndPersistence()
  {
    using enum ScreenLayout::Issue;
    ScreenLayout map{{Tile{{}, {0, 0, 2048, 1152}}, Tile{{}, {2048, 576, 1470, 956}},
                      Tile{"A", {2048, 0, 1470, 576}}, Tile{"B", {-1200, -300, 1200, 960}}}};
    QCOMPARE(map.issue(), None);
    auto saved = ScreenLayout::load(map.encode(), map.localBoxes(), {"B", "A"});
    QVERIFY(saved && *saved == map);
    QVERIFY(!ScreenLayout::load(map.encode(), map.localBoxes(), {"A", "Z"}));
    QVERIFY(!ScreenLayout::load(map.encode(), {{0,0,500,500}}, {"A", "B"}));
    QVERIFY(!ScreenLayout::load("[[]]", map.localBoxes(), {"A", "B"}));
    map.tiles[3].box.translate(1, 0);
    QCOMPARE(map.issue(), Overlap);
    map.tiles[3].box.moveTopLeft({-1200, -960});
    QCOMPARE(map.issue(), Gap);
    map.tiles[3].box.moveTopLeft({-1200, -959});
    QCOMPARE(map.issue(), None);
    map.tiles[1].box.translate(0, 700);
    QCOMPARE(map.issue(), LocalGap);
    for (auto &t : map.tiles)
      t.box.translate(100, 210);
    QCOMPARE(map.normalized().tiles[0].box.topLeft(), QPoint());
  }

  void freeEdges()
  {
    QTemporaryDir dir;
    Settings::setSettingsFile(dir.filePath("test.conf"));
    MockEventQueue events;
    Config grid(&events);
    for (auto name : {"Host", "A", "B"})
      QVERIFY(grid.addComputer(name));
    grid.addOption("", kOptionClipboardSharing, 0);
    Endpoint host("Host", 1600, 1000), a("A", 1200, 800), b("B", 1200, 1200);
    Server server(grid, &host, &events);
    auto remove = qScopeGuard([&] { server.removeClient(&a); server.removeClient(&b); });
    QVERIFY(server.addClient(&a));
    const ScreenLayout map{{Tile{{}, {0, 0, 1600, 1000}}, Tile{"A", {1600, 0, 600, 400}},
                            Tile{"B", {1600, 400, 600, 600}}}};
    server.useScreenMap(map);
    QVERIFY(!server.onMouseMovePrimary(1599, 400, 1, 0));
    QVERIFY(server.addClient(&b));
    for (int y = 0; y < 1000; ++y) {
      QVERIFY(server.onMouseMovePrimary(1599, y, 1, 0));
      QCOMPARE(server.m_active, y < 400 ? &a : &b);
      server.onMouseMoveSecondary(-1, 0);
      QCOMPARE(server.m_active, &host);
      QCOMPARE(host.lastY, y);
      QCOMPARE(host.lastX, 1598);
    }
    QVERIFY(server.onMouseMovePrimary(1599, 399, 1, 0));
    server.onMouseMoveSecondary(32, 1);
    QCOMPARE(server.m_active, &b);
    QCOMPARE(b.lastY, 0);
    server.onMouseMoveSecondary(-100, 0);
    QCOMPARE(server.m_active, &host);
    QCOMPARE(host.lastY, 400);

    // Stacked, then a chain of two clients on the opposite side.
    server.useScreenMap({{Tile{{}, {0, 0, 1600, 1000}}, Tile{"A", {300, -400, 600, 400}},
                          Tile{"B", {300, -1000, 600, 600}}}});
    QVERIFY(!server.onMouseMovePrimary(299, 0, 0, -1));
    QVERIFY(server.onMouseMovePrimary(300, 0, 0, -1));
    QCOMPARE(a.lastY, 799);
    server.onMouseMoveSecondary(0, -800);
    QCOMPARE(server.m_active, &b);
    QVERIFY(server.screenReachable(&b));
    server.onMouseMoveSecondary(0, 1);
    QCOMPARE(server.m_active, &a);
    server.onMouseMoveSecondary(0, 800);
    QCOMPARE(server.m_active, &host);
    QCOMPARE(host.lastY, 1);
    QVERIFY(server.onMouseMovePrimary(405, 0, 0, -1));
    server.onMouseMoveSecondary(0, -800);
    QCOMPARE(server.m_active, &b);
    server.removeClient(&a);
    QVERIFY(!server.screenReachable(&b));
    server.forceLeaveClient(&a);
    QCOMPARE(server.m_active, &host);
  }

  void allFourSides()
  {
    QTemporaryDir dir;
    Settings::setSettingsFile(dir.filePath("test.conf"));
    MockEventQueue events;
    Config grid(&events);
    QVERIFY(grid.addComputer("Host"));
    QVERIFY(grid.addComputer("Remote"));
    grid.addOption("", kOptionClipboardSharing, 0);
    Endpoint host("Host", 1440, 900), remote("Remote", 1920, 1080);
    Server server(grid, &host, &events);
    QVERIFY(server.addClient(&remote));
    auto remove = qScopeGuard([&] { server.removeClient(&remote); });
    for (QPoint n : {QPoint(1,0), QPoint(-1,0), QPoint(0,1), QPoint(0,-1)}) {
      QRect remoteBox(n.x() * 1440, n.y() * 900, 1440, 900);
      server.useScreenMap({{Tile{{}, {0,0,1440,900}}, Tile{"Remote", remoteBox}}});
      const QPoint start(n.x() ? (n.x() > 0 ? 1439 : 0) : 610, n.y() ? (n.y() > 0 ? 899 : 0) : 430);
      QVERIFY(server.onMouseMovePrimary(start.x(), start.y(), n.x(), n.y()));
      QCOMPARE(server.m_active, &remote);
      server.onMouseMoveSecondary(-n.x(), -n.y());
      QCOMPARE(server.m_active, &host);
      QCOMPARE(QPoint(host.lastX, host.lastY), start - n);
    }
  }

  void insideCorner()
  {
    QTemporaryDir dir;
    Settings::setSettingsFile(dir.filePath("test.conf"));
    MockEventQueue events;
    Config grid(&events);
    QVERIFY(grid.addComputer("Host"));
    QVERIFY(grid.addComputer("Remote"));
    grid.addOption("", kOptionClipboardSharing, 0);
    Endpoint host("Host", 3518, 1532), remote("Remote", 2560, 1600);
    Server server(grid, &host, &events);
    QVERIFY(server.addClient(&remote));
    auto remove = qScopeGuard([&] { server.removeClient(&remote); });
    server.useScreenMap({{Tile{{}, {0,0,2048,1152}}, Tile{{}, {2048,576,1470,956}},
                          Tile{"Remote", {2048,0,1470,576}}}});
    QVERIFY(!server.onMouseMovePrimary(2047, 576, 1, 0));
    QVERIFY(!server.onMouseMovePrimary(2048, 576, 1, 0));
    QVERIFY(!server.onMouseMovePrimary(2047, 575, 0, -1));
    QVERIFY(server.onMouseMovePrimary(2047, 575, 1, 0));
    server.onMouseMoveSecondary(-3, 0);
    QCOMPARE(host.lastX, 2045);
    QCOMPARE(host.lastY, 575);
    QVERIFY(server.onMouseMovePrimary(2765, 576, 0, -1));
    QCOMPARE(remote.lastY, 1599);
    server.onMouseMoveSecondary(0, 1);
    QCOMPARE(host.lastX, 2765);
    QCOMPARE(host.lastY, 577);
  }

  void roundTrip()
  {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Settings::setSettingsFile(dir.filePath("test.conf"));
    MockEventQueue events;
    Config grid(&events);
    QVERIFY(grid.addComputer("Host"));
    QVERIFY(grid.addComputer("Peer"));
    grid.addOption("", kOptionClipboardSharing, 0);
    Endpoint host("Host", 3518, 1532);
    Endpoint remote("Peer", 2560, 1600);
    Server server(grid, &host, &events);
    server.m_displayEdges.displays = {{{0, 2048}, {0, 1152}}, {{2048, 3518}, {576, 1532}}};
    auto plan = server.m_displayEdges.plan("NE");
    QVERIFY(plan);
    QCOMPARE(plan->sidePercent(1152), 50);
    server.m_cornerLinks = std::make_unique<Config>(&events);
    QVERIFY(server.m_cornerLinks->connectCorner(*plan, "Host", "Peer"));
    // An offline peer cannot trap the cursor.
    QVERIFY(!server.onMouseMovePrimary(2047, 288));
    QVERIFY(server.addClient(&remote));
    auto remove = qScopeGuard([&] { server.removeClient(&remote); });
    QVERIFY(!server.onMouseMovePrimary(2046, 288));
    host.locked = true;
    QVERIFY(!server.onMouseMovePrimary(2047, 288));
    host.locked = false;
    for (int y = 577; y < 1152; ++y) {
      QVERIFY(!server.onMouseMovePrimary(2047, y));
      QVERIFY(!server.onMouseMovePrimary(2048, y));
    }
    QCOMPARE(remote.entries, 0);
    for (const int y : {0, 1, 288, 574, 575}) {
      QVERIFY(server.onMouseMovePrimary(2047, y));
      QCOMPARE(server.m_active, &remote);
      QCOMPARE(remote.lastX, 0);
      QCOMPARE(remote.lastY, int((y + 0.5) * remote.height / 576));
      server.onMouseMoveSecondary(-1, 0);
      QCOMPARE(server.m_active, &host);
      QCOMPARE(host.lastX, 2046);
      QCOMPARE(host.lastY, y);
      QVERIFY(!server.onMouseMovePrimary(host.lastX, host.lastY));
    }
    for (const int x : {2048, 2049, 2783, 3516, 3517}) {
      QVERIFY(server.onMouseMovePrimary(x, 576));
      QCOMPARE(server.m_active, &remote);
      QCOMPARE(remote.lastY, remote.height - 1);
      QCOMPARE(remote.lastX, int((x - 2048 + 0.5) * remote.width / 1470));
      server.onMouseMoveSecondary(0, 1);
      QCOMPARE(server.m_active, &host);
      QCOMPARE(host.lastY, 577);
      QCOMPARE(host.lastX, x);
      QVERIFY(!server.onMouseMovePrimary(host.lastX, host.lastY));
    }
    QCOMPARE(remote.entries, 10);
    QCOMPARE(host.entries, 10);

    // A diagonal can cross two remote edges in a single input sample.
    // Both exits connect at the bottom-left corner. Follow the stronger axis.
    QVERIFY(server.onMouseMovePrimary(2047, 575));
    server.onMouseMoveSecondary(-6, 3);
    QCOMPARE(server.m_active, &host);
    QCOMPARE(host.lastX, 2042);
    QCOMPARE(host.lastY, 575);
    QVERIFY(server.onMouseMovePrimary(2048, 576));
    server.onMouseMoveSecondary(-2, 6);
    QCOMPARE(server.m_active, &host);
    QCOMPARE(host.lastX, 2048);
    QCOMPARE(host.lastY, 581);

    // A single connected side wins even when the other component is larger.
    QVERIFY(server.onMouseMovePrimary(3517, 576));
    server.onMouseMoveSecondary(5, 1);
    QCOMPARE(server.m_active, &host);
    QCOMPARE(host.lastX, 3517);
    QCOMPARE(host.lastY, 577);
    QVERIFY(server.onMouseMovePrimary(2047, 0));
    server.onMouseMoveSecondary(-1, -8);
    QCOMPARE(server.m_active, &host);
    QCOMPARE(host.lastX, 2046);
    QCOMPARE(host.lastY, 0);

    // Sliding across the first shared row or column is still a local move.
    QVERIFY(!server.onMouseMovePrimary(2047, 576));
    QVERIFY(!server.onMouseMovePrimary(2048, 576));
    QVERIFY(!server.onMouseMovePrimary(2047, 576));
    QVERIFY(!server.onMouseMovePrimary(2047, 575));
    QCOMPARE(server.m_active, &host);

    // The OS clamps the pointer. A subsequent outward push at the same
    // position must work without backing up, on both sides of the corner.
    QVERIFY(!server.onMouseMovePrimary(2047, 575, -1, 0));
    QVERIFY(server.onMouseMovePrimary(2047, 575, 1, 0));
    server.onMouseMoveSecondary(-1, 0);
    QCOMPARE(server.m_active, &host);
    QVERIFY(!server.onMouseMovePrimary(2047, 576));
    QVERIFY(!server.onMouseMovePrimary(2048, 576, 1, 0));
    QVERIFY(!server.onMouseMovePrimary(2048, 576, 0, 1));
    QVERIFY(server.onMouseMovePrimary(2048, 576, 0, -1));
    server.onMouseMoveSecondary(0, 1);
    QCOMPARE(server.m_active, &host);
    QCOMPARE(host.entries, 16);
    QCOMPARE(remote.entries, 16);
  }
};

QTEST_MAIN(RoutingTests)
#include "RoutingTests.moc"
