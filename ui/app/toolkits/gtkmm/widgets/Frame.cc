// Copyright (C) 2001 - 2011 Raymond Penners <raymond@dotsphinx.com>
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

#include "Frame.hh"

namespace
{
  // All GTK prompts for a break share one phase, even when mapping a monitor
  // takes longer. Stop the clock as soon as the last prompt disconnects.
  class FlashClock
  {
  public:
    sigc::connection connect(const sigc::slot<void(bool)> &slot)
    {
      if (tick.empty())
        {
          start = g_get_monotonic_time();
          visible = true;
          schedule(half_period);
        }
      return tick.connect(slot);
    }

    void disconnect(sigc::connection &connection)
    {
      connection.disconnect();
      if (tick.empty())
        {
          timer.disconnect();
        }
    }

    bool visible{true};

  private:
    void schedule(gint64 remaining)
    {
      timer = Glib::signal_timeout().connect(sigc::mem_fun(*this, &FlashClock::on_timer), (remaining + 999) / 1000);
    }

    bool on_timer()
    {
      // A late GTK callback must not shift all subsequent transitions.
      const auto elapsed = g_get_monotonic_time() - start;
      schedule(half_period - elapsed % half_period);
      visible = (elapsed / half_period) % 2 == 0;
      tick(visible);
      return false;
    }

    static constexpr gint64 half_period = G_USEC_PER_SEC / 2;
    gint64 start{0};
    sigc::connection timer;
    Frame::flash_signal_t tick;
  };

  FlashClock flash_clock;
} // namespace

Frame::Frame()
  : frame_color(Gdk::RGBA("black"))
{
}

Frame::~Frame()
{
  flash_clock.disconnect(flash_signal);
}

void
Frame::set_frame_visible(bool visible)
{
  if (frame_visible != visible)
    {
      frame_visible = visible;
      // The enclosing frame paints the background that erases the border.
      auto *parent = get_parent();
      (parent != nullptr ? parent : this)->queue_draw();
    }
}

void
Frame::set_frame_style(const Style style)
{
  frame_style = style;
  int dfw = 1;
  switch (style)
    {
    case STYLE_BREAK_WINDOW:
      dfw = 3;
      break;
    case STYLE_SOLID:
      dfw = 1;
      break;
    }
  set_frame_width(dfw);
}

void
Frame::set_frame_color(const Gdk::RGBA &col)
{
  frame_color = col;
}

void
Frame::set_frame_width(guint width)
{
  frame_width = width;
}

void
Frame::set_frame_flashing(bool flashing)
{
  if (!flashing || !flashing_enabled)
    {
      flash_clock.disconnect(flash_signal);
      set_frame_visible(flashing);
    }
  else if (!flash_signal.connected())
    {
      flash_signal = flash_clock.connect(sigc::mem_fun(*this, &Frame::on_flash));
      set_frame_visible(flash_clock.visible);
    }
}

void
Frame::on_flash(bool visible)
{
  set_frame_visible(visible);
  flash_signal_src(visible);
}

void
Frame::on_size_allocate(Gtk::Allocation &allocation)
{
  Gtk::Widget *widget = get_child();
  guint b = get_border_width() + frame_width;

  Gtk::Allocation alloc;
  alloc.set_x(allocation.get_x() + b);
  alloc.set_y(allocation.get_y() + b);
  alloc.set_width(allocation.get_width() - 2 * b);
  alloc.set_height(allocation.get_height() - 2 * b);

  widget->size_allocate(alloc);
  set_allocation(allocation);
}

Gtk::SizeRequestMode
Frame::get_request_mode_vfunc() const
{
  return Gtk::Widget::get_request_mode_vfunc();
}

void
Frame::get_preferred_width_vfunc(int &minimum_width, int &natural_width) const
{
  const Gtk::Widget *widget = get_child();
  widget->get_preferred_width(minimum_width, natural_width);

  guint d = 2 * (get_border_width() + frame_width);
  minimum_width += d;
  natural_width += d;
}

void
Frame::get_preferred_height_vfunc(int &minimum_height, int &natural_height) const
{
  const Gtk::Widget *widget = get_child();
  widget->get_preferred_height(minimum_height, natural_height);

  guint d = 2 * (get_border_width() + frame_width);
  minimum_height += d;
  natural_height += d;
}

void
Frame::get_preferred_width_for_height_vfunc(int /* height */, int &minimum_width, int &natural_width) const
{
  get_preferred_width_vfunc(minimum_width, natural_width);
}

void
Frame::get_preferred_height_for_width_vfunc(int /* width */, int &minimum_height, int &natural_height) const
{
  get_preferred_height_vfunc(minimum_height, natural_height);
}

bool
Frame::on_draw(const Cairo::RefPtr<Cairo::Context> &cr)
{
  Glib::RefPtr<Gtk::StyleContext> style_context = get_style_context();

  // Physical width/height
  Gtk::Allocation allocation = get_allocation();
  int width = allocation.get_width();
  int height = allocation.get_height();

  switch (frame_style)
    {
    case STYLE_SOLID:
      if (frame_visible)
        {
          set_color(cr, frame_color);

          cr->rectangle(0, 0, frame_width, height);
          cr->fill();
          cr->rectangle(0 + width - frame_width, 0, frame_width, height);
          cr->fill();
          cr->rectangle(0 + frame_width, 0, width - 2 * frame_width, frame_width);
          cr->fill();
          cr->rectangle(0 + frame_width, 0 + height - frame_width, width - 2 * frame_width, frame_width);
          cr->fill();
        }
      break;

    case STYLE_BREAK_WINDOW:
      style_context->context_save();

      style_context->set_state((Gtk::StateFlags)0);

      style_context->add_class(GTK_STYLE_CLASS_BACKGROUND);
      style_context->render_background(cr, 0, 0, width, height);

      style_context->remove_class(GTK_STYLE_CLASS_BACKGROUND);
      style_context->add_class(GTK_STYLE_CLASS_FRAME);
      style_context->render_frame(cr, 0, 0, width, height);

      style_context->remove_class(GTK_STYLE_CLASS_FRAME);
      style_context->add_class(GTK_STYLE_CLASS_BACKGROUND);
      style_context->render_background(cr, 1, 1, width - 2, height - 2);

      style_context->remove_class(GTK_STYLE_CLASS_BACKGROUND);
      style_context->add_class(GTK_STYLE_CLASS_FRAME);
      style_context->render_frame(cr, 1, 1, width - 2, height - 2);

      style_context->context_restore();
      break;
    }

  Gtk::Widget::on_draw(cr);

  return true;
}

void
Frame::set_color(const Cairo::RefPtr<Cairo::Context> &cr, const Gdk::RGBA &color)
{
  cr->set_source_rgb(color.get_red(), color.get_green(), color.get_blue());
}

Frame::flash_signal_t &
Frame::signal_flash()
{
  return flash_signal_src;
}

void
Frame::set_flashing_enabled(bool enabled)
{
  flashing_enabled = enabled;
  if (!enabled && flash_signal.connected())
    {
      set_frame_flashing(true);
    }
}
