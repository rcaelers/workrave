// Copyright (C) 2002 - 2013 Rob Caelers <robc@krandor.nl>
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

#include <algorithm>
#include <array>
#include <optional>
#include <sstream>
#include <vector>

#include <ctime>
#include <cstring>

#include <fmt/chrono.h>
#include <gtkmm.h>

#include "debug.hh"
#include "commonui/nls.h"

#include "core/ICore.hh"

#include "StatisticsDialog.hh"
#include "commonui/Text.hh"
#include "GtkUtil.hh"
#include "commonui/Locale.hh"
#include "utils/Logging.hh"
#include "widgets/UsageChart.hh"

using namespace std;
using namespace workrave;
using namespace workrave::stats;

StatisticsDialog::StatisticsDialog(std::shared_ptr<IApplicationContext> app)
  : HigDialog(_("Statistics"), false, false)
  , app(app)
{
  auto core = app->get_core();
  statistics = core->get_statistics();
  statistics->update();

  init_gui();
  display_calendar_date();
}

int
StatisticsDialog::run()
{
  // Periodic timer.
  Glib::signal_timeout().connect(sigc::mem_fun(*this, &StatisticsDialog::on_timer), 1000);

  show_all();
  return 0;
}

void
StatisticsDialog::init_gui()
{
#if !defined(PLATFORM_OS_MACOS)
  Gtk::Notebook *tnotebook = Gtk::manage(new Gtk::Notebook());
  tnotebook->set_tab_pos(Gtk::POS_TOP);
#else
  Gtk::HBox *tnotebook = Gtk::manage(new Gtk::HBox(false, 6));
#endif

  // Calendar
  calendar = Gtk::manage(new Gtk::Calendar());
  calendar->signal_month_changed().connect(sigc::mem_fun(*this, &StatisticsDialog::on_calendar_month_changed));
  calendar->signal_day_selected().connect(sigc::mem_fun(*this, &StatisticsDialog::on_calendar_day_selected));
  calendar->set_display_options(Gtk::CALENDAR_SHOW_WEEK_NUMBERS | Gtk::CALENDAR_SHOW_DAY_NAMES | Gtk::CALENDAR_SHOW_HEADING);

  // Button box.
  Gtk::HBox *btnbox = Gtk::manage(new Gtk::HBox(false, 6));
  first_btn = Gtk::manage(GtkUtil::create_custom_stock_button(nullptr, "go-first"));
  first_btn->signal_clicked().connect(sigc::mem_fun(*this, &StatisticsDialog::on_history_goto_first));
  last_btn = Gtk::manage(GtkUtil::create_custom_stock_button(nullptr, "go-last"));
  last_btn->signal_clicked().connect(sigc::mem_fun(*this, &StatisticsDialog::on_history_goto_last));
  back_btn = Gtk::manage(GtkUtil::create_custom_stock_button(nullptr, "go-previous"));
  back_btn->signal_clicked().connect(sigc::mem_fun(*this, &StatisticsDialog::on_history_go_back));
  forward_btn = Gtk::manage(GtkUtil::create_custom_stock_button(nullptr, "go-next"));
  forward_btn->signal_clicked().connect(sigc::mem_fun(*this, &StatisticsDialog::on_history_go_forward));

  btnbox->pack_start(*first_btn, true, true, 0);
  btnbox->pack_start(*back_btn, true, true, 0);
  btnbox->pack_start(*forward_btn, true, true, 0);
  btnbox->pack_start(*last_btn, true, true, 0);

  // Info box
  date_label = Gtk::manage(new Gtk::Label);

  // Navigation box
  HigCategoryPanel *browsebox = Gtk::manage(new HigCategoryPanel(_("Browse history")));
  browsebox->add_widget(*btnbox);
  browsebox->add_widget(*calendar);

  // Delete button
  delete_btn = Gtk::manage(GtkUtil::create_custom_stock_button(_("Delete all statistics history"), "edit-delete"));
  delete_btn->signal_clicked().connect(sigc::mem_fun(*this, &StatisticsDialog::on_history_delete_all));
  browsebox->add_widget(*delete_btn);

  // Stats box
  HigCategoriesPanel *navbox = Gtk::manage(new HigCategoriesPanel());
  HigCategoryPanel *statbox = Gtk::manage(new HigCategoryPanel(_("Statistics"), true));
  statbox->add_label(_("Date:"), *date_label);
  statbox->add_widget(*tnotebook, true, true);
  navbox->pack_start(*statbox, true, true, 0);

  Gtk::HBox *hbox = Gtk::manage(new Gtk::HBox(false, 12));
  hbox->pack_start(*browsebox, false, false, 0);
  hbox->pack_start(*navbox, true, true, 0);

  create_break_page(tnotebook);
  create_usage_page(tnotebook);

  tnotebook->show_all();

#if !defined(PLATFORM_OS_MACOS)
  tnotebook->set_current_page(0);
#endif

  get_vbox()->pack_start(*hbox, true, true, 0);

  // Dialog
  Gtk::Button *button = add_button(_("Close"), Gtk::RESPONSE_CLOSE);
  button->set_image_from_icon_name("window-close", Gtk::ICON_SIZE_BUTTON);

  show_all();
}

