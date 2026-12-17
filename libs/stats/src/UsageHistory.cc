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

#include "stats/UsageHistory.hh"

#include <algorithm>
#include <array>
#include <map>
#include <optional>
#include <utility>

#include "stats/LocalTime.hh"

namespace workrave::stats
{
  namespace
  {
    using Date = IStatistics::Date;

    int normalize_week_start(int week_start)
    {
      return ((week_start % 7) + 7) % 7;
    }

    Date add_days(const Date &date, int days_delta)
    {
      return Date{std::chrono::sys_days{date} + std::chrono::days{days_delta}};
    }

    Date month_start(std::chrono::year year, std::chrono::month month)
    {
      return year / month / 1;
    }

    Date month_end(std::chrono::year year, std::chrono::month month)
    {
      return std::chrono::year_month_day{year / month / std::chrono::last};
    }

    std::chrono::seconds sum_range(const std::map<Date, std::chrono::seconds> &daily, const Date &from, const Date &to)
    {
      std::chrono::seconds total{0};
      for (auto it = daily.lower_bound(from); it != daily.end() && it->first <= to; ++it)
        {
          total += it->second;
        }
      return total;
    }

    bool contains_date(const Date &from, const Date &to, const Date &date)
    {
      return date >= from && date <= to;
    }

    void append_daily_buckets(const std::map<Date, std::chrono::seconds> &daily,
                              const Date &from,
                              const Date &to,
                              const Date &anchor_date,
                              const Date &today,
                              std::vector<UsageBucket> &out)
    {
      for (Date d = from; d <= to; d = add_days(d, 1))
        {
          const auto it = daily.find(d);
          const std::chrono::seconds secs = it != daily.end() ? it->second : std::chrono::seconds{0};
          out.push_back(UsageBucket{
            .start_date = d,
            .end_date = d,
            .active_time = secs,
            .selected = (d == anchor_date),
            .is_current = (d == today),
          });
        }
    }

    void append_weekly_buckets(const std::map<Date, std::chrono::seconds> &daily,
                               const Date &from,
                               const Date &to,
                               const Date &anchor_date,
                               const Date &today,
                               int week_start,
                               std::vector<UsageBucket> &out)
    {
      const Date first_week = week_start_for(from, week_start);
      for (Date w_start = first_week; w_start <= to; w_start = add_days(w_start, 7))
        {
          const Date w_end = add_days(w_start, 6);
          out.push_back(UsageBucket{
            .start_date = w_start,
            .end_date = w_end,
            .active_time = sum_range(daily, w_start, w_end),
            .selected = contains_date(w_start, w_end, anchor_date),
            .is_current = contains_date(w_start, w_end, today),
          });
        }
    }

    void append_monthly_buckets(const std::map<Date, std::chrono::seconds> &daily,
                                std::chrono::year first_year,
                                std::chrono::year last_year,
                                const Date &anchor_date,
                                const Date &today,
                                std::vector<UsageBucket> &out)
    {
      for (int y = static_cast<int>(first_year); y <= static_cast<int>(last_year); ++y)
        {
          const std::chrono::year year{y};
          for (unsigned m = 1; m <= 12; ++m)
            {
              const std::chrono::month month{m};
              const Date m_start = month_start(year, month);
              const Date m_end = month_end(year, month);
              out.push_back(UsageBucket{
                .start_date = m_start,
                .end_date = m_end,
                .active_time = sum_range(daily, m_start, m_end),
                .selected = (year == anchor_date.year() && month == anchor_date.month()),
                .is_current = (year == today.year() && month == today.month()),
              });
            }
        }
    }

    void append_yearly_buckets(const std::map<Date, std::chrono::seconds> &daily,
                               std::chrono::year first_year,
                               std::chrono::year last_year,
                               const Date &anchor_date,
                               const Date &today,
                               std::vector<UsageBucket> &out)
    {
      for (int y = static_cast<int>(first_year); y <= static_cast<int>(last_year); ++y)
        {
          const std::chrono::year year{y};
          const Date y_start = year / std::chrono::January / 1;
          const Date y_end = year / std::chrono::December / 31;
          out.push_back(UsageBucket{
            .start_date = y_start,
            .end_date = y_end,
            .active_time = sum_range(daily, y_start, y_end),
            .selected = (year == anchor_date.year()),
            .is_current = (year == today.year()),
          });
        }
    }
  } // namespace

