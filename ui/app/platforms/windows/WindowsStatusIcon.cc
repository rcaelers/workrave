// Copyright (C) 2010, 2011, 2013 Rob Caelers <robc@krandor.org>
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

#include "ui/windows/WindowsStatusIcon.hh"

#include <algorithm>
#include <cstring>
#include <string>

#include <commctrl.h>
#include <shellapi.h>
#include <spdlog/spdlog.h>

#include "WindowsPopupMenu.hh"
#include "core/CoreTypes.hh"
#include "utils/StringUtils.hh"
#include "ui/GUIConfig.hh"

#include "debug.hh"

const UINT MYWM_TRAY_MESSAGE = WM_USER + 0x100;

#define NUM_ELEMENTS(x) (sizeof(x) / sizeof((x)[0]))

WindowsStatusIcon::WindowsStatusIcon(std::shared_ptr<IApplicationContext> app)
  : app(app)
  , menu_model(app->get_menu_model())
  , menu_helper(menu_model)
  , apphold(app->get_toolkit())

{
  TRACE_ENTRY();
  init();
  menu_helper.setup_event();
  auto core = app->get_core();
  workrave::utils::connect(core->signal_operation_mode_changed(), tracker, [this](auto mode) { set_operation_mode(mode); });
  workrave::OperationMode mode = core->get_regular_operation_mode();
  set_operation_mode(mode);
}

WindowsStatusIcon::~WindowsStatusIcon()
{
  TRACE_ENTRY();
  cleanup();
}

void
WindowsStatusIcon::set_operation_mode(workrave::OperationMode m)
{
  TRACE_ENTRY();

  HICON old_hicon = nid.hIcon;

  HINSTANCE hinstance = GetModuleHandle(nullptr);

  PCWSTR icon_name = L"workrave";
  switch (m)
    {
    case workrave::OperationMode::Normal:
      icon_name = L"workrave";
      break;
    case workrave::OperationMode::Quiet:
      icon_name = L"workravequiet";
      break;
    case workrave::OperationMode::Suspended:
      icon_name = L"workravesusp";
      break;
    }

  LoadIconMetric(hinstance, icon_name, LIM_SMALL, &nid.hIcon);
  nid.uFlags |= NIF_ICON;

  if (nid.hWnd != nullptr && visible)
    {
      Shell_NotifyIconW(NIM_MODIFY, &nid);
    }

  if (old_hicon != nullptr)
    {
      DestroyIcon(old_hicon);
    }
}

void
WindowsStatusIcon::set_tooltip(const std::string &text)
{
  std::wstring wtext = workrave::utils::utf8_to_utf16(text);

  if (!wtext.empty())
    {
      nid.uFlags |= NIF_TIP;
      wcsncpy(nid.szTip, wtext.data(), NUM_ELEMENTS(nid.szTip) - 1);
      nid.szTip[NUM_ELEMENTS(nid.szTip) - 1] = 0;
    }
  else
    {
      nid.uFlags &= ~NIF_TIP;
      nid.szTip[0] = 0;
    }

  if (nid.hWnd != nullptr && visible)
    {
      Shell_NotifyIconW(NIM_MODIFY, &nid);
    }
}

void
WindowsStatusIcon::show_balloon(const std::string &id, const std::string &balloon)
{
  TRACE_ENTRY();
  std::wstring winfo = workrave::utils::utf8_to_utf16(balloon);
  std::wstring wtitle = workrave::utils::utf8_to_utf16("Workrave");

  current_id = id;

  if (!winfo.empty() && !wtitle.empty())
    {
      nid.uFlags |= NIF_INFO;
      nid.dwInfoFlags = NIIF_INFO;

      wcsncpy(nid.szInfo, winfo.data(), NUM_ELEMENTS(nid.szInfo) - 1);
      nid.szInfo[NUM_ELEMENTS(nid.szInfo) - 1] = 0;

      wcsncpy(nid.szInfoTitle, wtitle.data(), NUM_ELEMENTS(nid.szInfoTitle) - 1);
      nid.szInfoTitle[NUM_ELEMENTS(nid.szInfoTitle) - 1] = 0;

      if (nid.hWnd != nullptr && visible)
        {
          Shell_NotifyIconW(NIM_MODIFY, &nid);
        }

      nid.uFlags &= ~(NIF_INFO);
    }
}

