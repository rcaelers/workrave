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

#ifdef HAVE_CONFIG_H
#  include "config.h"
#endif

#include <gtest/gtest.h>

#include <chrono>
#include <map>
#include <optional>
#include <vector>

#include "stats/IStatistics.hh"
#include "stats/UsageHistory.hh"

using namespace workrave;
using namespace workrave::stats;

namespace
{
  using Date = IStatistics::Date;

  class FakeStatistics final : public IStatistics
  {
  public:
    void set_active_time(const Date &date, std::chrono::seconds seconds)
    {
      days[date] = seconds;
    }

    void start_new_day() override
    {
    }

    bool delete_all_history() override
    {
      days.clear();
      return true;
    }

    void update() override
    {
    }

    void save() override
    {
    }

    DailyStats *get_current_day() const override
    {
      return nullptr;
    }

    StatValue<int64_t> &break_counter(BreakId /*break_id*/, BreakStatValue /*type*/) override
    {
      static StatValue<int64_t> dummy;
      return dummy;
    }

    StatValue<std::chrono::seconds> &total_overdue(BreakId /*break_id*/) override
    {
      static StatValue<std::chrono::seconds> dummy;
      return dummy;
    }

    StatValue<std::chrono::seconds> &total_active_time() override
    {
      static StatValue<std::chrono::seconds> dummy;
      return dummy;
    }

    std::optional<DailyStats> get_day(const Date & /*date*/) const override
    {
      return std::nullopt;
    }

    std::vector<Date> get_dates(const Date &from, const Date &to) const override
    {
      std::vector<Date> result;
      for (const auto &[date, secs]: days)
        {
          if (date >= from && date <= to && secs.count() >= 0)
            {
              result.push_back(date);
            }
        }
      return result;
    }

    std::optional<Date> get_previous_date(const Date &date) const override
    {
      auto it = days.lower_bound(date);
      if (it == days.begin())
        {
          return std::nullopt;
        }
      return std::prev(it)->first;
    }

    std::optional<Date> get_next_date(const Date &date) const override
    {
      auto it = days.upper_bound(date);
      if (it == days.end())
        {
          return std::nullopt;
        }
      return it->first;
    }

    std::optional<Date> get_first_date() const override
    {
      if (days.empty())
        {
          return std::nullopt;
        }
      return days.begin()->first;
    }

    std::optional<Date> get_last_date() const override
    {
      if (days.empty())
        {
          return std::nullopt;
        }
      return days.rbegin()->first;
    }

    std::chrono::seconds get_total_active_time(const Date &from, const Date &to) const override
    {
      std::chrono::seconds total{0};
      for (const auto &[date, secs]: days)
        {
          if (date >= from && date <= to)
            {
              total += secs;
            }
        }
      return total;
    }

    std::map<Date, std::chrono::seconds> get_daily_active_times(const Date &from, const Date &to) const override
    {
      std::map<Date, std::chrono::seconds> result;
      for (auto it = days.lower_bound(from); it != days.end() && it->first <= to; ++it)
        {
          result[it->first] = it->second;
        }
      return result;
    }

  private:
    std::map<Date, std::chrono::seconds> days;
  };

  TEST(UsageHistoryTests, empty_statistics_produces_zero_buckets)
  {
    const FakeStatistics stats;
    const Date anchor{std::chrono::year{2024} / 2 / 15};

    const UsageSummary summary = build_usage_summary(stats, UsagePeriod::Daily, anchor, anchor);

    EXPECT_EQ(summary.buckets.size(), 29U); // 2024 is a leap year
    EXPECT_EQ(summary.total_time.count(), 0);
    EXPECT_EQ(summary.max_time.count(), 0);
    EXPECT_EQ(summary.average_active_time.count(), 0);
    EXPECT_TRUE(summary.buckets[14].selected);
    EXPECT_TRUE(summary.buckets[14].is_current);
  }

  TEST(UsageHistoryTests, daily_summary_aggregates_for_selected_month)
  {
    FakeStatistics stats;
    stats.set_active_time(std::chrono::year{2026} / 1 / 20, std::chrono::hours{2});
    stats.set_active_time(std::chrono::year{2026} / 3 / 5, std::chrono::hours{3});
    stats.set_active_time(std::chrono::year{2026} / 3 / 10, std::chrono::hours{5});

    const Date anchor{std::chrono::year{2026} / 3 / 10};
    const Date today{std::chrono::year{2026} / 3 / 12};
    const UsageSummary summary = build_usage_summary(stats, UsagePeriod::Daily, anchor, today);

    ASSERT_EQ(summary.buckets.size(), 31U);
    EXPECT_EQ(summary.buckets[4].active_time, std::chrono::hours{3});
    EXPECT_EQ(summary.buckets[9].active_time, std::chrono::hours{5});
    EXPECT_TRUE(summary.buckets[9].selected);
    EXPECT_TRUE(summary.buckets[11].is_current);

    EXPECT_EQ(summary.total_time, std::chrono::hours{8});
    EXPECT_EQ(summary.max_time, std::chrono::hours{5});
    EXPECT_EQ(summary.active_bucket_count, 2U);
    EXPECT_EQ(summary.average_active_time, std::chrono::hours{4});
  }

