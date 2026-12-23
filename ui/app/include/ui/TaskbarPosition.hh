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

#ifndef WORKRAVE_UI_TASKBAR_POSITION_HH
#define WORKRAVE_UI_TASKBAR_POSITION_HH

// These values are stored in the user's preferences.
enum class TaskbarPosition
{
  Rightmost = 0,
  Leftmost = 1,
  BeforeApps = 2,
  AfterApps = 3,
  Manual = 4,
};

inline TaskbarPosition
taskbar_position_from_setting(int value)
{
  if (value < static_cast<int>(TaskbarPosition::Rightmost) || value > static_cast<int>(TaskbarPosition::Manual))
    {
      return TaskbarPosition::Rightmost;
    }
  return static_cast<TaskbarPosition>(value);
}

#endif
