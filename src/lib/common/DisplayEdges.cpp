// Created for Deskflow Edges by Albert7519 on 2026-12-27.
// SPDX-FileCopyrightText: 2026 Albert7519
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
#include "common/DisplayEdges.h"

#ifdef __APPLE__
#include <CoreGraphics/CoreGraphics.h>
#endif

namespace deskflow::server {

std::optional<CornerPlan> DisplayEdges::plan(std::string_view corner) const
{
  if (displays.empty() || (corner != "NE" && corner != "NW" && corner != "SE" && corner != "SW"))
    return std::nullopt;
  const bool right = corner[1] == 'E';
  const bool top = corner[0] == 'N';
  auto box = displays.front();
  for (const auto &d : displays) {
    if (d.x.end <= d.x.begin || d.y.end <= d.y.begin)
      return std::nullopt;
    box.x.begin = std::min(box.x.begin, d.x.begin);
    box.x.end = std::max(box.x.end, d.x.end);
    box.y.begin = std::min(box.y.begin, d.y.begin);
    box.y.end = std::max(box.y.end, d.y.end);
  }

  // Intersect rays from the selected outer corner with the desktop.
  const auto rowEdge = row(top ? box.y.begin : box.y.end - 1);
  const auto colEdge = column(right ? box.x.end - 1 : box.x.begin);
  if (!rowEdge || !colEdge)
    return std::nullopt;
  const Span x = right ? Span{rowEdge->high.end, box.x.end} : Span{box.x.begin, rowEdge->low.begin};
  const Span y = top ? Span{box.y.begin, colEdge->low.begin} : Span{colEdge->high.end, box.y.end};
  if (x.end > x.begin && y.end > y.begin) {
    bool side = false;
    bool cap = false;
    for (const auto &d : displays) {
      if (d.x.begin < x.end && x.begin < d.x.end && d.y.begin < y.end && y.begin < d.y.end)
        return std::nullopt;
      if ((right ? d.x.end == x.begin : d.x.begin == x.end) && d.y.begin <= y.begin && d.y.end >= y.end)
        side = true;
      if ((top ? d.y.begin == y.end : d.y.end == y.begin) && d.x.begin <= x.begin && d.x.end >= x.end)
        cap = true;
    }
    if (side && cap)
      return CornerPlan{box, {x, y}, right, top, true, true};
  }

  // No cutout. Prefer the laptop's vertical edge or a desktop's side.
  // Keep the return interval on one real display even on staggered desktops.
  Display peer = box;
  if (laptopOnly) {
    const int height = std::max(1, (box.y.end - box.y.begin) / 2);
    peer.y = top ? Span{box.y.begin - height, box.y.begin} : Span{box.y.end, box.y.end + height};
  } else {
    const auto &side = right ? colEdge->low : colEdge->high;
    peer.y = side;
    const int width = std::max(1, (side.end - side.begin) * 4 / 3);
    peer.x = right ? Span{box.x.end, box.x.end + width} : Span{box.x.begin - width, box.x.begin};
  }
  return CornerPlan{box, peer, right, top, !laptopOnly, laptopOnly};
}

DisplayEdges primaryDisplayEdges()
{
  DisplayEdges result;
#ifdef __APPLE__
  uint32_t count = 0;
  if (CGGetActiveDisplayList(0, nullptr, &count) != kCGErrorSuccess || count == 0)
    return result;
  std::vector<CGDirectDisplayID> ids(count);
  if (CGGetActiveDisplayList(count, ids.data(), &count) != kCGErrorSuccess)
    return result;
  result.laptopOnly = count == 1 && CGDisplayIsBuiltin(ids.front());
  for (uint32_t i = 0; i < count; ++i) {
    const auto bounds = CGDisplayBounds(ids[i]);
    if (CGRectIsEmpty(bounds))
      continue;
    result.displays.push_back({
        {static_cast<int32_t>(CGRectGetMinX(bounds)), static_cast<int32_t>(CGRectGetMaxX(bounds))},
        {static_cast<int32_t>(CGRectGetMinY(bounds)), static_cast<int32_t>(CGRectGetMaxY(bounds))}
    });
  }
#endif
  return result;
}

} // namespace deskflow::server
