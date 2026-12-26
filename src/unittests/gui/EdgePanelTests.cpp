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
        const auto start = canvas->screenRect(DisplayCanvas::Other).center();
        const QPointF end = start + QPointF(0, canvas->arrangement().share() > 50 ? -26 : 26);
        mouse(canvas, QEvent::MouseButtonPress, start);
        mouse(canvas, QEvent::MouseMove, end);
        QVERIFY(note->text() != initial);
        if (qEnvironmentVariableIsSet("EDGE_DRAG_SNAPSHOT"))
          QVERIFY(dialog->grab().save(qEnvironmentVariable("EDGE_DRAG_SNAPSHOT")));
        mouse(canvas, QEvent::MouseButtonRelease, end);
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
    QVERIFY(!menu->isEnabled());
  }

  void dragAndSnap()
  {
    DisplayCanvas canvas(nullptr, true);
    canvas.resize(630, 320);
    for (const auto &corner : {"NE", "NW", "SE", "SW"}) {
      DisplayArrangement model{{2048, 1152}, {1470, 956}, corner, 700};
      canvas.showArrangement(model, "Main", "Mac", "Remote", true);
      const auto main = canvas.screenRect(DisplayCanvas::Main);
      const auto other = canvas.screenRect(DisplayCanvas::Other);
      const auto peer = canvas.screenRect(DisplayCanvas::Peer);
      QCOMPARE(other.left(), peer.left());
      QCOMPARE(model.top() ? peer.bottom() : peer.top(), model.top() ? other.top() : other.bottom());
      const qreal scale = main.height() / model.main.height();
      const auto from = peer.center();
      const auto to = from + QPointF(0, -120 * scale);
      mouse(&canvas, QEvent::MouseButtonPress, from);
      mouse(&canvas, QEvent::MouseMove, to);
      QCOMPARE(canvas.arrangement().cut, 576);
      mouse(&canvas, QEvent::MouseButtonRelease, to, Qt::AltModifier);
      QCOMPARE(canvas.arrangement().cut, 580);
      QCOMPARE(canvas.arrangement().corner, QString(corner));
      canvas.centerSplit();
      QCOMPARE(canvas.arrangement().share(), 50);
      const auto p = canvas.screenRect(DisplayCanvas::Other).center();
      mouse(&canvas, QEvent::MouseButtonPress, p);
      mouse(&canvas, QEvent::MouseMove, {canvas.width() - p.x(), p.y()});
      QCOMPARE(canvas.arrangement().right(), !model.right());
      QKeyEvent cancel(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
      QApplication::sendEvent(&canvas, &cancel);
      QCOMPARE(canvas.arrangement().corner, QString(corner));
      const auto q = canvas.screenRect(DisplayCanvas::Main).center();
      mouse(&canvas, QEvent::MouseButtonPress, q);
      mouse(&canvas, QEvent::MouseButtonRelease, q + QPointF(0, 20));
      QVERIFY(canvas.arrangement().cut < 576);
      const auto old = canvas.arrangement().cut;
      QKeyEvent up(QEvent::KeyPress, Qt::Key_Up, Qt::NoModifier);
      QApplication::sendEvent(&canvas, &up);
      QCOMPARE(canvas.arrangement().cut, old + 1);
      canvas.centerSplit();
      const auto user = canvas.screenRect(DisplayCanvas::Peer).center();
      mouse(&canvas, QEvent::MouseButtonPress, user);
      mouse(&canvas, QEvent::MouseButtonRelease, user + QPointF(0, model.top() ? 165 : -165));
      QCOMPARE(canvas.arrangement().top(), !model.top());
      QCOMPARE(canvas.arrangement().share(), 50);
      QCOMPARE(model.boundedCut(-9999, 2), 115);
      QCOMPARE(model.boundedCut(9999, 2), 1037);
    }
  }
};

QTEST_MAIN(EdgePanelTests)
#include "EdgePanelTests.moc"
