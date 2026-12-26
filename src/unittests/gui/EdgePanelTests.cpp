// Created for Deskflow Edges by Albert7519 on 2026-12-27.
// SPDX-FileCopyrightText: 2026 Albert7519
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
#include "common/Settings.h"
#include "gui/widgets/EdgePanel.h"
#include "gui/widgets/DisplayArrangement.h"
#include <QDialog>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QTimer>
#include <QComboBox>
#include <QTemporaryDir>
#include <QTest>

using namespace deskflow::server;

class EdgePanelTests : public QObject
{
  Q_OBJECT
  // Only dispatch to this widget. Never move the system cursor or post key events.
  static void mouse(QWidget *w, QEvent::Type t, QPointF pos, Qt::KeyboardModifiers keys = {})
  {
    QMouseEvent event(t, pos, pos, t == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                      t == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, keys);
    QApplication::sendEvent(w, &event);
  }

private Q_SLOTS:
  void selectAndPersist()
  {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Settings::setSettingsFile(dir.filePath("test.conf"));
    Settings::setValue(Settings::Core::ComputerName, "Mac");
    Settings::setValue(Settings::Core::Language, "zh_CN");
    Settings::setValue("computer_Mac/name", "Mac");
    int restarts = 0;
    EdgePanel panel(nullptr, [&] { ++restarts; });
    auto *menu = panel.findChild<QComboBox *>();
    QVERIFY(menu);
    QVERIFY(!menu->isEnabled());
    Settings::setValue("computer_Remote/name", "Windows");
    panel.setClients({"Windows"});
    QVERIFY(menu->isEnabled());
    menu->setCurrentIndex(menu->findData("NE"));
    menu->activated(menu->currentIndex());
    QCOMPARE(restarts, 1);
    QCOMPARE(Settings::value(Settings::Server::DisplayCorner).toString(), QString("NE"));
    EdgePanel reopened(nullptr, [] {});
    QCOMPARE(reopened.findChild<QComboBox *>()->currentData().toString(), QString("NE"));
    panel.resize(526, 285);
    const auto image = panel.grab();
    QVERIFY(!image.isNull());
    if (qEnvironmentVariableIsSet("EDGE_PANEL_SNAPSHOT"))
      QVERIFY(image.save(qEnvironmentVariable("EDGE_PANEL_SNAPSHOT")));

    // Also exercise the actual sheet on hosts with two side-by-side displays.
    auto *arrange = panel.findChild<QPushButton *>("arrangeButton");
    QVERIFY(arrange);
    if (arrange->isEnabled()) {
      bool checked = false;
      QTimer::singleShot(0, &panel, [&] {
        auto *dialog = panel.findChild<QDialog *>("arrangeDisplays");
        if (!dialog)
          return;
        const auto close = qScopeGuard([&] { dialog->reject(); });
        auto *canvas = dialog->findChild<DisplayCanvas *>("arrangementCanvas");
        QVERIFY(canvas);
        if (qEnvironmentVariableIsSet("EDGE_DIALOG_SNAPSHOT"))
          QVERIFY(dialog->grab().save(qEnvironmentVariable("EDGE_DIALOG_SNAPSHOT")));
        auto *note = dialog->findChild<QLabel *>("splitNote");
        QVERIFY(note);
        const auto initial = note->text();
        const auto start = canvas->screenRect(canvas->selected()).center();
        const QPointF end = start + QPointF(0, 36);
        mouse(canvas, QEvent::MouseButtonPress, start);
        mouse(canvas, QEvent::MouseMove, end);
        QVERIFY(note->text() != initial);
        if (qEnvironmentVariableIsSet("EDGE_DRAG_SNAPSHOT"))
          QVERIFY(dialog->grab().save(qEnvironmentVariable("EDGE_DRAG_SNAPSHOT")));
        mouse(canvas, QEvent::MouseButtonRelease, end);
        canvas->undo();
        const auto &tiles = canvas->arrangement().tiles;
        if (tiles.size() == 3 && tiles.at(2).box.bottom() + 1 == tiles.at(1).box.top()) {
          const auto remote = canvas->screenRect(2);
          const auto handle = QPointF(remote.center().x(), remote.bottom());
          const auto destination = handle + QPointF(0, canvas->screenRect(0).height() / 6);
          mouse(canvas, QEvent::MouseButtonPress, handle);
          mouse(canvas, QEvent::MouseMove, destination);
          if (qEnvironmentVariableIsSet("EDGE_SPLIT_SNAPSHOT"))
            QVERIFY(dialog->grab().save(qEnvironmentVariable("EDGE_SPLIT_SNAPSHOT")));
          mouse(canvas, QEvent::MouseButtonRelease, destination);
          canvas->undo();
        }
        canvas->lineUp(false);
        if (qEnvironmentVariableIsSet("EDGE_ROW_SNAPSHOT"))
          QVERIFY(dialog->grab().save(qEnvironmentVariable("EDGE_ROW_SNAPSHOT")));
        canvas->lineUp(true);
        if (qEnvironmentVariableIsSet("EDGE_COLUMN_SNAPSHOT"))
          QVERIFY(dialog->grab().save(qEnvironmentVariable("EDGE_COLUMN_SNAPSHOT")));
        canvas->reset();
        checked = true;
      });
      arrange->click();
      QVERIFY(checked);
      QCOMPARE(restarts, 1);
    }
    menu->activated(menu->currentIndex());
    QCOMPARE(restarts, 1);
    menu->setCurrentIndex(0);
    menu->activated(0);
    QVERIFY(Settings::value(Settings::Server::DisplayCorner).toString().isEmpty());
    QCOMPARE(restarts, 2);
    Settings::setValue("computer_Third/name", "Third");
    panel.refresh();
    QVERIFY(menu->isEnabled());
    QVERIFY(arrange->isEnabled());
  }

