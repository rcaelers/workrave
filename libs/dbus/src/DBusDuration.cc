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

#include "dbus/DBusDuration.hh"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <limits>
#include <string>

#include "dbus/DBusException.hh"

namespace workrave::dbus
{
  namespace
  {
    DBusRemoteException invalid_duration(std::string_view text)
    {
      return DBusRemoteException() << error_code_info(DBUS_ERROR_INVALID_ARGS)
                                  << message_info("Invalid operation mode duration '" + std::string(text) + "'")
                                  << argument_info("duration");
    }
  }

  std::chrono::minutes parse_operation_mode_duration(std::string_view text)
  {
    std::chrono::seconds total{0};
    std::size_t i = 0;
    bool any_token = false;

    while (i < text.size())
      {
        while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i])) != 0)
          {
            ++i;
          }
        if (i >= text.size())
          {
            break;
          }

        std::size_t start = i;
        while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i])) != 0)
          {
            ++i;
          }
        if (i == start)
          {
            throw invalid_duration(text);
          }

        long long value = 0;
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        auto [ptr, ec] = std::from_chars(text.data() + start, text.data() + i, value);
        if (ec != std::errc())
          {
            throw invalid_duration(text);
          }
        any_token = true;

        // A bare number with no unit is treated as minutes.
        auto unit_seconds = 60;
        if (i < text.size() && std::isspace(static_cast<unsigned char>(text[i])) == 0)
          {
            char unit = static_cast<char>(std::tolower(static_cast<unsigned char>(text[i])));
            ++i;
            switch (unit)
              {
              case 'h':
                unit_seconds = 3600;
                break;
              case 'm':
                break;
              case 's':
                unit_seconds = 1;
                break;
              default:
                throw invalid_duration(text);
              }
          }

        if (value > (std::chrono::seconds::max() - total).count() / unit_seconds)
          {
            throw invalid_duration(text);
          }
        total += std::chrono::seconds(value * unit_seconds);
      }

    if (!any_token)
      {
        throw invalid_duration(text);
      }

    // libc++ uses a 32-bit representation for std::chrono::minutes on Windows.
    using WideMinutes = std::chrono::duration<long long, std::chrono::minutes::period>;
    using Clock = std::chrono::system_clock;
    const auto duration = std::chrono::duration_cast<WideMinutes>(total);
    const auto clock_remaining = Clock::time_point::max() - std::max(Clock::now(), Clock::time_point{});
    if (duration.count() > std::numeric_limits<int>::max() || duration > std::chrono::minutes::max()
        || duration > std::chrono::duration_cast<WideMinutes>(clock_remaining))
      {
        throw invalid_duration(text);
      }

    return std::chrono::duration_cast<std::chrono::minutes>(duration);
  }
} // namespace workrave::dbus
