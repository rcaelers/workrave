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

#ifndef WORKRAVE_UI_GTKMM_USAGECHART_HH
#define WORKRAVE_UI_GTKMM_USAGECHART_HH

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <gtkmm.h>

#include "stats/IStatistics.hh"

class UsageChart : public Gtk::DrawingArea
{
public:
  struct BarEntry
  {
    workrave::stats::IStatistics::Date start_date{};
    workrave::stats::IStatistics::Date end_date{};
    std::string label;
    std::string short_label;
    std::string duration_text;
    int64_t seconds{0};
    double intensity{0.0};
    bool selected{false};
    bool show_tick{false};
  };

  UsageChart();
  ~UsageChart() override = default;

  void set_data(std::vector<BarEntry> entries,
                int64_t scale_max_seconds,
                std::vector<std::pair<double, std::string>> y_ticks,
                const std::string &empty_text);

  sigc::signal<void, workrave::stats::IStatistics::Date, workrave::stats::IStatistics::Date> signal_bucket_activated();

protected:
  bool on_draw(const Cairo::RefPtr<Cairo::Context> &cr) override;
  bool on_motion_notify_event(GdkEventMotion *event) override;
  bool on_leave_notify_event(GdkEventCrossing *event) override;
  bool on_button_press_event(GdkEventButton *event) override;
  bool on_query_tooltip(int x, int y, bool keyboard_tooltip, const Glib::RefPtr<Gtk::Tooltip> &tooltip);

private:
  struct PlotGeometry
  {
    double left{0.0};
    double top{0.0};
    double width{0.0};
    double height{0.0};
  };

  [[nodiscard]] PlotGeometry compute_geometry(int alloc_width, int alloc_height) const;
  [[nodiscard]] int hit_test(double x, double y) const;

  std::vector<BarEntry> entries_;
  int64_t scale_max_seconds_{3600};
  std::vector<std::pair<double, std::string>> y_ticks_;
  std::string empty_text_;
  int hovered_index_{-1};

  sigc::signal<void, workrave::stats::IStatistics::Date, workrave::stats::IStatistics::Date> bucket_activated_signal_;
};

#endif // WORKRAVE_UI_GTKMM_USAGECHART_HH
