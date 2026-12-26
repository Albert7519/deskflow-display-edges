// Created for Deskflow Edges by Albert7519 on 2026-12-27.
// SPDX-FileCopyrightText: 2026 Albert7519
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