void
StatisticsDialog::create_break_page(Gtk::Widget *tnotebook)
{
  Gtk::HBox *box = Gtk::manage(new Gtk::HBox(false, 3));
  Gtk::Label *lab = Gtk::manage(new Gtk::Label(_("Breaks")));
  box->pack_start(*lab, false, false, 0);

  Gtk::Table *table = Gtk::manage(new Gtk::Table(10, 5, false));
  table->set_row_spacings(2);
  table->set_col_spacings(6);
  table->set_border_width(6);

  Gtk::Widget *unique_label = GtkUtil::create_label_with_tooltip(_("Break prompts"),
                                                                 _("The number of times you were prompted to break, excluding"
                                                                   " repeated prompts for the same break"));

  Gtk::Widget *prompted_label = GtkUtil::create_label_with_tooltip(
    _("Repeated prompts"),
    _("The number of times you were repeatedly prompted to break"));

  Gtk::Widget *taken_label = GtkUtil::create_label_with_tooltip(_("Prompted breaks taken"),
                                                                _("The number of times you took a break when being prompted"));

  Gtk::Widget *natural_label = GtkUtil::create_label_with_tooltip(
    _("Natural breaks taken"),
    _("The number of times you took a break without being prompted"));

  Gtk::Widget *skipped_label = GtkUtil::create_label_with_tooltip(_("Breaks skipped"), _("The number of breaks you skipped"));

  Gtk::Widget *postponed_label = GtkUtil::create_label_with_tooltip(_("Breaks postponed"),
                                                                    _("The number of breaks you postponed"));

  Gtk::Widget *overdue_label = GtkUtil::create_label_with_tooltip(_("Overdue time"), _("The total time this break was overdue"));

  Gtk::Widget *usage_label = GtkUtil::create_label_with_tooltip(_("Usage"), _("Active computer usage"));

  Gtk::Widget *daily_usage_label = GtkUtil::create_label_with_tooltip(_("Daily"),
                                                                      _("The total computer usage for the selected day"));

  Gtk::Widget *weekly_usage_label = GtkUtil::create_label_with_tooltip(
    _("Weekly"),
    _("The total computer usage for the whole week of the selected day"));

  Gtk::Widget *monthly_usage_label = GtkUtil::create_label_with_tooltip(
    _("Monthly"),
    _("The total computer usage for the whole month of the selected day"));

  Gtk::HSeparator *hrule = Gtk::manage(new Gtk::HSeparator());
  Gtk::VSeparator *vrule = Gtk::manage(new Gtk::VSeparator());

  // Add labels to table.
  int y = 0;

  Gtk::Widget *mp_label = Gtk::manage(GtkUtil::create_label_for_break(BREAK_ID_MICRO_BREAK));
  Gtk::Widget *rb_label = Gtk::manage(GtkUtil::create_label_for_break(BREAK_ID_REST_BREAK));
  Gtk::Widget *dl_label = Gtk::manage(GtkUtil::create_label_for_break(BREAK_ID_DAILY_LIMIT));

  y = 0;
  GtkUtil::table_attach_left_aligned(*table, *mp_label, 2, y);
  GtkUtil::table_attach_left_aligned(*table, *rb_label, 3, y);
  GtkUtil::table_attach_left_aligned(*table, *dl_label, 4, y);

  y = 1;
  table->attach(*hrule, 0, 5, y, y + 1, Gtk::EXPAND | Gtk::FILL, Gtk::SHRINK);
  table->attach(*vrule, 1, 2, 0, 9, Gtk::SHRINK, Gtk::EXPAND | Gtk::FILL);

  y = 2;
  GtkUtil::table_attach_left_aligned(*table, *unique_label, 0, y++);
  GtkUtil::table_attach_left_aligned(*table, *prompted_label, 0, y++);
  GtkUtil::table_attach_left_aligned(*table, *taken_label, 0, y++);
  GtkUtil::table_attach_left_aligned(*table, *natural_label, 0, y++);
  GtkUtil::table_attach_left_aligned(*table, *skipped_label, 0, y++);
  GtkUtil::table_attach_left_aligned(*table, *postponed_label, 0, y++);
  GtkUtil::table_attach_left_aligned(*table, *overdue_label, 0, y++);

  hrule = Gtk::manage(new Gtk::HSeparator());
  table->attach(*hrule, 0, 5, y, y + 1, Gtk::EXPAND | Gtk::FILL, Gtk::SHRINK);
  y++;

  daily_usage_time_label = Gtk::manage(new Gtk::Label());
  weekly_usage_time_label = Gtk::manage(new Gtk::Label());
  monthly_usage_time_label = Gtk::manage(new Gtk::Label());

  vrule = Gtk::manage(new Gtk::VSeparator());
  table->attach(*vrule, 1, 2, y, y + 3, Gtk::SHRINK, Gtk::EXPAND | Gtk::FILL);
  GtkUtil::table_attach_right_aligned(*table, *daily_usage_label, 2, y);
  GtkUtil::table_attach_right_aligned(*table, *weekly_usage_label, 3, y);
  GtkUtil::table_attach_right_aligned(*table, *monthly_usage_label, 4, y);
  y++;

  hrule = Gtk::manage(new Gtk::HSeparator());
  table->attach(*hrule, 0, 5, y, y + 1, Gtk::EXPAND | Gtk::FILL, Gtk::SHRINK);
  y++;

  GtkUtil::table_attach_left_aligned(*table, *usage_label, 0, y);
  GtkUtil::table_attach_right_aligned(*table, *daily_usage_time_label, 2, y);
  GtkUtil::table_attach_right_aligned(*table, *weekly_usage_time_label, 3, y);
  GtkUtil::table_attach_right_aligned(*table, *monthly_usage_time_label, 4, y);

  // Put the breaks in table.
  for (int i = 0; i < BREAK_ID_SIZEOF; i++)
    {
      for (int j = 0; j < BREAK_STATS; j++)
        {
          break_labels[i][j] = Gtk::manage(new Gtk::Label());
          GtkUtil::table_attach_right_aligned(*table, *break_labels[i][j], i + 2, j + 2);
        }
    }

  box->show_all();

#if !defined(PLATFORM_OS_MACOS)
  ((Gtk::Notebook *)tnotebook)->append_page(*table, *box);
#else
  ((Gtk::HBox *)tnotebook)->pack_start(*table, true, true, 0);
#endif
}

