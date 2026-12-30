// Copyright (C) 2004, 2007, 2012, 2013 Rob Caelers & Raymond Penners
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

#ifdef HAVE_CONFIG_H
#  include "config.h"
#endif

#include "ui/windows/DesktopWindow.hh"
#include "ui/windows/WindowsCompat.hh"
#include "debug.hh"

#include <spdlog/spdlog.h>

const char *const DesktopWindow::WINDOW_CLASS = "WorkraveDesktopWindow";

bool DesktopWindow::initialized = false;

DesktopWindow::DesktopWindow(int x, int y, int width, int height)
{
  TRACE_ENTRY();
  init();
  auto *hinstance = (HINSTANCE)GetModuleHandle(nullptr);

  POINT pt = {x, y};
  HMONITOR monitor = MonitorFromPoint(pt, MONITOR_DEFAULTTONULL);
  MONITORINFO info{};
  info.cbSize = sizeof(info);
  if (monitor != nullptr && GetMonitorInfo(monitor, &info))
    {
      target = info.rcMonitor;
    }
  else
    {
      target = {x, y, x + width, y + height};
      spdlog::debug("No Windows monitor bounds for ({}, {}), using toolkit geometry", x, y);
    }
  spdlog::debug("Windows screen blocker requested=({}, {}) {}x{} target=({}, {}) {}x{}",
                x,
                y,
                width,
                height,
                target.left,
                target.top,
                target.right - target.left,
                target.bottom - target.top);

  hwnd = CreateWindowExA(WS_EX_TOOLWINDOW,
                         WINDOW_CLASS,
                         WINDOW_CLASS,
                         WS_POPUP,
                         target.left,
                         target.top,
                         target.right - target.left,
                         target.bottom - target.top,
                         (HWND) nullptr,
                         (HMENU) nullptr,
                         hinstance,
                         (LPSTR) nullptr);
  if (hwnd == nullptr)
    {
      spdlog::warn("Cannot create Windows screen blocker at ({}, {}): {}", target.left, target.top, GetLastError());
      return;
    }
  SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
}

DesktopWindow::~DesktopWindow()
{
  if (hwnd != nullptr)
    {
      DestroyWindow(hwnd);
    }
}

LRESULT CALLBACK
DesktopWindow::window_proc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
  auto *self = (DesktopWindow *)GetWindowLongPtr(hwnd, GWLP_USERDATA);
  switch (uMsg)
    {
    case WM_WINDOWPOSCHANGED:
      InvalidateRect(hwnd, nullptr, TRUE);
      return 0;

    case WM_ERASEBKGND:
      if (!PaintDesktop((HDC)wParam) && self != nullptr && !self->paint_failure_reported)
        {
          self->paint_failure_reported = true;
          spdlog::warn("Failed to paint Windows screen blocker at ({}, {})", self->target.left, self->target.top);
        }
      return 1;

    default:
      break;
    }

  return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

void
DesktopWindow::init()
{
  if (initialized)
    {
      return;
    }

  auto *windows_hinstance = (HINSTANCE)GetModuleHandle(nullptr);

  WNDCLASSEXA wclass =
    {sizeof(WNDCLASSEX), 0, window_proc, 0, 0, windows_hinstance, nullptr, nullptr, nullptr, nullptr, WINDOW_CLASS, nullptr};
  RegisterClassExA(&wclass);
  initialized = true;
}

void
DesktopWindow::set_visible(bool visible)
{
  if (hwnd == nullptr)
    {
      return;
    }
  ShowWindow(hwnd, visible ? SW_SHOW : SW_HIDE);
  if (visible)
    {
      WindowsCompat::SetWindowOnTop(hwnd, TRUE);
      if (spdlog::should_log(spdlog::level::debug))
        {
          RECT actual{};
          if (GetWindowRect(hwnd, &actual))
            {
              spdlog::debug(
                "Windows screen blocker target=({}, {}) actual=({}, {}) {}x{} matched={} visible={} topmost={} dpi={}",
                target.left,
                target.top,
                actual.left,
                actual.top,
                actual.right - actual.left,
                actual.bottom - actual.top,
                EqualRect(&actual, &target) != FALSE,
                IsWindowVisible(hwnd) != FALSE,
                (GetWindowLongPtr(hwnd, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0,
                GetDpiForWindow(hwnd));
            }
          else
            {
              spdlog::debug("Cannot query Windows screen blocker bounds at ({}, {}): {}",
                            target.left,
                            target.top,
                            GetLastError());
            }
        }
    }
}
