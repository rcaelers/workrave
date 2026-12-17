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

#include "UsageChart.hh"

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
  void set_intensity_color(const Cairo::RefPtr<Cairo::Context> &cr, double intensity, double alpha = 1.0)
  {
    if (intensity >= 0.75)
      {
        cr->set_source_rgba(0.94, 0.36, 0.30, alpha);
      }
    else if (intensity >= 0.45)
      {
        cr->set_source_rgba(0.93, 0.76, 0.22, alpha);
      }
    else if (intensity >= 0.20)
      {
        cr->set_source_rgba(0.42, 0.72, 0.42, alpha);
      }
    else
      {
        cr->set_source_rgba(0.29, 0.56, 0.85, alpha);
      }
  }
} // namespace

UsageChart::UsageChart()
{
  add_events(Gdk::POINTER_MOTION_MASK | Gdk::LEAVE_NOTIFY_MASK | Gdk::BUTTON_PRESS_MASK);
  set_has_tooltip(true);
  signal_query_tooltip().connect(sigc::mem_fun(*this, &UsageChart::on_query_tooltip));
  set_size_request(360, 165);
}

void
UsageChart::set_data(std::vector<BarEntry> entries,
                     int64_t scale_max_seconds,
                     std::vector<std::pair<double, std::string>> y_ticks,
                     const std::string &empty_text)
{
  const size_t prev_count = entries_.size();
  entries_ = std::move(entries);
  scale_max_seconds_ = std::max<int64_t>(scale_max_seconds, 1);
  y_ticks_ = std::move(y_ticks);
  empty_text_ = empty_text;
  if (entries_.size() != prev_count)
    {
      hovered_index_ = -1;
    }
  if (hovered_index_ >= 0)
    {
      trigger_tooltip_query();
    }
  queue_draw();
}

sigc::signal<void, workrave::stats::IStatistics::Date, workrave::stats::IStatistics::Date>
UsageChart::signal_bucket_activated()
{
  return bucket_activated_signal_;
}

UsageChart::PlotGeometry
UsageChart::compute_geometry(int alloc_width, int alloc_height) const
{
  double max_y_label = 36.0;
  for (const auto &tick: y_ticks_)
    {
      Glib::RefPtr<Pango::Layout> layout = const_cast<UsageChart *>(this)->create_pango_layout(tick.second);
      int tw = 0;
      int th = 0;
      layout->get_pixel_size(tw, th);
      max_y_label = std::max(max_y_label, static_cast<double>(tw));
    }

  const double left = max_y_label + 12.0;
  const double right = 10.0;
  const double top = 12.0;
  const double bottom = 24.0;

  PlotGeometry g;
  g.left = left;
  g.top = top;
  g.width = std::max(1.0, static_cast<double>(alloc_width) - left - right);
  g.height = std::max(1.0, static_cast<double>(alloc_height) - top - bottom);
  return g;
}

int
UsageChart::hit_test(double x, double y) const
{
  if (entries_.empty())
    {
      return -1;
    }

  const Gtk::Allocation alloc = get_allocation();
  const PlotGeometry plot = compute_geometry(alloc.get_width(), alloc.get_height());

  if (x < plot.left || x > plot.left + plot.width || y < plot.top || y > plot.top + plot.height)
    {
      return -1;
    }

  const double slot_w = plot.width / static_cast<double>(entries_.size());
  const int idx = static_cast<int>((x - plot.left) / slot_w);
  if (idx < 0 || idx >= static_cast<int>(entries_.size()))
    {
      return -1;
    }

  return idx;
}

bool
UsageChart::on_motion_notify_event(GdkEventMotion *event)
{
  const int idx = hit_test(event->x, event->y);
  if (idx != hovered_index_)
    {
      hovered_index_ = idx;
      trigger_tooltip_query();
      queue_draw();
    }
  return Gtk::DrawingArea::on_motion_notify_event(event);
}

bool
UsageChart::on_leave_notify_event(GdkEventCrossing *event)
{
  if (hovered_index_ != -1)
    {
      hovered_index_ = -1;
      queue_draw();
    }
  return Gtk::DrawingArea::on_leave_notify_event(event);
}

bool
UsageChart::on_button_press_event(GdkEventButton *event)
{
  if (event->button == 1)
    {
      const int idx = hit_test(event->x, event->y);
      if (idx >= 0 && idx < static_cast<int>(entries_.size()))
        {
          const BarEntry &entry = entries_[static_cast<size_t>(idx)];
          bucket_activated_signal_.emit(entry.start_date, entry.end_date);
          return true;
        }
    }
  return Gtk::DrawingArea::on_button_press_event(event);
}

bool
UsageChart::on_query_tooltip(int x, int y, bool /*keyboard_tooltip*/, const Glib::RefPtr<Gtk::Tooltip> &tooltip)
{
  const int idx = hit_test(x, y);
  if (idx < 0 || idx >= static_cast<int>(entries_.size()))
    {
      return false;
    }

  const BarEntry &entry = entries_[static_cast<size_t>(idx)];
  tooltip->set_text(entry.label + "\n" + entry.duration_text);
  return true;
}

