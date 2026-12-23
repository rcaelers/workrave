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

#include "TaskbarLayout.hh"
#include "WindowsAutomation.hh"

#include <algorithm>
#include <array>
#include <spdlog/spdlog.h>
#include <utility>

using namespace workrave::windows;
using workrave::taskbar::Interval;

namespace
{
  bool is_taskbar_control(CONTROLTYPEID type)
  {
    return type == UIA_ButtonControlTypeId || type == UIA_ListItemControlTypeId || type == UIA_MenuItemControlTypeId
           || type == UIA_EditControlTypeId || type == UIA_CheckBoxControlTypeId || type == UIA_RadioButtonControlTypeId
           || type == UIA_SplitButtonControlTypeId || type == UIA_DataItemControlTypeId || type == UIA_HyperlinkControlTypeId;
  }

  std::optional<Interval> visible_span(const RECT &rect, const RECT &bounds)
  {
    RECT visible{};
    if (IntersectRect(&visible, &rect, &bounds) == FALSE)
      {
        return {};
      }
    return Interval{.left = visible.left, .right = visible.right};
  }

  bool measure_controls(const UiAutomation &automation,
                        HWND window,
                        TaskbarLayout::Snapshot &result,
                        bool in_classic_task_list = false)
  {
    constexpr std::array<PROPERTYID, 4> cached_properties{
      UIA_AutomationIdPropertyId,
      UIA_IsOffscreenPropertyId,
      UIA_ControlTypePropertyId,
      UIA_BoundingRectanglePropertyId,
    };
    const auto elements = automation.cached_descendants(window, cached_properties);
    const auto length = elements.size();
    if (length < 0 || length > 2048)
      {
        return false;
      }
    for (int i = 0; i < length; ++i)
      {
        const auto element = elements.at(i);
        if (element.is_offscreen())
          {
            continue;
          }
        const bool app_button = element.is_application_button();
        if (!app_button && !is_taskbar_control(element.control_type()))
          {
            continue;
          }
        // Explorer can expose a button or notification belonging to Workrave.
        // The applet surface and its tooltip have neither a button role nor an Appid.
        const auto span = visible_span(element.bounds(), result.bounds);
        if (!span)
          {
            continue;
          }
        result.occupied.push_back(*span);
        if (in_classic_task_list || app_button)
          {
            const auto group = result.apps.value_or(*span);
            result.apps = Interval{.left = std::min(group.left, span->left), .right = std::max(group.right, span->right)};
          }
      }
    return true;
  }

  TaskbarLayout::Snapshot measure(const UiAutomation &automation)
  {
    TaskbarLayout::Snapshot result;
    HWND taskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (taskbar == nullptr || IsWindowVisible(taskbar) == FALSE)
      {
        return {};
      }
    result.bounds = get_window_rect(taskbar);
    if (result.bounds.right - result.bounds.left <= result.bounds.bottom - result.bounds.top)
      {
        return {};
      }

    if (!measure_controls(automation, taskbar, result) || result.occupied.empty())
      {
        return {};
      }
    // The Windows 10 task list can claim the remainder of the bar as its
    // bounds. Measure its individual buttons and reserve other visible bands
    // by their window bounds, including controls without UI Automation peers.
    if (const auto rebar = FindWindowExW(taskbar, nullptr, L"ReBarWindow32", nullptr))
      {
        const auto task_switcher = FindWindowExW(rebar, nullptr, L"MSTaskSwWClass", nullptr);
        for (auto band = FindWindowExW(rebar, nullptr, nullptr, nullptr); band != nullptr;
             band = FindWindowExW(rebar, band, nullptr, nullptr))
          {
            if (band != task_switcher && IsWindowVisible(band) != FALSE)
              {
                if (const auto span = visible_span(get_window_rect(band), result.bounds))
                  {
                    result.occupied.push_back(*span);
                  }
              }
          }
        if (task_switcher != nullptr)
          {
            const auto task_list = FindWindowExW(task_switcher, nullptr, L"MSTaskListWClass", nullptr);
            if (task_list != nullptr && IsWindowVisible(task_list) != FALSE
                && !measure_controls(automation, task_list, result, true))
              {
                return {};
              }
          }
      }
    // Also protect the entire notification area (clock, overflow, system icons).
    HWND notify = FindWindowExW(taskbar, nullptr, L"TrayNotifyWnd", nullptr);
    if (notify == nullptr)
      {
        return {};
      }
    const auto tray = get_window_rect(notify);
    if (tray.right <= tray.left)
      {
        return {};
      }
    result.occupied.push_back({.left = tray.left, .right = result.bounds.right});
    result.taskbar = taskbar;
    result.measured = std::chrono::steady_clock::now();
    return result;
  }
} // namespace

TaskbarLayout::TaskbarLayout()
  : worker([this] { run(); })
{
}

TaskbarLayout::~TaskbarLayout()
{
  {
    std::scoped_lock lock(mutex);
    stopping = true;
  }
  wake.notify_one();
  worker.join();
}

TaskbarLayout::Snapshot
TaskbarLayout::snapshot()
{
  std::scoped_lock lock(mutex);
  return latest;
}

void
TaskbarLayout::run()
{
  // UI Automation always reports physical coordinates.
  SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  try
    {
      ComApartment apartment(COINIT_MULTITHREADED);
      UiAutomation automation;
      // Bound slow/unresponsive provider calls where the OS supports it.
      automation.set_timeouts(std::chrono::seconds(1));
      while (true)
        {
          Snapshot next;
          try
            {
              next = measure(automation);
            }
          catch (const std::exception &error)
            {
              // Keep the main UI alive and publish an unavailable snapshot.
              spdlog::warn("Cannot measure taskbar layout: {}", error.what());
            }
          catch (...)
            {
              spdlog::warn("Cannot measure taskbar layout: unknown error");
            }
          std::unique_lock lock(mutex);
          latest = std::move(next);
          if (wake.wait_for(lock, std::chrono::seconds(1), [this] { return stopping; }))
            {
              break;
            }
        }
    }
  catch (const std::exception &error)
    {
      spdlog::warn("Taskbar layout worker failed: {}", error.what());
    }
  catch (...)
    {
      spdlog::warn("Taskbar layout worker failed: unknown error");
    }
}
