// Created for Deskflow Edges by Albert7519 on 2026-12-27.
// SPDX-FileCopyrightText: 2026 Albert7519
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace deskflow::server {

// Half-open intervals in the same logical coordinates as the primary cursor.
struct Span
{
  int32_t begin;
  int32_t end;

  bool contains(int32_t p) const { return begin <= p && p < end; }
};

struct Display
{
  Span x;
  Span y;
};

// The two extreme displays intersected by a horizontal or vertical scanline.
// Keeping both intervals also lets us clamp large return deltas to a real display.
struct Edges
{
  Span low;
  Span high;

  // Translate only pixels inside an exposed jump zone to the outer box.
  int32_t project(int32_t p, Span box, int32_t zone) const
  {
    if (p < low.begin + zone)
      return box.begin + (p - low.begin);
    if (p >= high.end - zone)
      return box.end + (p - high.end);
    return p;
  }

  int32_t enterLow(int32_t offset, int32_t inset) const
  {
    return low.begin + std::clamp(offset, std::min(inset, low.end - low.begin - 1), low.end - low.begin - 1);
  }

  int32_t enterHigh(int32_t offset, int32_t inset) const
  {
    return high.end - 1 - std::clamp(offset, std::min(inset, high.end - high.begin - 1), high.end - high.begin - 1);
  }
};

struct CornerPlan
{
  Display desktop;
  Display peer;
  bool right;
  bool top;
  bool horizontal;
  bool vertical;
  // The UI reports a physical side's coverage, not its fraction of the
  // server bounding box. A laptop can extend far past the main display.
  int sidePercent(int height) const
  {
    return height > 0 ? ((peer.y.end - peer.y.begin) * 100 + height / 2) / height : 0;
  }
};

class DisplayEdges
{
public:
  std::vector<Display> displays;
  bool laptopOnly = false;

  // Return the vacant corner bounded by two adjacent screens. A single
  // reachable side is retained when the laptop is docked or disconnected.
  std::optional<CornerPlan> plan(std::string_view corner) const;

  std::optional<Edges> row(int32_t y) const { return scan(y, &Display::y, &Display::x); }
  std::optional<Edges> column(int32_t x) const { return scan(x, &Display::x, &Display::y); }

private:
  std::optional<Edges> scan(int32_t p, Span Display::*cross, Span Display::*along) const
  {
    std::optional<Edges> result;
    for (const auto &display : displays) {
      const auto span = display.*along;
      if (!(display.*cross).contains(p) || span.begin >= span.end)
        continue;
      if (!result) {
        result = Edges{span, span};
        continue;
      }
      if (span.begin < result->low.begin)
        result->low = span;
      if (span.end > result->high.end)
        result->high = span;
    }
    return result;
  }
};

DisplayEdges primaryDisplayEdges();

} // namespace deskflow::server