  TEST(UsageHistoryTests, weekly_summary_respects_week_start)
  {
    FakeStatistics stats;
    // 2026-01-04 is a Sunday, 2026-01-05 is a Monday.
    stats.set_active_time(std::chrono::year{2026} / 1 / 4, std::chrono::hours{1});
    stats.set_active_time(std::chrono::year{2026} / 1 / 5, std::chrono::hours{2});

    const Date anchor{std::chrono::year{2026} / 1 / 5};

    // Monday-start: Jan 4 is in the week of 2025-12-29..2026-01-04; Jan 5 starts 2026-01-05..2026-01-11.
    const UsageSummary mon_summary = build_usage_summary(stats, UsagePeriod::Weekly, anchor, anchor, 1);
    ASSERT_GE(mon_summary.buckets.size(), 52U);
    EXPECT_EQ(mon_summary.buckets[0].start_date, std::chrono::year{2025} / 12 / 29);
    EXPECT_EQ(mon_summary.buckets[0].active_time, std::chrono::hours{1});
    EXPECT_EQ(mon_summary.buckets[1].start_date, std::chrono::year{2026} / 1 / 5);
    EXPECT_EQ(mon_summary.buckets[1].active_time, std::chrono::hours{2});
    EXPECT_TRUE(mon_summary.buckets[1].selected);

    // Sunday-start: Jan 4 and Jan 5 are in the SAME week 2026-01-04..2026-01-10.
    const UsageSummary sun_summary = build_usage_summary(stats, UsagePeriod::Weekly, anchor, anchor, 0);
    EXPECT_EQ(sun_summary.buckets[1].start_date, std::chrono::year{2026} / 1 / 4);
    EXPECT_EQ(sun_summary.buckets[1].active_time, std::chrono::hours{3});
    EXPECT_TRUE(sun_summary.buckets[1].selected);
  }

  TEST(UsageHistoryTests, monthly_and_yearly_summaries)
  {
    FakeStatistics stats;
    stats.set_active_time(std::chrono::year{2024} / 6 / 15, std::chrono::hours{10});
    stats.set_active_time(std::chrono::year{2026} / 2 / 1, std::chrono::hours{4});
    stats.set_active_time(std::chrono::year{2026} / 2 / 10, std::chrono::hours{6});
    stats.set_active_time(std::chrono::year{2026} / 11 / 3, std::chrono::hours{8});

    const Date anchor{std::chrono::year{2026} / 2 / 10};

    const UsageSummary monthly = build_usage_summary(stats, UsagePeriod::Monthly, anchor, anchor);
    ASSERT_EQ(monthly.buckets.size(), 12U);
    EXPECT_EQ(monthly.buckets[1].active_time, std::chrono::hours{10});
    EXPECT_TRUE(monthly.buckets[1].selected);
    EXPECT_EQ(monthly.buckets[10].active_time, std::chrono::hours{8});
    EXPECT_EQ(monthly.total_time, std::chrono::hours{18});
    EXPECT_EQ(monthly.average_active_time, std::chrono::hours{9});

    const UsageSummary yearly = build_usage_summary(stats, UsagePeriod::Yearly, anchor, anchor);
    ASSERT_EQ(yearly.buckets.size(), 3U); // 2024, 2025, 2026
    EXPECT_EQ(yearly.buckets[0].active_time, std::chrono::hours{10});
    EXPECT_EQ(yearly.buckets[1].active_time, std::chrono::seconds{0});
    EXPECT_EQ(yearly.buckets[2].active_time, std::chrono::hours{18});
    EXPECT_TRUE(yearly.buckets[2].selected);
  }

  TEST(UsageHistoryTests, nice_scale_max_rounds_cleanly)
  {
    EXPECT_EQ(nice_usage_scale_max(std::chrono::seconds{0}, 4), std::chrono::hours{1});
    EXPECT_EQ(nice_usage_scale_max(std::chrono::minutes{10}, 4), std::chrono::minutes{20});
    EXPECT_EQ(nice_usage_scale_max(std::chrono::hours{5}, 4), std::chrono::hours{8});
  }
} // namespace