void
StatisticsDialog::create_usage_page(Gtk::Widget *tnotebook)
{
  Gtk::HBox *tab_box = Gtk::manage(new Gtk::HBox(false, 3));
  Gtk::Label *tab_label = Gtk::manage(new Gtk::Label(_("Usage")));
  tab_box->pack_start(*tab_label, false, false, 0);
  tab_box->show_all();

  Gtk::VBox *page = Gtk::manage(new Gtk::VBox(false, 8));
  page->set_border_width(6);

  // Top bar: View type selector + summary metrics (mirroring TrafficMonitor List View).
  Gtk::HBox *toolbar = Gtk::manage(new Gtk::HBox(false, 8));
  Gtk::Label *view_label = Gtk::manage(new Gtk::Label(_("View type:")));
  usage_period_combo = Gtk::manage(new Gtk::ComboBoxText());
  usage_period_combo->append("daily", _("Daily"));
  usage_period_combo->append("weekly", _("Weekly"));
  usage_period_combo->append("monthly", _("Monthly"));
  usage_period_combo->append("yearly", _("Yearly"));
  usage_period_combo->set_active(0);
  usage_period_combo->signal_changed().connect(sigc::mem_fun(*this, &StatisticsDialog::on_usage_period_changed));

  usage_range_label = Gtk::manage(new Gtk::Label());
  usage_range_label->set_halign(Gtk::ALIGN_END);

  toolbar->pack_start(*view_label, false, false, 0);
  toolbar->pack_start(*usage_period_combo, false, false, 0);
  toolbar->pack_end(*usage_range_label, true, true, 0);
  page->pack_start(*toolbar, false, false, 0);

  Gtk::HBox *summary_bar = Gtk::manage(new Gtk::HBox(false, 12));
  usage_total_label = Gtk::manage(new Gtk::Label());
  usage_average_label = Gtk::manage(new Gtk::Label());
  usage_peak_label = Gtk::manage(new Gtk::Label());
  summary_bar->pack_start(*usage_total_label, false, false, 0);
  summary_bar->pack_start(*usage_average_label, false, false, 0);
  summary_bar->pack_start(*usage_peak_label, false, false, 0);
  page->pack_start(*summary_bar, false, false, 0);

  // Visual vertical bar chart.
  usage_chart = Gtk::manage(new UsageChart());
  usage_chart->signal_bucket_activated().connect(sigc::mem_fun(*this, &StatisticsDialog::on_usage_chart_bucket_activated));
  page->pack_start(*usage_chart, true, true, 0);

#if !defined(PLATFORM_OS_MACOS)
  ((Gtk::Notebook *)tnotebook)->append_page(*page, *tab_box);
#else
  ((Gtk::HBox *)tnotebook)->pack_start(*page, true, true, 0);
#endif
}

