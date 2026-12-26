// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
#include <QTest>

class DisplayEdgesTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void concaveDesktop();
  void negativeOrigins();
  void missingAndMirroredDisplays();
  void cornerRouting();
  void docking();
  void configuration();
};
