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

#include <gtkmm.h>
#include <gdkmm/types.h>

class Frame : public Gtk::Bin
{
public:
  using flash_signal_t = sigc::signal<void(bool)>;

  enum Style
  {
    STYLE_SOLID,
    STYLE_BREAK_WINDOW
  };

  Frame();
  ~Frame() override;

  void set_frame_width(guint width);
  void set_frame_style(Style style);
  void set_frame_color(const Gdk::RGBA &color);
  void set_frame_flashing(bool flashing);
  void set_flashing_enabled(bool enabled);
  flash_signal_t &signal_flash();

protected:
  void on_size_allocate(Gtk::Allocation &allocation) override;

  Gtk::SizeRequestMode get_request_mode_vfunc() const override;
  void get_preferred_width_vfunc(int &minimum_width, int &natural_width) const override;
  void get_preferred_height_vfunc(int &minimum_height, int &natural_height) const override;
  void get_preferred_width_for_height_vfunc(int height, int &minimum_width, int &natural_width) const override;
  void get_preferred_height_for_width_vfunc(int width, int &minimum_height, int &natural_height) const override;
  bool on_draw(const Cairo::RefPtr<Cairo::Context> &cr) override;

  void set_color(const Cairo::RefPtr<Cairo::Context> &cr, const Gdk::RGBA &color);

private:
  void set_frame_visible(bool visible);
  void on_flash(bool visible);

  //! Frame border width
  guint frame_width{1};

  //! Color of the frame.
  Gdk::RGBA frame_color;

  //! Black
  Gdk::RGBA color_black;

  //! Style of the frame.
  Style frame_style{STYLE_SOLID};

  bool frame_visible{false};
  bool flashing_enabled{true};

  //! Subscription to the shared flash clock
  sigc::connection flash_signal;

  //! Flash signal source
  flash_signal_t flash_signal_src;
};
