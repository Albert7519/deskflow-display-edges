// SPDX-FileCopyrightText: 2026 Albert7519
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
#pragma once
#include <QList>
#include <QRect>
#include <QStringList>
#include <optional>

namespace deskflow::server {

// Canvas coordinates are logical points. A local tile is one physical screen,
// a remote tile represents the desktop reported by one Deskflow client.
struct Tile
{
  QString peer;
  QRect box;
  bool local() const { return peer.isEmpty(); }
  bool operator==(const Tile &) const = default;
};

struct Contact
{
  int from, to;
  QPoint normal;
  int low, high; // half-open range along the shared edge
  bool vertical() const { return normal.x() != 0; }
};

class ScreenLayout
{
public:
  enum class Issue { None, Invalid, Overlap, LocalGap, Gap };
  QList<Tile> tiles;
  bool operator==(const ScreenLayout &) const = default;
  QList<Contact> contacts() const;
  QRect bounds() const;
  QList<QRect> localBoxes() const;
  ScreenLayout normalized() const;
  Issue issue() const;
  bool connected(const QString &target, const QStringList &offline = {}, bool localOnly = false) const;
  QString encode() const;
  static std::optional<ScreenLayout> load(const QString &value, QList<QRect> local, QStringList peers);
  static QPoint enter(const Tile &target, QRect physical, QPoint normal, int tangent, int depth);
  static int coordinate(const Tile &source, QRect physical, QPoint normal, QPoint cursor);
};
} // namespace deskflow::server