  void freeMove()
  {
    DisplayCanvas canvas(nullptr, true);
    canvas.resize(760, 410);
    const ScreenLayout model{{Tile{{}, {0, 0, 1600, 1000}}, Tile{{}, {1600, 500, 1200, 800}},
                              Tile{"Peer", {1600, 0, 1200, 500}}}};
    canvas.showLayout(model, {"Main", "Mac", "Peer"}, {"Peer"});
    const auto main = canvas.screenRect(0);
    const auto peer = canvas.screenRect(2);
    const qreal scale = main.width() / 1600;
    const QPointF divider(peer.center().x(), peer.bottom());
    const auto adjusted = divider + QPointF(0, 160 * scale);
    mouse(&canvas, QEvent::MouseButtonPress, divider);
    mouse(&canvas, QEvent::MouseButtonRelease, adjusted);
    QCOMPARE(canvas.arrangement().tiles[2].box.height(), 666);
    QCOMPARE(canvas.arrangement().tiles[1].box.top(), 666);
    QCOMPARE(canvas.arrangement().tiles[1].box.size(), model.tiles[1].box.size());
    QCOMPARE(canvas.arrangement().issue(), ScreenLayout::Issue::None);
    canvas.undo();
    canvas.setZoom(50);
    QCOMPARE(canvas.screenRect(0).width(), main.width() / 2);
    canvas.setZoom(100);
    const auto from = peer.center();
    const auto to = from + QPointF(-2400, -500) * scale;
    mouse(&canvas, QEvent::MouseButtonPress, from);
    mouse(&canvas, QEvent::MouseMove, to);
    QCOMPARE(canvas.arrangement().tiles[2].box, QRect(-800, -500, 1200, 500));
    QCOMPARE(canvas.arrangement().localBoxes(), model.localBoxes());
    QCOMPARE(canvas.arrangement().issue(), ScreenLayout::Issue::None);
    QKeyEvent cancel(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(&canvas, &cancel);
    QVERIFY(canvas.arrangement() == model);
    QVERIFY(!canvas.canUndo());

    mouse(&canvas, QEvent::MouseButtonPress, from);
    mouse(&canvas, QEvent::MouseButtonRelease, to + QPointF(0, 3));
    QCOMPARE(canvas.arrangement().tiles[2].box.bottom(), -1);
    canvas.undo();
    QVERIFY(canvas.arrangement() == model);
    canvas.redo();
    QCOMPARE(canvas.arrangement().tiles[2].box.bottom(), -1);
    canvas.reset();
    mouse(&canvas, QEvent::MouseButtonPress, from);
    mouse(&canvas, QEvent::MouseButtonRelease, to + QPointF(0, 3), Qt::AltModifier);
    QCOMPARE(canvas.arrangement().issue(), ScreenLayout::Issue::Overlap);
    canvas.reset();
    auto grip = canvas.screenRect(2).topRight() + QPointF(-3, 3);
    mouse(&canvas, QEvent::MouseButtonPress, grip);
    mouse(&canvas, QEvent::MouseButtonRelease, grip + QPointF(160, -220) * scale);
    QCOMPARE(canvas.arrangement().tiles[2].box, QRect(1600, -220, 1360, 720));
    QCOMPARE(canvas.arrangement().issue(), ScreenLayout::Issue::None);
    canvas.lineUp(true);
    QCOMPARE(canvas.arrangement().tiles[2].box.topLeft(), QPoint(0, 1800));
    canvas.lineUp(false);
    QCOMPARE(canvas.arrangement().tiles[2].box.topLeft(), QPoint(2800, 0));
    canvas.reset();
    QVERIFY(canvas.arrangement() == model);
    const auto other = canvas.screenRect(1).center();
    mouse(&canvas, QEvent::MouseButtonPress, other);
    mouse(&canvas, QEvent::MouseButtonRelease, other + QPointF(-1600, 500) * scale);
    QCOMPARE(canvas.arrangement().tiles[1].box.topLeft(), QPoint(0, 1000));
    QCOMPARE(canvas.arrangement().issue(), ScreenLayout::Issue::None);
    QCOMPARE(canvas.arrangement().tiles[2].box, model.tiles[2].box);
  }

  void remoteOnlySave()
  {
    QTemporaryDir dir;
    Settings::setSettingsFile(dir.filePath("test.conf"));
    Settings::setValue(Settings::Core::ComputerName, "Mac");
    Settings::setValue("computer_Mac/name", "Mac");
    Settings::setValue("computer_One/name", "One");
    Settings::setValue("computer_Two/name", "Two");
    int restarts = 0;
    EdgePanel panel(nullptr, [&] { ++restarts; });
    auto *button = panel.findChild<QPushButton *>("arrangeButton");
    QVERIFY(button);
    if (!button->isEnabled())
      QSKIP("No extended desktop available");
    bool saved = false;
    QTimer::singleShot(0, &panel, [&] {
      auto *dialog = panel.findChild<QDialog *>("arrangeDisplays");
      QVERIFY(dialog);
      auto close = qScopeGuard([&] { dialog->reject(); });
      auto *canvas = dialog->findChild<DisplayCanvas *>("arrangementCanvas");
      QVERIFY(canvas);
      auto boxes = canvas->arrangement().localBoxes();
      auto *done = dialog->findChild<QPushButton *>("applyArrangement");
      QVERIFY(done);
      auto last = canvas->screenRect(canvas->selected());
      mouse(canvas, QEvent::MouseButtonPress, last.center());
      mouse(canvas, QEvent::MouseButtonRelease, last.center() + QPointF(40, 0));
      QVERIFY(!done->isEnabled());
      canvas->undo();
      QVERIFY(done->isEnabled());
      QVERIFY(canvas->arrangement().localBoxes() == boxes);
      saved = true;
      close.dismiss();
      done->click();
    });
    button->click();
    QVERIFY(saved);
    QCOMPARE(restarts, 1);
    QCOMPARE(Settings::value(Settings::Server::DisplayCorner).toString(), QString("free"));
    const auto stored = Settings::value(Settings::Server::ScreenMap).toString();
    QVERIFY(!stored.isEmpty());
    EdgePanel reopened(nullptr, [] {});
    const auto restored = reopened.findChild<DisplayCanvas *>()->arrangement();
    QCOMPARE(restored.encode(), stored);
    QCOMPARE(restored.tiles.size(), restored.localBoxes().size() + 2);
  }

  void multipleScreens()
  {
    DisplayCanvas canvas(nullptr, true);
    canvas.resize(760, 406);
    const ScreenLayout model{{Tile{{}, {0, 0, 1920, 1080}}, Tile{{}, {-850, -300, 850, 1380}},
                              Tile{{}, {230, 1080, 1460, 920}}, Tile{"Windows", {1920, -300, 1300, 780}},
                              Tile{"Linux", {1920, 480, 1300, 950}}}};
    canvas.showLayout(model, {"Studio", "Portrait", "Mac", "Windows", "Linux"}, {"Windows", "Linux"});
    QCOMPARE(canvas.arrangement().issue(), ScreenLayout::Issue::None);
    if (qEnvironmentVariableIsSet("EDGE_MULTI_SNAPSHOT"))
      QVERIFY(canvas.grab().save(qEnvironmentVariable("EDGE_MULTI_SNAPSHOT")));
    canvas.lineUp(true);
    QCOMPARE(canvas.arrangement().issue(), ScreenLayout::Issue::None);
    canvas.undo();
    QVERIFY(canvas.arrangement() == model);
  }
};

QTEST_MAIN(EdgePanelTests)
#include "EdgePanelTests.moc"