namespace
{
  //! Today, as the calendar sees it.
  workrave::stats::IStatistics::Date today_date()
  {
    return workrave::stats::date_of(workrave::stats::local_now());
  }

  bool date_is_within(const workrave::stats::IStatistics::Date &date,
                      const workrave::stats::IStatistics::Date &from,
                      const workrave::stats::IStatistics::Date &to)
  {
    return date >= from && date <= to;
  }

  //! The date the calendar widget is showing.
  workrave::stats::IStatistics::Date to_date(const Gtk::Calendar *calendar)
  {
    guint year = 0;
    guint month = 0;
    guint day = 0;
    calendar->get_date(year, month, day);

    // Gtk counts months from zero.
    return std::chrono::year{static_cast<int>(year)} / (month + 1) / day;
  }

  std::tm to_tm_date(const workrave::stats::IStatistics::Date &date)
  {
    return workrave::stats::to_tm(workrave::stats::to_local_time(date, std::chrono::seconds{0}));
  }

  std::string format_short_date(const workrave::stats::IStatistics::Date &date)
  {
    return fmt::format(fmt::runtime("{:%x}"), to_tm_date(date));
  }

  std::string format_bucket_label(workrave::stats::UsagePeriod period, const workrave::stats::UsageBucket &bucket)
  {
    switch (period)
      {
      case workrave::stats::UsagePeriod::Daily:
        return format_short_date(bucket.start_date);
      case workrave::stats::UsagePeriod::Weekly:
        return fmt::format("{} – {}", format_short_date(bucket.start_date), format_short_date(bucket.end_date));
      case workrave::stats::UsagePeriod::Monthly:
        return fmt::format(fmt::runtime("{:%B %Y}"), to_tm_date(bucket.start_date));
      case workrave::stats::UsagePeriod::Yearly:
        return std::to_string(static_cast<int>(bucket.start_date.year()));
      }
    return {};
  }

  std::string format_bucket_short_label(workrave::stats::UsagePeriod period,
                                        const workrave::stats::UsageBucket &bucket,
                                        size_t index)
  {
    switch (period)
      {
      case workrave::stats::UsagePeriod::Daily:
        return std::to_string(static_cast<unsigned>(bucket.start_date.day()));
      case workrave::stats::UsagePeriod::Weekly:
        return "W" + std::to_string(index + 1);
      case workrave::stats::UsagePeriod::Monthly:
        return fmt::format(fmt::runtime("{:%b}"), to_tm_date(bucket.start_date));
      case workrave::stats::UsagePeriod::Yearly:
        return std::to_string(static_cast<int>(bucket.start_date.year()));
      }
    return {};
  }

  bool should_show_tick(workrave::stats::UsagePeriod period, size_t index, size_t count)
  {
    if (count == 0)
      {
        return false;
      }
    switch (period)
      {
      case workrave::stats::UsagePeriod::Daily:
        {
          const unsigned day = static_cast<unsigned>(index + 1);
          return day == 1 || (day % 5 == 0);
        }
      case workrave::stats::UsagePeriod::Weekly:
        return index == 0 || index + 1 == count || ((index + 1) % 5 == 0);
      case workrave::stats::UsagePeriod::Monthly:
        return true;
      case workrave::stats::UsagePeriod::Yearly:
        {
          const size_t step = std::max<size_t>(1, (count + 9) / 10);
          return (index % step) == 0 || index + 1 == count;
        }
      }
    return false;
  }
} // namespace