  std::chrono::seconds nice_usage_scale_max(std::chrono::seconds peak, int tick_count)
  {
    const int64_t ticks = std::max(tick_count, 1);
    const int64_t raw = peak.count();
    if (raw <= 0)
      {
        return std::chrono::hours{1};
      }

    // Nice per-tick intervals in seconds (1m .. 1000h).
    static constexpr std::array<int64_t, 16> nice_steps = {
      60,          // 1m
      300,         // 5m
      600,         // 10m
      900,         // 15m
      1800,        // 30m
      3600,        // 1h
      7200,        // 2h
      14400,       // 4h
      21600,       // 6h
      28800,       // 8h
      43200,       // 12h
      86400,       // 24h
      172800,      // 48h
      360000,      // 100h
      900000,      // 250h
      1800000,     // 500h
    };

    for (const int64_t step: nice_steps)
      {
        if (step * ticks >= raw)
          {
            return std::chrono::seconds{step * ticks};
          }
      }

    const int64_t min_step = (raw + ticks - 1) / ticks;
    const int64_t rounded_hours = ((min_step + 3599) / 3600) * 3600;
    return std::chrono::seconds{rounded_hours * ticks};
  }

  IStatistics::Date week_start_for(const IStatistics::Date &date, int week_start)
  {
    const int normalized_start = normalize_week_start(week_start);
    const auto weekday_of_date = std::chrono::weekday{std::chrono::sys_days{date}};
    const int offset = (static_cast<int>(weekday_of_date.c_encoding()) - normalized_start + 7) % 7;
    return add_days(date, -offset);
  }

  UsageSummary build_usage_summary(const IStatistics &statistics,
                                   UsagePeriod period,
                                   const IStatistics::Date &anchor_date,
                                   const IStatistics::Date &today,
                                   int week_start)
  {
    const Date effective_anchor = anchor_date.ok() ? anchor_date : today;
    const int normalized_week_start = normalize_week_start(week_start);

    UsageSummary summary;
    summary.period = period;

    // Determine chart window anchored to effective_anchor.
    switch (period)
      {
      case UsagePeriod::Daily:
        {
          summary.range_start = month_start(effective_anchor.year(), effective_anchor.month());
          summary.range_end = month_end(effective_anchor.year(), effective_anchor.month());
          break;
        }
      case UsagePeriod::Weekly:
        {
          summary.range_start = effective_anchor.year() / std::chrono::January / 1;
          summary.range_end = effective_anchor.year() / std::chrono::December / 31;
          break;
        }
      case UsagePeriod::Monthly:
        {
          summary.range_start = effective_anchor.year() / std::chrono::January / 1;
          summary.range_end = effective_anchor.year() / std::chrono::December / 31;
          break;
        }
      case UsagePeriod::Yearly:
        {
          const std::optional<Date> first_recorded = statistics.get_first_date();
          const std::optional<Date> last_recorded = statistics.get_last_date();
          const std::chrono::year min_year =
            first_recorded.has_value() ? std::min(first_recorded->year(), effective_anchor.year()) : effective_anchor.year();
          const std::chrono::year max_year =
            last_recorded.has_value() ? std::max(last_recorded->year(), effective_anchor.year()) : effective_anchor.year();
          summary.range_start = min_year / std::chrono::January / 1;
          summary.range_end = max_year / std::chrono::December / 31;
          break;
        }
      }

    // Query only the displayed range (expanded to week boundaries for Weekly mode).
    Date query_from = summary.range_start;
    Date query_to = summary.range_end;
    if (period == UsagePeriod::Weekly)
      {
        query_from = week_start_for(query_from, normalized_week_start);
        query_to = add_days(week_start_for(query_to, normalized_week_start), 6);
      }

    const std::map<Date, std::chrono::seconds> daily = statistics.get_daily_active_times(query_from, query_to);

    // Build chronological buckets for the selected range.
    switch (period)
      {
      case UsagePeriod::Daily:
        append_daily_buckets(daily, summary.range_start, summary.range_end, effective_anchor, today, summary.buckets);
        break;
      case UsagePeriod::Weekly:
        append_weekly_buckets(daily,
                              summary.range_start,
                              summary.range_end,
                              effective_anchor,
                              today,
                              normalized_week_start,
                              summary.buckets);
        break;
      case UsagePeriod::Monthly:
        append_monthly_buckets(daily,
                               effective_anchor.year(),
                               effective_anchor.year(),
                               effective_anchor,
                               today,
                               summary.buckets);
        break;
      case UsagePeriod::Yearly:
        append_yearly_buckets(daily,
                              summary.range_start.year(),
                              summary.range_end.year(),
                              effective_anchor,
                              today,
                              summary.buckets);
        break;
      }

    for (const UsageBucket &bucket: summary.buckets)
      {
        summary.total_time += bucket.active_time;
        summary.max_time = std::max(summary.max_time, bucket.active_time);
        if (bucket.active_time.count() > 0)
          {
            summary.active_bucket_count++;
          }
      }

    if (summary.active_bucket_count > 0)
      {
        summary.average_active_time = summary.total_time / static_cast<int64_t>(summary.active_bucket_count);
      }

    return summary;
  }

  UsageSummary build_usage_summary(const IStatistics &statistics,
                                   UsagePeriod period,
                                   const IStatistics::Date &anchor_date,
                                   int week_start)
  {
    return build_usage_summary(statistics, period, anchor_date, date_of(local_now()), week_start);
  }
} // namespace workrave::stats
