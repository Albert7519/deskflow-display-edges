// SPDX-FileCopyrightText: 2026 Albert7519
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
#include "ScreenLayout.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <algorithm>
#include <cstdlib>

namespace deskflow::server {

QList<Contact> ScreenLayout::contacts() const
{
  QList<Contact> result;
  for (int i = 0; i < tiles.size(); ++i) {
    const auto a = tiles[i].box;
    for (int j = i + 1; j < tiles.size(); ++j) {
      const auto b = tiles[j].box;
      auto add = [&](QPoint dir, int lo, int hi) {
        if (lo >= hi)
          return;
        result.append(Contact{i, j, dir, lo, hi});
        result.append(Contact{j, i, -dir, lo, hi});
      };
      // QRect::right() and bottom() are inclusive. A shared corner has zero length.
      if (a.right() + 1 == b.left() || b.right() + 1 == a.left())
        add({a.left() < b.left() ? 1 : -1, 0}, std::max(a.top(), b.top()), std::min(a.bottom(), b.bottom()) + 1);
      if (a.bottom() + 1 == b.top() || b.bottom() + 1 == a.top())
        add({0, a.top() < b.top() ? 1 : -1}, std::max(a.left(), b.left()), std::min(a.right(), b.right()) + 1);
    }
  }
  return result;
}

QRect ScreenLayout::bounds() const
{
  QRect box;
  for (const auto &t : tiles)
    box |= t.box;
  return box;
}

QList<QRect> ScreenLayout::localBoxes() const
{
  QList<QRect> result;
  for (const auto &t : tiles)
    if (t.local())
      result.append(t.box);
  return result;
}

ScreenLayout ScreenLayout::normalized() const
{
  ScreenLayout copy = *this;
  if (!tiles.isEmpty()) {
    const auto origin = tiles.front().box.topLeft();
    for (auto &t : copy.tiles)
      t.box.translate(-origin);
  }
  return copy;
}

bool ScreenLayout::connected(const QString &target, const QStringList &offline, bool localOnly) const
{
  if (tiles.isEmpty())
    return false;
  const auto edges = contacts();
  QSet<int> seen{0};
  QList<int> queue{0};
  while (!queue.empty()) {
    const int index = queue.takeFirst();
    for (const auto &edge : edges) {
      if (edge.from != index || seen.contains(edge.to))
        continue;
      const auto &next = tiles[edge.to];
      if (!next.local() && (localOnly || offline.contains(next.peer)))
        continue;
      seen.insert(edge.to);
      queue.append(edge.to);
    }
  }
  for (int i = 0; i < tiles.size(); ++i) {
    const auto &t = tiles[i];
    if ((!localOnly || t.local()) && (target.isEmpty() || target == t.peer) && !seen.contains(i))
      return false;
  }
  return target.isEmpty() || std::any_of(tiles.begin(), tiles.end(), [&](const Tile &t) { return t.peer == target; });
}

ScreenLayout::Issue ScreenLayout::issue() const
{
  if (tiles.isEmpty() || !tiles.front().local() || tiles.size() > 128)
    return Issue::Invalid;
  QSet<QString> peers;
  for (int i = 0; i < tiles.size(); ++i) {
    const auto &t = tiles[i];
    if (!t.box.isValid() || t.box.width() > 65536 || t.box.height() > 65536 ||
        std::abs(qint64(t.box.x())) > 1000000 || std::abs(qint64(t.box.y())) > 1000000)
      return Issue::Invalid;
    if (!t.local()) {
      if (peers.contains(t.peer))
        return Issue::Invalid;
      peers.insert(t.peer);
    }
    for (int j = 0; j < i; ++j)
      if (t.box.intersects(tiles[j].box))
        return Issue::Overlap;
  }
  if (!connected({}, {}, true))
    return Issue::LocalGap;
  return connected({}) ? Issue::None : Issue::Gap;
}

QString ScreenLayout::encode() const
{
  QJsonArray a;
  for (const auto &t : tiles)
    a.append(QJsonArray{t.peer, t.box.x(), t.box.y(), t.box.width(), t.box.height()});
  return QString::fromUtf8(QJsonDocument(a).toJson(QJsonDocument::Compact));
}

std::optional<ScreenLayout> ScreenLayout::load(const QString &value, QList<QRect> local, QStringList peers)
{
  if (value.size() > 131072 || peers.isEmpty())
    return {};
  const auto items = QJsonDocument::fromJson(value.toUtf8()).array();
  if (items.size() != local.size() + peers.size() || items.size() > 128)
    return {};
  ScreenLayout out;
  for (const auto &item : items) {
    const auto a = item.toArray();
    if (a.size() != 5 || !a[0].isString())
      return {};
    for (int i = 1; i <= 4; ++i)
      if (std::abs(qint64(a[i].toInt(2000000))) > 1000000)
        return {};
    const Tile t{a[0].toString(), {a[1].toInt(), a[2].toInt(), a[3].toInt(), a[4].toInt()}};
    if (t.local() ? !local.removeOne(t.box) : !peers.removeOne(t.peer))
      return {};
    out.tiles.append(t);
  }
  if (!local.empty() || !peers.empty() || out.issue() != Issue::None || out.tiles.front().box.topLeft() != QPoint())
    return {};
  return out;
}

static int project(int point, int start, int length, int dest, int span)
{
  const qint64 pixel = std::clamp(point - start, 0, length - 1);
  return dest + int((2 * pixel + 1) * span / (2LL * length));
}

int ScreenLayout::coordinate(const Tile &source, QRect physical, QPoint normal, QPoint cursor)
{
  const auto b = source.box;
  if (normal.x())
    return source.local() ? cursor.y() : project(cursor.y(), physical.y(), physical.height(), b.y(), b.height());
  return source.local() ? cursor.x() : project(cursor.x(), physical.x(), physical.width(), b.x(), b.width());
}

QPoint ScreenLayout::enter(const Tile &target, QRect physical, QPoint n, int tangent, int depth)
{
  const auto b = target.box;
  const QRect dst = target.local() ? b : physical;
  const int d = std::clamp(depth, 0, (n.x() ? dst.width() : dst.height()) - 1);
  if (n.x())
    return {n.x() > 0 ? dst.left() + d : dst.right() - d, project(tangent, b.y(), b.height(), dst.y(), dst.height())};
  return {project(tangent, b.x(), b.width(), dst.x(), dst.width()), n.y() > 0 ? dst.top() + d : dst.bottom() - d};
}
} // namespace deskflow::server