void
StatisticsDialog::display_statistics(IStatistics::DailyStats *stats)
{
  IStatistics::DailyStats empty{};

  bool is_empty = stats == nullptr;
  if (is_empty)
    {
      stats = &empty;
    }

  if (stats->is_empty())
    {
      date_label->set_text("-");
    }
  else
    {
      const std::tm start = workrave::stats::to_tm(*stats->start);
      const std::tm stop = workrave::stats::to_tm(*stats->stop);
      auto data_range = fmt::format(fmt::runtime(_("{:%x}, from {:%X} to {:%X}")), start, start, stop);
      date_label->set_text(data_range);
    }

  int64_t value = stats->total_active_time.get().count();
  daily_usage_time_label->set_text(Text::time_to_string(value));

  // Put the breaks in table.
  for (int i = 0; i < BREAK_ID_SIZEOF; i++)
    {
      stringstream ss;

      value = stats->break_stats[i][BreakStatValue::UniqueBreaks].get();
      ss.str("");
      ss << value;
      break_labels[i][0]->set_text(ss.str());

      value = stats->break_stats[i][BreakStatValue::Prompted].get() - value;
      ss.str("");
      ss << value;
      break_labels[i][1]->set_text(ss.str());

      value = stats->break_stats[i][BreakStatValue::Taken].get();
      ss.str("");
      ss << value;
      break_labels[i][2]->set_text(ss.str());

      value = stats->break_stats[i][BreakStatValue::NaturalTaken].get();
      ss.str("");
      ss << value;
      break_labels[i][3]->set_text(ss.str());

      value = stats->break_stats[i][BreakStatValue::Skipped].get();
      ss.str("");
      ss << value;
      break_labels[i][4]->set_text(ss.str());

      value = stats->break_stats[i][BreakStatValue::Postponed].get();
      ss.str("");
      ss << value;
      break_labels[i][5]->set_text(ss.str());

      value = stats->total_overdue[i].get().count();

      break_labels[i][6]->set_text(Text::time_to_string(value));
    }
}

void
StatisticsDialog::display_week_statistics()
{
  using namespace std::chrono;

  const IStatistics::Date date = to_date(calendar);

  const auto weekday_of_date = weekday{sys_days{date}};
  const int offset = (static_cast<int>(weekday_of_date.c_encoding()) - Locale::get_week_start() + 7) % 7;

  const IStatistics::Date from{local_days{date} - days{offset}};
  const IStatistics::Date to{local_days{from} + days{6}};

  update_usage_real_time |= date_is_within(today_date(), from, to);

  const int64_t total_week = statistics->get_total_active_time(from, to).count();
  weekly_usage_time_label->set_text(total_week > 0 ? Text::time_to_string(total_week) : "");
}

void
StatisticsDialog::display_month_statistics()
{
  using namespace std::chrono;

  const IStatistics::Date date = to_date(calendar);

  const IStatistics::Date from{date.year() / date.month() / 1};
  const IStatistics::Date to{date.year() / date.month() / last};

  update_usage_real_time |= date_is_within(today_date(), from, to);

  const int64_t total_month = statistics->get_total_active_time(from, to).count();
  monthly_usage_time_label->set_text(total_month > 0 ? Text::time_to_string(total_month) : "");
}

