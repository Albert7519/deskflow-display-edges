// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
#include "common/Settings.h"
#include "gui/widgets/EdgePanel.h"
#include <QComboBox>
#include <QTemporaryDir>
#include <QTest>

class EdgePanelTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void selectAndPersist()
  {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Settings::setSettingsFile(dir.filePath("test.conf"));
    Settings::setValue(Settings::Core::ComputerName, "Mac");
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
};

QTEST_MAIN(EdgePanelTests)
#include "EdgePanelTests.moc"
