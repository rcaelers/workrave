// Copyright (C) 2002 - 2012 Rob Caelers & Raymond Penners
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

#ifndef STATISTICSDIALOG_HH
#define STATISTICSDIALOG_HH

#include "stats/IStatistics.hh"
#include "stats/UsageHistory.hh"
#include "Hig.hh"
#include "ui/IApplicationContext.hh"

class UsageChart;

namespace Gtk
{
  class Label;
  class Button;
  class Calendar;
  class ComboBoxText;
  class Notebook;
  class Widget;
} // namespace Gtk

class StatisticsDialog : public HigDialog
{
public:
  explicit StatisticsDialog(std::shared_ptr<IApplicationContext> app);
  ~StatisticsDialog() override = default;

  static const int BREAK_STATS = 7;

  int run();

private:
  std::shared_ptr<IApplicationContext> app;

  /** Stats */
#if defined(HAVE_CORE_NEXT)
  workrave::stats::IStatistics::Ptr statistics;
#else
  workrave::stats::IStatistics *statistics{nullptr};
#endif

  /** Labels for break stats. */
  Gtk::Label *break_labels[workrave::BREAK_ID_SIZEOF][9]{};

  /** Usage label */
  Gtk::Label *usage_label{nullptr};

  /** Daily time. */
  Gtk::Label *daily_usage_time_label{nullptr};

  /** Weekly time. */
  Gtk::Label *weekly_usage_time_label{nullptr};

  /** Monthly time */
  Gtk::Label *monthly_usage_time_label{nullptr};

  /** Labels indicating the start time of the visible data. */
  Gtk::Label *date_label{nullptr};

  /** Calendar */
  Gtk::Calendar *calendar{nullptr};

  /** Forward button */
  Gtk::Button *forward_btn{nullptr};

  /** Back button */
  Gtk::Button *back_btn{nullptr};

  /** Last button */
  Gtk::Button *last_btn{nullptr};

  /** First button */
  Gtk::Button *first_btn{nullptr};

  /** Delete button */
  Gtk::Button *delete_btn{nullptr};

  /** Usage tab widgets */
  Gtk::ComboBoxText *usage_period_combo{nullptr};
  Gtk::Label *usage_range_label{nullptr};
  Gtk::Label *usage_total_label{nullptr};
  Gtk::Label *usage_average_label{nullptr};
  Gtk::Label *usage_peak_label{nullptr};
  UsageChart *usage_chart{nullptr};
  workrave::stats::UsagePeriod usage_period{workrave::stats::UsagePeriod::Daily};

  bool update_usage_real_time{false};

  void on_history_delete_all();

  void init_gui();

  void create_break_page(Gtk::Widget *tnotebook);
  void create_usage_page(Gtk::Widget *tnotebook);

  workrave::stats::IStatistics::Date get_calendar_date() const;
  void set_calendar_date(const workrave::stats::IStatistics::Date &date);
  void on_calendar_month_changed();
  void on_calendar_day_selected();
  void on_usage_period_changed();
  void on_usage_chart_bucket_activated(const workrave::stats::IStatistics::Date &date);
  void select_period_range(const workrave::stats::IStatistics::Date &start, const workrave::stats::IStatistics::Date &end);
  void on_history_go_back();
  void on_history_go_forward();
  void on_history_goto_last();
  void on_history_goto_first();
  void display_calendar_date();
  void display_statistics(workrave::stats::IStatistics::DailyStats *stats);
  void clear_display_statistics();
  void display_week_statistics();
  void display_month_statistics();
  void display_usage_statistics();
  bool on_timer();
};

#endif // STATISTICSWINDOW_HH