void
StatisticsDialog::display_usage_statistics()
{
  if (usage_chart == nullptr)
    {
      return;
    }

  const IStatistics::Date anchor = get_calendar_date();
  const UsageSummary summary = build_usage_summary(*statistics, usage_period, anchor, Locale::get_week_start());

  const IStatistics::Date today = today_date();
  update_usage_real_time |= date_is_within(today, summary.range_start, summary.range_end);

  std::string range_text;
  switch (usage_period)
    {
    case UsagePeriod::Daily:
      range_text = fmt::format(fmt::runtime("{:%B %Y}"), to_tm_date(anchor));
      break;
    case UsagePeriod::Weekly:
    case UsagePeriod::Monthly:
      range_text = std::to_string(static_cast<int>(anchor.year()));
      break;
    case UsagePeriod::Yearly:
      range_text = fmt::format("{} – {}",
                               static_cast<int>(summary.range_start.year()),
                               static_cast<int>(summary.range_end.year()));
      break;
    }
  usage_range_label->set_text(range_text);

  usage_total_label->set_text(fmt::format(fmt::runtime(_("Total: {}")), Text::time_to_string(summary.total_time.count())));
  usage_average_label->set_text(
    fmt::format(fmt::runtime(_("Average: {}")), Text::time_to_string(summary.average_active_time.count())));
  usage_peak_label->set_text(fmt::format(fmt::runtime(_("Peak: {}")), Text::time_to_string(summary.max_time.count())));

  const std::chrono::seconds scale_max = nice_usage_scale_max(summary.max_time, 4);
  std::vector<std::pair<double, std::string>> y_ticks;
  for (int i = 0; i <= 4; ++i)
    {
      const double ratio = static_cast<double>(i) / 4.0;
      const int64_t secs = (scale_max.count() * i) / 4;
      y_ticks.emplace_back(ratio, Text::time_to_string(secs));
    }

  const int64_t chart_peak = std::max<int64_t>(summary.max_time.count(), 1);
  std::vector<UsageChart::BarEntry> chart_entries;
  chart_entries.reserve(summary.buckets.size());
  for (size_t i = 0; i < summary.buckets.size(); ++i)
    {
      const UsageBucket &bucket = summary.buckets[i];
      const int64_t secs = bucket.active_time.count();
      chart_entries.push_back(UsageChart::BarEntry{
        .date = bucket.start_date,
        .label = format_bucket_label(usage_period, bucket),
        .short_label = format_bucket_short_label(usage_period, bucket, i),
        .duration_text = Text::time_to_string(secs),
        .seconds = secs,
        .intensity = static_cast<double>(secs) / static_cast<double>(chart_peak),
        .selected = bucket.selected,
        .is_current = bucket.is_current,
        .show_tick = should_show_tick(usage_period, i, summary.buckets.size()),
      });
    }

  usage_chart->set_data(std::move(chart_entries), scale_max.count(), std::move(y_ticks), _("No usage data for this period"));
}

void
StatisticsDialog::clear_display_statistics()
{
  date_label->set_text("");
  daily_usage_time_label->set_text("");
  weekly_usage_time_label->set_text("");
  monthly_usage_time_label->set_text("");

  // Put the breaks in table.
  for (int i = 0; i < BREAK_ID_SIZEOF; i++)
    {
      for (int j = 0; j <= 6; j++)
        {
          break_labels[i][j]->set_text("");
        }
    }
}

void
StatisticsDialog::on_calendar_month_changed()
{
  display_calendar_date();
}

void
StatisticsDialog::on_calendar_day_selected()
{
  display_calendar_date();
}

void
StatisticsDialog::on_usage_period_changed()
{
  if (usage_period_combo == nullptr)
    {
      return;
    }

  const int active = usage_period_combo->get_active_row_number();
  if (active >= 0 && active <= 3)
    {
      usage_period = static_cast<UsagePeriod>(active);
      display_usage_statistics();
    }
}

void
StatisticsDialog::select_period_range(const IStatistics::Date &start, const IStatistics::Date &end)
{
  if (start == end)
    {
      set_calendar_date(start);
      return;
    }

  const std::vector<IStatistics::Date> dates = statistics->get_dates(start, end);
  set_calendar_date(!dates.empty() ? dates.back() : start);
}

void
StatisticsDialog::on_usage_chart_bucket_activated(const IStatistics::Date &date)
{
  if (usage_period == UsagePeriod::Daily)
    {
      set_calendar_date(date);
      return;
    }

  IStatistics::Date end = date;
  if (usage_period == UsagePeriod::Weekly)
    {
      end = IStatistics::Date{std::chrono::sys_days{date} + std::chrono::days{6}};
    }
  else if (usage_period == UsagePeriod::Monthly)
    {
      end = IStatistics::Date{date.year() / date.month() / std::chrono::last};
    }
  else if (usage_period == UsagePeriod::Yearly)
    {
      end = IStatistics::Date{date.year() / std::chrono::December / 31};
    }

  select_period_range(date, end);
}

workrave::stats::IStatistics::Date
StatisticsDialog::get_calendar_date() const
{
  return to_date(calendar);
}

