// Copyright (C) 2026 Rob Caelers <robc@krandor.nl>
// All rights reserved.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <http://www.gnu.org/licenses/>.
//

#ifndef WORKRAVE_TASKBAR_PLACEMENT_HH
#define WORKRAVE_TASKBAR_PLACEMENT_HH

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <vector>

#include "ui/TaskbarPosition.hh"

namespace workrave::taskbar
{
  struct Interval
  {
    int left;
    int right;
  };

  inline double offset_for_position(int left, int right, int width, int gap, int x)
  {
    const auto travel = right - left - width - 2 * gap;
    if (travel <= 0)
      {
        return 0.0;
      }
    return 100.0 * std::clamp(x - left - gap, 0, travel) / travel;
  }

  // Coordinates are physical screen pixels. Position the applet entirely
  // outside the app button group and any other occupied space.
  inline std::optional<int> find_slot(int left,
                                      int right,
                                      int width,
                                      int gap,
                                      std::vector<Interval> occupied,
                                      TaskbarPosition position = TaskbarPosition::Rightmost,
                                      double offset = 50.0,
                                      std::optional<Interval> apps = {})
  {
    if (apps)
      {
        occupied.push_back(*apps);
      }
    if (position == TaskbarPosition::BeforeApps || position == TaskbarPosition::AfterApps)
      {
        if (!apps)
          {
            return {};
          }
        if (position == TaskbarPosition::BeforeApps)
          {
            right = std::min(right, apps->left);
          }
        else
          {
            left = std::max(left, apps->right);
          }
      }
    if (width <= 0 || gap < 0 || right - left < width + (2 * gap))
      {
        return {};
      }

    const int first = left + gap;
    const int last = right - gap - width;
    int target = last;
    if (position == TaskbarPosition::Leftmost || position == TaskbarPosition::AfterApps)
      {
        target = first;
      }
    else if (position == TaskbarPosition::Manual)
      {
        const auto percent = std::isfinite(offset) ? std::clamp(offset, 0.0, 100.0) : 50.0;
        target = first + static_cast<int>(std::lround((last - first) * percent / 100.0));
      }

    std::ranges::sort(occupied, [](auto a, auto b) { return a.left < b.left; });
    int cursor = first;
    std::optional<int> result;
    const auto consider = [&](int end) {
      if (end - cursor >= width)
        {
          const int candidate = std::clamp(target, cursor, end - width);
          if (!result || std::abs(target - candidate) < std::abs(target - *result))
            {
              result = candidate;
            }
        }
    };
    for (auto block: occupied)
      {
        if (block.right <= left || block.left >= right || block.left >= block.right)
          {
            continue;
          }
        consider(std::min(right - gap, block.left - gap));
        cursor = std::max(cursor, block.right + gap);
      }
    consider(right - gap);
    return result;
  }
} // namespace workrave::taskbar

#endif
