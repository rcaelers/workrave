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

#include "TaskbarPlacement.hh"

#include <cstdlib>
#include <iostream>
#include <cstdio>
#include <exception>
#include <random>

using workrave::taskbar::find_slot;
using workrave::taskbar::Interval;
using workrave::taskbar::offset_for_position;

namespace
{
  void require(bool value)
  {
    if (!value)
      {
        std::cerr << "Taskbar placement regression\n";
        std::exit(EXIT_FAILURE);
      }
  }

  // Independent pixel-by-pixel oracle: no sorting or interval merging.
  std::optional<int> brute_force(int left, int right, int width, int gap, const std::vector<Interval> &occupied, int offset)
  {
    if (width <= 0 || gap < 0)
      {
        return {};
      }
    const int target = left + gap + ((right - left - 2 * gap - width) * offset + 50) / 100;
    std::optional<int> best;
    for (int x = left + gap; x <= right - gap - width; ++x)
      {
        bool fits = true;
        for (auto block: occupied)
          {
            if (block.left < block.right && block.right > left && block.left < right && x < block.right + gap
                && x + width > block.left - gap)
              {
                fits = false;
              }
          }
        if (fits && (!best || std::abs(x - target) < std::abs(*best - target)))
          {
            best = x;
          }
      }
    return best;
  }
} // namespace

int
main()
try
  {
    require(find_slot(0, 1920, 100, 6, {{.left = 0, .right = 600}, {.left = 1700, .right = 1920}}) == 1594);
    require(!find_slot(0, 1920, 100, 6, {{.left = 0, .right = 1700}, {.left = 1700, .right = 1920}}));
    require(find_slot(-1920, 0, 200, 12, {{.left = -300, .right = 0}, {.left = -1800, .right = -1200}}) == -512);
    require(find_slot(
              0,
              1000,
              100,
              6,
              {{.left = 900, .right = 1000}, {.left = 0, .right = 200}, {.left = 100, .right = 500}, {.left = 200, .right = 300}})
            == 794);
    require(!find_slot(0, 100, 100, 6, {}));
    require(!find_slot(0, 1000, 0, 6, {}));
    require(find_slot(0, 112, 100, 6, {}) == 6);

    // A centered app group leaves room on both sides. A notification
    // or toolbar button near the tray must stay visible.
    const Interval apps{.left = 400, .right = 680};
    const std::vector<Interval> controls{{.left = 765, .right = 790}, {.left = 940, .right = 1000}};
    require(find_slot(0, 1000, 90, 6, controls, TaskbarPosition::Leftmost, 50, apps) == 6);
    require(find_slot(0, 1000, 90, 6, controls, TaskbarPosition::BeforeApps, 50, apps) == 304);
    require(find_slot(0, 1000, 90, 6, controls, TaskbarPosition::AfterApps, 50, apps) == 796);
    require(find_slot(0, 1000, 90, 6, controls, TaskbarPosition::Rightmost, 50, apps) == 844);
    require(find_slot(0, 1000, 90, 6, {{900, 925}, {940, 1000}}, TaskbarPosition::Rightmost, 50, apps) == 804);
    require(find_slot(0, 1000, 90, 6, controls, TaskbarPosition::Manual, 50, apps) == 304);
    require(find_slot(0, 1000, 90, 6, controls, TaskbarPosition::Manual, 25, apps) == 231);
    require(!find_slot(0, 1000, 90, 6, controls, TaskbarPosition::BeforeApps, 50, Interval{80, 680}));
    require(!find_slot(0, 1000, 90, 6, controls, TaskbarPosition::AfterApps, 50, Interval{400, 900}));
    require(!find_slot(0, 1000, 90, 6, controls, TaskbarPosition::AfterApps));
    require(find_slot(-1000, 0, 90, 6, {}, TaskbarPosition::Manual, -1) == -994);
    require(find_slot(-1000, 0, 90, 6, {}, TaskbarPosition::Manual, 101) == -96);
    require(find_slot(0, 210, 10, 0, {{100, 110}}, TaskbarPosition::Manual) == 90);
    require(taskbar_position_from_setting(-1) == TaskbarPosition::Rightmost);
    require(taskbar_position_from_setting(5) == TaskbarPosition::Rightmost);

    // A move preserves the selected pixel on a wide bar, including on a
    // monitor with negative coordinates. Positions under controls still snap.
    for (int x = -3834; x <= -96; ++x)
      {
        const auto offset = offset_for_position(-3840, 0, 90, 6, x);
        require(find_slot(-3840, 0, 90, 6, {}, TaskbarPosition::Manual, offset) == x);
      }
    require(offset_for_position(0, 1000, 90, 6, -45) == 0.0);
    require(offset_for_position(0, 1000, 90, 6, 955) == 100.0);
    require(offset_for_position(0, 102, 90, 6, 6) == 0.0);
    const auto pointer_offset = offset_for_position(0, 1000, 90, 6, 400);
    const auto snapped = find_slot(0, 1000, 90, 6, controls, TaskbarPosition::Manual, pointer_offset, apps);
    require(snapped == 304);
    const auto saved_offset = offset_for_position(0, 1000, 90, 6, *snapped);
    require(find_slot(0, 1000, 90, 6, {}, TaskbarPosition::Manual, saved_offset) == snapped);

    // NOLINTNEXTLINE(bugprone-random-generator-seed) -- Reproducible regression layouts.
    std::mt19937 random(0xdecbaad);
    for (int trial = 0; trial < 20000; ++trial)
      {
        int left = static_cast<int>(random() % 400) - 200;
        int right = left + static_cast<int>(random() % 600);
        int width = static_cast<int>(random() % 160);
        int gap = static_cast<int>(random() % 20);
        std::vector<Interval> occupied;
        int count = static_cast<int>(random() % 20);
        for (int i = 0; i < count; ++i)
          {
            int x = left - 100 + static_cast<int>(random() % 800);
            occupied.push_back({.left = x, .right = x + static_cast<int>(random() % 240) - 20});
          }
        const int offset = static_cast<int>(random() % 101);
        require(find_slot(left, right, width, gap, occupied) == brute_force(left, right, width, gap, occupied, 100));
        require(find_slot(left, right, width, gap, occupied, TaskbarPosition::Leftmost)
                == brute_force(left, right, width, gap, occupied, 0));
        require(find_slot(left, right, width, gap, occupied, TaskbarPosition::Manual, offset)
                == brute_force(left, right, width, gap, occupied, offset));
      }
    std::cout << "Taskbar placement: fixtures and 20000 randomized layouts passed\n";
  }
catch (const std::exception &error)
  {
    std::fputs("Regression test failed: ", stderr);
    std::fputs(error.what(), stderr);
    std::fputs("\n", stderr);
    return 1;
  }
