// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
#include "server/DisplayEdges.h"

#ifdef __APPLE__
#include <CoreGraphics/CoreGraphics.h>
#endif

namespace deskflow::server {

DisplayEdges primaryDisplayEdges()
{
  DisplayEdges result;
#ifdef __APPLE__
  uint32_t count = 0;
  if (CGGetActiveDisplayList(0, nullptr, &count) != kCGErrorSuccess || count < 2)
    return result;
  std::vector<CGDirectDisplayID> ids(count);
  if (CGGetActiveDisplayList(count, ids.data(), &count) != kCGErrorSuccess)
    return result;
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
