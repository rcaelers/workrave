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

#ifndef WORKRAVE_WINDOWS_POPUP_MENU_HH
#define WORKRAVE_WINDOWS_POPUP_MENU_HH

#include <string>
#include <vector>

#include "WindowsResources.hh"

namespace workrave::windows
{
  class PopupMenu
  {
  public:
    explicit PopupMenu(HWND owner);

    [[nodiscard]] HMENU get() const
    {
      return menu.get();
    }
    UINT show(POINT point) const;
    void set_item_icon(HMENU target, UINT command, const std::string &name);

  private:
    HWND owner;
    // Keep the bitmaps alive until after the menu is destroyed.
    std::vector<UniqueBitmap> bitmaps;
    UniqueMenu menu;
  };
} // namespace workrave::windows

#endif