void
WindowsStatusIcon::add_icon()
{
  if (!Shell_NotifyIconW(NIM_ADD, &nid))
    {
      spdlog::warn("Failed to add Windows tray icon (NIM_ADD)");
      return;
    }

  // Explorer forgets the callback version whenever the icon is added again.
  nid.uVersion = NOTIFYICON_VERSION_4;
  if (!Shell_NotifyIconW(NIM_SETVERSION, &nid))
    {
      spdlog::warn("Failed to set Windows tray icon version 4 (NIM_SETVERSION)");
      return;
    }
  spdlog::debug("Registered Windows tray icon with version 4 callbacks");
}

void
WindowsStatusIcon::set_visible(bool visible)
{
  if (this->visible != visible)
    {
      this->visible = visible;
      apphold.set_hold(visible);

      if (nid.hWnd != nullptr)
        {
          if (visible)
            {
              add_icon();
            }
          else
            {
              Shell_NotifyIconW(NIM_DELETE, &nid);
            }
        }
    }
}

bool
WindowsStatusIcon::get_visible() const
{
  return visible;
}

HWND
WindowsStatusIcon::get_window_handle() const
{
  return nid.hWnd;
}

bool
WindowsStatusIcon::is_embedded() const
{
  return true;
}

boost::signals2::signal<void()> &
WindowsStatusIcon::signal_activate()
{
  return activate_signal;
}

boost::signals2::signal<void(std::string)> &
WindowsStatusIcon::signal_balloon_activate()
{
  return balloon_activate_signal;
}