void
StatisticsDialog::set_calendar_date(const IStatistics::Date &date)
{
  calendar->select_month(static_cast<unsigned>(date.month()) - 1, static_cast<int>(date.year()));
  calendar->select_day(static_cast<unsigned>(date.day()));
  display_calendar_date();
}

void
StatisticsDialog::display_calendar_date()
{
  const IStatistics::Date date = get_calendar_date();

  std::optional<IStatistics::DailyStats> stats = statistics->get_day(date);
  if (stats.has_value())
    {
      display_statistics(&stats.value());
    }
  else
    {
      clear_display_statistics();
    }

  update_usage_real_time = false;
  display_week_statistics();
  display_month_statistics();
  display_usage_statistics();

  std::optional<IStatistics::Date> first = statistics->get_first_date();
  std::optional<IStatistics::Date> last = statistics->get_last_date();

  forward_btn->set_sensitive(statistics->get_next_date(date).has_value());
  back_btn->set_sensitive(statistics->get_previous_date(date).has_value());
  last_btn->set_sensitive(last.has_value() && last.value() != date);
  first_btn->set_sensitive(first.has_value() && first.value() != date);
}

void
StatisticsDialog::on_history_go_back()
{
  std::optional<IStatistics::Date> date = statistics->get_previous_date(get_calendar_date());
  if (date.has_value())
    {
      set_calendar_date(date.value());
    }
}

void
StatisticsDialog::on_history_go_forward()
{
  std::optional<IStatistics::Date> date = statistics->get_next_date(get_calendar_date());
  if (date.has_value())
    {
      set_calendar_date(date.value());
    }
}

void
StatisticsDialog::on_history_goto_last()
{
  std::optional<IStatistics::Date> date = statistics->get_last_date();
  if (date.has_value())
    {
      set_calendar_date(date.value());
    }
}

void
StatisticsDialog::on_history_goto_first()
{
  std::optional<IStatistics::Date> date = statistics->get_first_date();
  if (date.has_value())
    {
      set_calendar_date(date.value());
    }
}

void
StatisticsDialog::on_history_delete_all()
{
  /* Modal dialogs interrupt GUI input. That can be a problem if for example a break is
  triggered while the message boxes are shown. The user would have no way to interact
  with the break window without closing out the dialog which may be hidden behind it.
  Temporarily override operation mode to avoid catastrophe, and remove the
  override before any return.
  */
  const char funcname[] = "StatisticsDialog::on_history_delete_all";
  app->get_core()->set_operation_mode_override(OperationMode::Suspended, funcname);

  // Confirm the user's intention
  string msg = HigUtil::create_alert_text(_("Warning"), _("You have chosen to delete your statistics history. Continue?"));
  Gtk::MessageDialog mb_ask(*this, msg, true, Gtk::MESSAGE_WARNING, Gtk::BUTTONS_YES_NO, false);
  mb_ask.set_title(_("Warning"));
  mb_ask.get_widget_for_response(Gtk::RESPONSE_NO)->grab_default();
  if (mb_ask.run() == Gtk::RESPONSE_YES)
    {
      mb_ask.hide();

      // Try to delete statistics history files
      for (;;)
        {
          if (statistics->delete_all_history())
            {
              msg = HigUtil::create_alert_text(_("Files deleted!"),
                                               _("The files containing your statistics history have been deleted."));
              Gtk::MessageDialog mb_info(*this, msg, true, Gtk::MESSAGE_INFO, Gtk::BUTTONS_OK, false);
              mb_info.set_title(_("Info"));
              mb_info.run();
              display_calendar_date();
              break;
            }

          msg = HigUtil::create_alert_text(_("File deletion failed!"),
                                           _("The files containing your statistics history could not be deleted. Try again?"));
          Gtk::MessageDialog mb_error(*this, msg, true, Gtk::MESSAGE_ERROR, Gtk::BUTTONS_YES_NO, false);
          mb_error.set_title(_("Error"));
          mb_error.get_widget_for_response(Gtk::RESPONSE_NO)->grab_default();
          if (mb_error.run() != Gtk::RESPONSE_YES)
            {
              break;
            }
        }
    }

  // Remove this function's operation mode override
  app->get_core()->remove_operation_mode_override(funcname);
}

//! Periodic heartbeat.
bool
StatisticsDialog::on_timer()
{
  if (update_usage_real_time)
    {
      statistics->update();
      display_calendar_date();
    }
  return true;
}