bool
UsageChart::on_draw(const Cairo::RefPtr<Cairo::Context> &cr)
{
  const Gtk::Allocation alloc = get_allocation();
  const int w = alloc.get_width();
  const int h = alloc.get_height();
  const PlotGeometry plot = compute_geometry(w, h);

  Glib::RefPtr<Gtk::StyleContext> style = get_style_context();
  const Gdk::RGBA fg = style->get_color(Gtk::STATE_FLAG_NORMAL);

  // Horizontal gridlines & Y-axis labels.
  for (const auto &tick: y_ticks_)
    {
      const double y = plot.top + plot.height * (1.0 - std::clamp(tick.first, 0.0, 1.0));
      cr->set_source_rgba(fg.get_red(), fg.get_green(), fg.get_blue(), tick.first <= 0.0 ? 0.28 : 0.12);
      cr->set_line_width(1.0);
      cr->move_to(plot.left, std::floor(y) + 0.5);
      cr->line_to(plot.left + plot.width, std::floor(y) + 0.5);
      cr->stroke();

      Glib::RefPtr<Pango::Layout> layout = create_pango_layout(tick.second);
      int tw = 0;
      int th = 0;
      layout->get_pixel_size(tw, th);
      cr->set_source_rgba(fg.get_red(), fg.get_green(), fg.get_blue(), 0.7);
      cr->move_to(plot.left - tw - 6.0, y - th / 2.0);
      layout->show_in_cairo_context(cr);
    }

  if (entries_.empty())
    {
      return true;
    }

  bool any_nonzero = false;
  for (const BarEntry &entry: entries_)
    {
      if (entry.seconds > 0)
        {
          any_nonzero = true;
          break;
        }
    }

  const size_t count = entries_.size();
  const double slot_w = plot.width / static_cast<double>(count);
  const double bar_pad = std::clamp(slot_w * 0.18, 1.0, 8.0);
  const double bar_w = std::max(2.0, slot_w - (2.0 * bar_pad));
  double last_tick_right = plot.left - 100.0;
  constexpr double min_tick_gap = 6.0;

  for (size_t i = 0; i < count; ++i)
    {
      const BarEntry &entry = entries_[i];
      const double slot_x = plot.left + (static_cast<double>(i) * slot_w);
      const double bar_x = slot_x + ((slot_w - bar_w) / 2.0);

      if (static_cast<int>(i) == hovered_index_)
        {
          cr->set_source_rgba(fg.get_red(), fg.get_green(), fg.get_blue(), 0.06);
          cr->rectangle(slot_x, plot.top, slot_w, plot.height);
          cr->fill();
        }

      if (entry.seconds > 0)
        {
          const double raw_ratio = static_cast<double>(entry.seconds) / static_cast<double>(scale_max_seconds_);
          const double h_ratio = std::clamp(raw_ratio, 0.0, 1.0);
          const double bar_h = std::max(2.0, h_ratio * plot.height);
          const double bar_y = plot.top + plot.height - bar_h;

          set_intensity_color(cr, entry.intensity, entry.selected ? 1.0 : 0.85);
          cr->rectangle(bar_x, bar_y, bar_w, bar_h);
          cr->fill();

          if (entry.selected)
            {
              cr->set_source_rgba(fg.get_red(), fg.get_green(), fg.get_blue(), 0.85);
              cr->set_line_width(1.5);
              cr->rectangle(bar_x, bar_y, bar_w, bar_h);
              cr->stroke();
            }
        }
      else if (entry.selected)
        {
          cr->set_source_rgba(fg.get_red(), fg.get_green(), fg.get_blue(), 0.45);
          cr->set_line_width(1.5);
          cr->move_to(bar_x, plot.top + plot.height - 1.0);
          cr->line_to(bar_x + bar_w, plot.top + plot.height - 1.0);
          cr->stroke();
        }

      if (entry.show_tick && !entry.short_label.empty())
        {
          Glib::RefPtr<Pango::Layout> layout = create_pango_layout(entry.short_label);
          int tw = 0;
          int th = 0;
          layout->get_pixel_size(tw, th);
          const double tx = std::clamp(slot_x + (slot_w - tw) / 2.0, plot.left, plot.left + plot.width - tw);
          if (tx >= last_tick_right + min_tick_gap)
            {
              cr->set_source_rgba(fg.get_red(), fg.get_green(), fg.get_blue(), entry.selected ? 0.95 : 0.7);
              cr->move_to(tx, plot.top + plot.height + 5.0);
              layout->show_in_cairo_context(cr);
              last_tick_right = tx + tw;
            }
        }
    }

  if (!any_nonzero && !empty_text_.empty())
    {
      Glib::RefPtr<Pango::Layout> layout = create_pango_layout(empty_text_);
      int tw = 0;
      int th = 0;
      layout->get_pixel_size(tw, th);
      cr->set_source_rgba(fg.get_red(), fg.get_green(), fg.get_blue(), 0.55);
      cr->move_to(plot.left + (plot.width - tw) / 2.0, plot.top + (plot.height - th) / 2.0);
      layout->show_in_cairo_context(cr);
    }

  return true;
}
