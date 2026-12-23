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

#include "WindowsPopupMenu.hh"

#include <algorithm>
#include <bit>
#include <cstring>
#include <utility>
#include <commctrl.h>

#include "ui/GUIConfig.hh"
#include "utils/StringUtils.hh"

using namespace workrave::windows;

namespace
{
  class NativeMenuTheme
  {
  public:
    NativeMenuTheme()
    {
      // These UxTheme entry points are undocumented. Ordinal 135 had a
      // different signature before Windows 10 1903, so check the real OS
      // version before resolving it and leave unsupported systems unchanged.
      using RtlGetVersion = LONG(WINAPI *)(OSVERSIONINFOW *);
      auto get_version = std::bit_cast<RtlGetVersion>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"));
      OSVERSIONINFOW version{};
      version.dwOSVersionInfoSize = sizeof(version);
      if (get_version == nullptr || get_version(&version) != 0 || version.dwMajorVersion < 10
          || (version.dwMajorVersion == 10 && version.dwBuildNumber < 18362))
        {
          return;
        }

      uxtheme = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
      if (uxtheme != nullptr)
        {
          refresh_color_policy = std::bit_cast<RefreshColorPolicy>(GetProcAddress(uxtheme, MAKEINTRESOURCEA(104)));
          allow_dark_mode_for_window = std::bit_cast<AllowDarkModeForWindow>(GetProcAddress(uxtheme, MAKEINTRESOURCEA(133)));
          set_preferred_app_mode = std::bit_cast<SetPreferredAppMode>(GetProcAddress(uxtheme, MAKEINTRESOURCEA(135)));
          flush_menu_themes = std::bit_cast<FlushMenuThemes>(GetProcAddress(uxtheme, MAKEINTRESOURCEA(136)));
        }
    }

    NativeMenuTheme(const NativeMenuTheme &) = delete;
    NativeMenuTheme(NativeMenuTheme &&) = delete;
    NativeMenuTheme &operator=(const NativeMenuTheme &) = delete;
    NativeMenuTheme &operator=(NativeMenuTheme &&) = delete;
    ~NativeMenuTheme()
    {
      if (uxtheme != nullptr)
        {
          FreeLibrary(uxtheme);
        }
    }

    void apply(HWND hwnd, LightDarkTheme theme) const
    {
      if (hwnd == nullptr || refresh_color_policy == nullptr || allow_dark_mode_for_window == nullptr
          || set_preferred_app_mode == nullptr || flush_menu_themes == nullptr)
        {
          return;
        }

      PreferredAppMode mode = PreferredAppMode::Default;
      HIGHCONTRASTW contrast{};
      contrast.cbSize = sizeof(contrast);
      if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0)
          && (contrast.dwFlags & HCF_HIGHCONTRASTON) == 0)
        {
          switch (theme)
            {
            case LightDarkTheme::Light:
              mode = PreferredAppMode::ForceLight;
              break;
            case LightDarkTheme::Dark:
              mode = PreferredAppMode::ForceDark;
              break;
            case LightDarkTheme::Auto:
              mode = PreferredAppMode::AllowDark;
              break;
            }
        }

      // Refresh on every opening so Auto also follows changes made while the
      // application is running. Flush cached menu colours when switching mode.
      refresh_color_policy();
      set_preferred_app_mode(mode);
      allow_dark_mode_for_window(hwnd, mode == PreferredAppMode::AllowDark || mode == PreferredAppMode::ForceDark);
      flush_menu_themes();
    }

  private:
    enum class PreferredAppMode
    {
      Default,
      AllowDark,
      ForceDark,
      ForceLight
    };

    using RefreshColorPolicy = void(WINAPI *)();
    using AllowDarkModeForWindow = bool(WINAPI *)(HWND, bool);
    using SetPreferredAppMode = PreferredAppMode(WINAPI *)(PreferredAppMode);
    using FlushMenuThemes = void(WINAPI *)();

    HMODULE uxtheme{nullptr};
    RefreshColorPolicy refresh_color_policy{nullptr};
    AllowDarkModeForWindow allow_dark_mode_for_window{nullptr};
    SetPreferredAppMode set_preferred_app_mode{nullptr};
    FlushMenuThemes flush_menu_themes{nullptr};
  };

  UniqueBitmap load_menu_bitmap(const wchar_t *resource)
  {
    const int width = GetSystemMetrics(SM_CXSMICON);
    const int height = GetSystemMetrics(SM_CYSMICON);
    HICON loaded_icon = nullptr;
    if (FAILED(LoadIconWithScaleDown(GetModuleHandleW(nullptr), resource, width, height, &loaded_icon)))
      {
        return nullptr;
      }

    UniqueIcon icon(loaded_icon);

    // Native menus need a premultiplied-alpha bitmap. Draw the 32-bit icon
    // onto a transparent DIB so the background works with any menu theme.
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void *pixels = nullptr;
    UniqueBitmap bitmap(CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &pixels, nullptr, 0));
    UniqueDC dc(CreateCompatibleDC(nullptr));
    BOOL drawn = FALSE;
    if (bitmap != nullptr && dc != nullptr)
      {
        std::memset(pixels, 0, width * height * 4);
        HGDIOBJ previous = SelectObject(dc.get(), bitmap.get());
        if (previous != nullptr && previous != HGDI_ERROR)
          {
            drawn = DrawIconEx(dc.get(), 0, 0, icon.get(), width, height, 0, nullptr, DI_NORMAL);
            SelectObject(dc.get(), previous);
          }
      }
    if (!drawn)
      {
        return nullptr;
      }
    return bitmap;
  }
} // namespace

PopupMenu::PopupMenu(HWND owner)
  : owner(owner)
{
  static NativeMenuTheme theme;
  theme.apply(owner, GUIConfig::light_dark_mode()());

  menu.reset(CreatePopupMenu());
  if (menu)
    {
      MENUINFO info{};
      info.cbSize = sizeof(info);
      info.fMask = MIM_STYLE;
      info.dwStyle = MNS_CHECKORBMP;
      SetMenuInfo(menu.get(), &info);
    }
}

UINT
PopupMenu::show(POINT point) const
{
  SetForegroundWindow(owner);
  const UINT command = TrackPopupMenu(menu.get(), TPM_RETURNCMD | TPM_RIGHTBUTTON, point.x, point.y, 0, owner, nullptr);
  PostMessageW(owner, WM_NULL, 0, 0);
  return command;
}

void
PopupMenu::set_item_icon(HMENU target, UINT command, const std::string &name)
{
  if (name.empty())
    {
      return;
    }

  auto resource = workrave::utils::utf8_to_utf16("workrave_menu_" + name);
  std::replace(resource.begin(), resource.end(), L'-', L'_');
  auto bitmap = load_menu_bitmap(resource.c_str());
  if (!bitmap)
    {
      return;
    }

  bitmaps.push_back(std::move(bitmap));
  MENUITEMINFOW item{};
  item.cbSize = sizeof(item);
  item.fMask = MIIM_BITMAP;
  item.hbmpItem = bitmaps.back().get();
  if (!SetMenuItemInfoW(target, command, FALSE, &item))
    {
      bitmaps.pop_back();
    }
}
