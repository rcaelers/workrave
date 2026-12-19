// Copyright (C) 2026 Mehran Asaad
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

#ifndef WORKRAVE_LIBS_STATS_USAGEHISTORY_HH
#define WORKRAVE_LIBS_STATS_USAGEHISTORY_HH

#include <chrono>
#include <cstddef>
#include <vector>

#include "stats/IStatistics.hh"

namespace workrave::stats
{
  enum class UsagePeriod
  {
    Daily = 0,
    Weekly,
    Monthly,
    Yearly,
  };

  struct UsageBucket
  {
    IStatistics::Date start_date{};
    IStatistics::Date end_date{};
    std::chrono::seconds active_time{0};
    bool selected{false};
    bool is_current{false};
  };

  struct UsageSummary
  {
    UsagePeriod period{UsagePeriod::Daily};
    IStatistics::Date range_start{};
    IStatistics::Date range_end{};
    std::vector<UsageBucket> buckets;
    std::chrono::seconds total_time{0};
    std::chrono::seconds max_time{0};
    std::chrono::seconds average_active_time{0};
    size_t active_bucket_count{0};
  };

  //! Computes a clean Y-axis ceiling (in seconds) divisible into evenly spaced gridlines.
  [[nodiscard]] std::chrono::seconds nice_usage_scale_max(std::chrono::seconds peak, int tick_count = 4);

  //! Returns the Sunday-0..Saturday-6 start date of the week containing date.
  [[nodiscard]] IStatistics::Date week_start_for(const IStatistics::Date &date, int week_start);

  //! Aggregates active usage time for the given period, anchored to anchor_date.
  //! week_start uses Sunday=0 .. Saturday=6.
  [[nodiscard]] UsageSummary build_usage_summary(const IStatistics &statistics,
                                                 UsagePeriod period,
                                                 const IStatistics::Date &anchor_date,
                                                 const IStatistics::Date &today,
                                                 int week_start = 1);

  //! Convenience overload using today's local date.
  [[nodiscard]] UsageSummary build_usage_summary(const IStatistics &statistics,
                                                 UsagePeriod period,
                                                 const IStatistics::Date &anchor_date,
                                                 int week_start = 1);
} // namespace workrave::stats

#endif // WORKRAVE_LIBS_STATS_USAGEHISTORY_HH