void
WindowsStatusIcon::init()
{
  HINSTANCE hinstance = GetModuleHandle(nullptr);

  WNDCLASSA wclass;
  memset(&wclass, 0, sizeof(WNDCLASS));
  wclass.lpszClassName = "WorkraveTrayObserver";
  wclass.lpfnWndProc = window_proc;
  wclass.hInstance = hinstance;

  ATOM atom = RegisterClassA(&wclass);
  if (atom != 0)
    {
      tray_hwnd = CreateWindow(MAKEINTRESOURCE(atom), nullptr, WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, hinstance, nullptr);
    }

  if (tray_hwnd == nullptr)
    {
      UnregisterClass(MAKEINTRESOURCE(atom), hinstance);
    }
  else
    {
      SetWindowLongPtr(tray_hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
      wm_taskbarcreated = RegisterWindowMessageA("TaskbarCreated");
    }

  // {0D6F89D0-0565-4E03-B930-BB07C1E786FF}
  static const GUID guid = {0xd6f89d0, 0x565, 0x4e03, {0xb9, 0x30, 0xbb, 0x7, 0xc1, 0xe7, 0x86, 0xff}};

  memset(&nid, 0, sizeof(nid));
  nid.cbSize = sizeof(nid);
  nid.uID = 1;
  nid.uFlags = NIF_MESSAGE | NIF_SHOWTIP;
  nid.uCallbackMessage = MYWM_TRAY_MESSAGE;
  nid.hWnd = tray_hwnd;
  nid.guidItem = guid;

  set_tooltip("Workrave");
}

void
WindowsStatusIcon::cleanup()
{
  if (nid.hWnd != nullptr && visible)
    {
      Shell_NotifyIconW(NIM_DELETE, &nid);
      if (nid.hIcon != nullptr)
        {
          DestroyIcon(nid.hIcon);
        }
    }
}

void
WindowsStatusIcon::show_menu()
{
  POINT pt = {0};
  GetCursorPos(&pt);

  show_menu(pt.x, pt.y);
}

void
WindowsStatusIcon::show_menu(int x, int y, const std::string &submenu)
{
  auto root = menu_model->find_submenu(submenu);
  if (!root)
    {
      root = menu_model->get_root();
    }
  UINT command;
  {
    workrave::windows::PopupMenu menu(nid.hWnd);
    if (menu.get() == nullptr)
      {
        spdlog::warn("Failed to create Windows tray context menu");
        return;
      }
    init_menu(menu.get(), 0, root, menu);
    command = menu.show({x, y});
  }
  if (command != 0)
    {
      auto node = menu_helper.find_node(command - 1);
      if (node)
        {
          node->activate();
        }
    }
}

void
WindowsStatusIcon::init_menu(HMENU current_menu, int level, menus::Node::Ptr node, workrave::windows::PopupMenu &menu)
{
  // Zero means cancellation in TrackPopupMenu, but is a valid legacy command
  // (Preferences). Keep the shared command IDs unchanged and offset native IDs.
  uint32_t command = menu_helper.allocate_command(node->get_id()) + 1;

  std::wstring text = workrave::utils::utf8_to_utf16(node->get_dynamic_text());
  std::replace(text.begin(), text.end(), '_', '&');

  UINT flags = MF_STRING | MF_BYPOSITION;

  if (auto n = std::dynamic_pointer_cast<menus::SubMenuNode>(node); n)
    {
      HMENU popup{nullptr};
      if (level > 0)
        {
          popup = CreatePopupMenu();
          InsertMenuW(current_menu, -1, MF_POPUP | flags, (UINT_PTR)popup, text.c_str());
        }
      else
        {
          popup = current_menu;
        }

      for (auto &menu_to_add: n->get_children())
        {
          init_menu(popup, level + 1, menu_to_add, menu);
        }
    }

  else if (auto n = std::dynamic_pointer_cast<menus::SectionNode>(node); n)
    {
      for (auto &menu_to_add: n->get_children())
        {
          init_menu(current_menu, level, menu_to_add, menu);
        }
    }

  else if (auto n = std::dynamic_pointer_cast<menus::RadioGroupNode>(node); n)
    {
      for (auto &menu_to_add: n->get_children())
        {
          init_menu(current_menu, level, menu_to_add, menu);
        }
    }

  else if (auto n = std::dynamic_pointer_cast<menus::ActionNode>(node); n)
    {
      InsertMenuW(current_menu, -1, flags, (UINT_PTR)(command), text.c_str());
      menu.set_item_icon(current_menu, command, node->get_icon_name());
    }

  else if (auto n = std::dynamic_pointer_cast<menus::ToggleNode>(node); n)
    {
      if (n->is_checked())
        {
          flags |= MF_CHECKED;
        }
      InsertMenuW(current_menu, -1, flags, (UINT_PTR)(command), text.c_str());
    }

  else if (auto n = std::dynamic_pointer_cast<menus::RadioNode>(node); n)
    {
      if (n->is_checked())
        {
          flags |= MF_CHECKED;
        }
      InsertMenuW(current_menu, -1, flags, (UINT_PTR)(command), text.c_str());
    }

  else if (auto n = std::dynamic_pointer_cast<menus::SeparatorNode>(node); n)
    {
      InsertMenuW(current_menu, -1, MF_SEPARATOR | flags, (UINT_PTR)(command), text.c_str());
    }
}

LRESULT CALLBACK
WindowsStatusIcon::window_proc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
  TRACE_ENTRY_PAR(uMsg, wParam, lParam);
  auto *status_icon = (WindowsStatusIcon *)GetWindowLongPtr(hwnd, GWLP_USERDATA);
  if (status_icon != nullptr)
    {
      if (uMsg == status_icon->wm_taskbarcreated)
        {
          spdlog::debug("Received TaskbarCreated (tray icon visible={})", status_icon->visible);
          if (status_icon->visible && status_icon->nid.hWnd != nullptr)
            {
              status_icon->add_icon();
            }
        }
      else if (uMsg == MYWM_TRAY_MESSAGE)
        {
          switch (LOWORD(lParam))
            {
            case WM_CONTEXTMENU:
              {
                bool taking = status_icon->app->get_core()->is_taking();
                if (!taking || (GUIConfig::block_mode()() != BlockMode::All && GUIConfig::block_mode()() != BlockMode::Input))
                  {
                    spdlog::debug("Windows tray context menu requested (WM_CONTEXTMENU)");
                    status_icon->show_menu();
                  }
                else
                  {
                    spdlog::debug("Suppressed Windows tray context menu during a blocking break");
                  }
                break;
              }
            case WM_RBUTTONUP:
              // Version 4 puts the icon ID in HIWORD(lParam) instead of wParam.
              if (HIWORD(lParam) == 0 && wParam == status_icon->nid.uID)
                {
                  spdlog::debug("Received legacy Windows tray right-click (WM_RBUTTONUP)");
                }
              break;
            case NIN_SELECT:
              [[fallthrough]];
            case NIN_KEYSELECT:
              status_icon->activate_signal();
              break;
            case NIN_BALLOONUSERCLICK:
              status_icon->balloon_activate_signal(status_icon->current_id);
            default:
              break;
            }
        }
    }

  return DefWindowProc(hwnd, uMsg, wParam, lParam);
}
