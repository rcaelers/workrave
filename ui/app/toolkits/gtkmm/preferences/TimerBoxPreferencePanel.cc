// Copyright (C) 2002 - 2013 Rob Caelers & Raymond Penners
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

#include <gtkmm.h>

#include "commonui/nls.h"
#include "debug.hh"

#include "TimerBoxPreferencePanel.hh"

#include "core/IBreak.hh"
#include "config/IConfigurator.hh"
#include "core/ICore.hh"
#include "core/CoreConfig.hh"
#include "GtkUtil.hh"
#include "Hig.hh"
#include "ui/GUIConfig.hh"
#ifdef PLATFORM_OS_WINDOWS
#  include "ui/TaskbarPosition.hh"
#endif
#include "ui/TimerBoxControl.hh"
#include "utils/Platform.hh"

using namespace workrave;

TimerBoxPreferencePanel::TimerBoxPreferencePanel(std::shared_ptr<IApplicationContext> app, std::string n)
  : Gtk::HBox(false, 6)
  , app(app)
  , name(std::move(n))
{
  TRACE_ENTRY();
  create_page();
  init_page_values();
  enable_buttons();
  init_page_callbacks();

  GUIConfig::key_timerbox(name).connect(this, [this] { enable_buttons(); });

  for (int i = 0; i < BREAK_ID_SIZEOF; i++)
    {
      auto core = app->get_core();
      CoreConfig::break_enabled(BreakId(i)).connect(this, [this](bool enabled) { enable_buttons(); });
    }
}

//! Destructs the Applet Preference Notebook page.
TimerBoxPreferencePanel::~TimerBoxPreferencePanel()
{
  TRACE_ENTRY();
}

//! Initializes all widgets.
void
TimerBoxPreferencePanel::create_page()
{
  // Placement
  place_button = Gtk::manage(new Gtk::ComboBoxText());
  place_button->append(_("Place timers next to each other"));
  place_button->append(_("Place micro-break and rest break in one spot"));
  place_button->append(_("Place rest break and daily limit in one spot"));
  place_button->append(_("Place all timers in one spot"));

  // Cycle time spin button.
  cycle_entry = Gtk::manage(new Gtk::SpinButton());
  cycle_entry->set_range(1, 999);
  cycle_entry->set_increments(1, 10);
  cycle_entry->set_numeric(true);
  cycle_entry->set_width_chars(3);
  cycle_entry->signal_changed().connect(sigc::mem_fun(*this, &TimerBoxPreferencePanel::on_cycle_time_changed));

  // Timer display
  for (int i = 0; i < BREAK_ID_SIZEOF; i++)
    {
      Gtk::ComboBoxText *display_button = Gtk::manage(new Gtk::ComboBoxText());
      timer_display_button[i] = display_button;

      display_button->append(_("Hide"));
      display_button->append(_("Show"));
      display_button->append(_("Show only when this timer is first due"));
    }

  HigCategoryPanel *hig = Gtk::manage(new HigCategoryPanel(_("Display")));

  if (name == "main_window")
    {
      // Always-on-top
#if defined(PLATFORM_OS_UNIX)
      if (!workrave::utils::Platform::running_on_wayland())
#endif
        {
          ontop_cb = Gtk::manage(new Gtk::CheckButton(_("The status window stays always on top of other windows")));
          ontop_cb->signal_toggled().connect(sigc::mem_fun(*this, &TimerBoxPreferencePanel::on_always_on_top_toggled));
          ontop_cb->set_active(GUIConfig::main_window_always_on_top()());
        }

#if !defined(PLATFORM_OS_MACOS)
#if defined(PLATFORM_OS_UNIX)
      if (!workrave::utils::Platform::running_on_wayland())
#endif
        {
          hide_from_taskbar_cb = Gtk::manage(new Gtk::CheckButton(_("Hide from taskbar and window switcher")));
        }
#endif

      enabled_cb = Gtk::manage(new Gtk::CheckButton(_("Show status window")));
      enabled_cb->set_tooltip_text(
        _("Note that the status window is only hidden if "
          "the status icon, or an applet is shown. Some desktop environments "
          "do not support, or have disabled status icons."));
      hig->add_widget(*enabled_cb);

      auto *hide_title_bar = Gtk::manage(new Gtk::CheckButton(_("Hide title bar")));
      hide_title_bar->set_tooltip_text(_("Drag the timers to move the status window. Right-click for the menu."));
      hide_title_bar->set_active(GUIConfig::main_window_hide_title_bar()());
      hide_title_bar->signal_toggled().connect(
        [hide_title_bar] { GUIConfig::main_window_hide_title_bar().set(hide_title_bar->get_active()); });
      hig->add_widget(*hide_title_bar);
    }

#ifdef PLATFORM_OS_WINDOWS
  if (name == "applet")
    {
      enabled_cb = Gtk::manage(new Gtk::CheckButton(_("Show timers in taskbar")));
      hig->add_widget(*enabled_cb);

      auto *position = Gtk::manage(new Gtk::ComboBoxText());
      position->append(_("Rightmost available space"));
      position->append(_("Leftmost available space"));
      position->append(_("Before application icons"));
      position->append(_("After application icons"));
      position->append(_("Manual"));
      const auto mode = taskbar_position_from_setting(GUIConfig::taskbar_position()());
      position->set_active(static_cast<int>(mode));
      hig->add_label(_("Taskbar position:"), *position);

      auto *offset = Gtk::manage(new Gtk::SpinButton());
      offset->set_range(0, 100);
      offset->set_increments(1, 10);
      offset->set_digits(2);
      offset->set_numeric(true);
      offset->set_value(GUIConfig::taskbar_offset()());
      offset->set_sensitive(mode == TaskbarPosition::Manual);
      hig->add_label(_("Offset from left (%):"), *offset);

      position->signal_changed().connect([position] {
        const int row = position->get_active_row_number();
        if (row >= 0 && row != GUIConfig::taskbar_position()())
          {
            GUIConfig::taskbar_position().set(row);
          }
      });
      auto offset_changed = offset->signal_value_changed().connect(
        [offset] { GUIConfig::taskbar_offset().set(offset->get_value()); });
      GUIConfig::taskbar_position().connect(this, [position, offset](int value) {
        const auto mode = taskbar_position_from_setting(value);
        position->set_active(static_cast<int>(mode));
        offset->set_sensitive(mode == TaskbarPosition::Manual);
      });
      GUIConfig::taskbar_offset().connect(this, [offset, offset_changed](double value) mutable {
        const bool was_blocked = offset_changed.block();
        offset->set_value(value);
        offset_changed.block(was_blocked);
      });
    }
#endif

  if (ontop_cb != nullptr)
    {
      hig->add_widget(*ontop_cb);
    }
  if (hide_from_taskbar_cb != nullptr)
    {
      hig->add_widget(*hide_from_taskbar_cb);
    }

  hig->add_label(std::string(_("Placement")) + ":", *place_button);
  hig->add_label(std::string(_("Cycle time")) + ":", *cycle_entry);

  hig->add_caption(_("Timers"));

  // Layout
  hig->add_label(std::string(_("Micro-break")) + ":", *timer_display_button[0]);
  hig->add_label(std::string(_("Rest break")) + ":", *timer_display_button[1]);
  hig->add_label(std::string(_("Daily limit")) + ":", *timer_display_button[2]);

#ifndef PLATFORM_OS_WINDOWS
  if (name == "applet")
    {
      Gtk::Label *applet_fallback_enabled_lab = Gtk::manage(GtkUtil::create_label(_("Fallback applet enabled"), false));
      applet_fallback_enabled_cb = Gtk::manage(new Gtk::CheckButton());
      applet_fallback_enabled_cb->add(*applet_fallback_enabled_lab);
      hig->add_widget(*applet_fallback_enabled_cb);

      Gtk::Label *applet_icon_enabled_lab = Gtk::manage(GtkUtil::create_label(_("Show status icon"), false));
      applet_icon_enabled_cb = Gtk::manage(new Gtk::CheckButton());
      applet_icon_enabled_cb->add(*applet_icon_enabled_lab);
      hig->add_widget(*applet_icon_enabled_cb);
    }
#endif

  pack_end(*hig, true, true, 0);

  set_border_width(12);
}

//! Retrieves the applet configuration and sets the widgets.
void
TimerBoxPreferencePanel::init_page_values()
{
  int mp_slot = GUIConfig::timerbox_slot(name, BREAK_ID_MICRO_BREAK)();
  int rb_slot = GUIConfig::timerbox_slot(name, BREAK_ID_REST_BREAK)();
  int dl_slot = GUIConfig::timerbox_slot(name, BREAK_ID_DAILY_LIMIT)();
  int place;
  if (mp_slot < rb_slot && rb_slot < dl_slot)
    {
      place = 0;
    }
  else if (mp_slot == rb_slot && rb_slot == dl_slot)
    {
      place = 3;
    }
  else if (mp_slot == rb_slot)
    {
      place = 1;
    }
  else
    {
      place = 2;
    }
  place_button->set_active(place);

  for (int i = 0; i < BREAK_ID_SIZEOF; i++)
    {
      int flags = GUIConfig::timerbox_flags(name, (BreakId)i)();
      int showhide;
      if (flags & GUIConfig::BREAK_HIDE)
        {
          showhide = 0;
        }
      else if (flags & GUIConfig::BREAK_WHEN_FIRST)
        {
          showhide = 2;
        }
      else
        {
          showhide = 1;
        }
      timer_display_button[i]->set_active(showhide);
    }
  cycle_entry->set_value(GUIConfig::timerbox_cycle_time(name)());

  if (enabled_cb != nullptr)
    {
      enabled_cb->set_active(GUIConfig::timerbox_enabled(name)());
    }
  if (hide_from_taskbar_cb != nullptr)
    {
      hide_from_taskbar_cb->set_active(GUIConfig::main_window_hide_from_taskbar()());
    }

  if (applet_fallback_enabled_cb != nullptr)
    {
      applet_fallback_enabled_cb->set_active(GUIConfig::applet_fallback_enabled()());
    }
  if (applet_icon_enabled_cb != nullptr)
    {
      applet_icon_enabled_cb->set_active(GUIConfig::applet_icon_enabled()());
    }

  enable_buttons();
}

void
TimerBoxPreferencePanel::init_page_callbacks()
{
  place_button->signal_changed().connect(sigc::mem_fun(*this, &TimerBoxPreferencePanel::on_place_changed));

  if (enabled_cb != nullptr)
    {
      enabled_cb->signal_toggled().connect(sigc::mem_fun(*this, &TimerBoxPreferencePanel::on_enabled_toggled));
    }
  if (hide_from_taskbar_cb != nullptr)
    {
      hide_from_taskbar_cb->signal_toggled().connect(sigc::mem_fun(*this, &TimerBoxPreferencePanel::on_hide_from_taskbar_toggled));
    }

  if (applet_fallback_enabled_cb != nullptr)
    {
      applet_fallback_enabled_cb->signal_toggled().connect(
        sigc::mem_fun(*this, &TimerBoxPreferencePanel::on_applet_fallback_enabled_toggled));
    }

  if (applet_icon_enabled_cb != nullptr)
    {
      applet_icon_enabled_cb->signal_toggled().connect(
        sigc::mem_fun(*this, &TimerBoxPreferencePanel::on_applet_icon_enabled_toggled));
    }

  for (int i = 0; i < BREAK_ID_SIZEOF; i++)
    {
      timer_display_button[i]->signal_changed().connect(
        bind(sigc::mem_fun(*this, &TimerBoxPreferencePanel::on_display_changed), i));
    }
}

//! The applet on/off checkbox has been toggled.
void
TimerBoxPreferencePanel::on_enabled_toggled()
{
  bool on = enabled_cb->get_active();

  GUIConfig::timerbox_enabled(name).set(on);

  enable_buttons();
}

void
TimerBoxPreferencePanel::on_applet_fallback_enabled_toggled()
{
  bool on = applet_fallback_enabled_cb->get_active();
  GUIConfig::applet_fallback_enabled().set(on);
}

void
TimerBoxPreferencePanel::on_applet_icon_enabled_toggled()
{
  bool on = applet_icon_enabled_cb->get_active();
  GUIConfig::applet_icon_enabled().set(on);
}

//! The placement is changed.
void
TimerBoxPreferencePanel::on_place_changed()
{
  int slots[BREAK_ID_SIZEOF];
  int idx = place_button->get_active_row_number();
  switch (idx)
    {
    case 0:
      slots[BREAK_ID_MICRO_BREAK] = 0;
      slots[BREAK_ID_REST_BREAK] = 1;
      slots[BREAK_ID_DAILY_LIMIT] = 2;
      break;
    case 1:
      slots[BREAK_ID_MICRO_BREAK] = 0;
      slots[BREAK_ID_REST_BREAK] = 0;
      slots[BREAK_ID_DAILY_LIMIT] = 1;
      break;
    case 2:
      slots[BREAK_ID_MICRO_BREAK] = 0;
      slots[BREAK_ID_REST_BREAK] = 1;
      slots[BREAK_ID_DAILY_LIMIT] = 1;
      break;
    case 3:
      slots[BREAK_ID_MICRO_BREAK] = 0;
      slots[BREAK_ID_REST_BREAK] = 0;
      slots[BREAK_ID_DAILY_LIMIT] = 0;
      break;
    default:
      slots[BREAK_ID_MICRO_BREAK] = -1;
      slots[BREAK_ID_REST_BREAK] = -1;
      slots[BREAK_ID_DAILY_LIMIT] = -1;
    }

  for (int i = 0; i < BREAK_ID_SIZEOF; i++)
    {
      GUIConfig::timerbox_slot(name, (BreakId)i).set(slots[i]);
    }
}

//! The display of the specified break is changed.
void
TimerBoxPreferencePanel::on_display_changed(int break_id)
{
  int sel = timer_display_button[break_id]->get_active_row_number();
  int flags = 0;
  switch (sel)
    {
    case 0:
      flags |= GUIConfig::BREAK_HIDE;
      break;
    case 1:
      flags = 0;
      break;
    default:
      flags = GUIConfig::BREAK_WHEN_FIRST;
      break;
    }
  GUIConfig::timerbox_flags(name, (BreakId)break_id).set(flags);

  enable_buttons();
}

//! Enable widgets
void
TimerBoxPreferencePanel::enable_buttons()
{
  int count = 0;
  for (int i = 0; i < BREAK_ID_SIZEOF; i++)
    {
      if (timer_display_button[i]->get_active() == 0)
        {
          count++;
        }
    }

  if (name == "applet")
    {
      place_button->set_sensitive(count != 3);
      for (int i = 0; i < BREAK_ID_SIZEOF; i++)
        {
          auto core = app->get_core();
          auto b = core->get_break(BreakId(i));

          bool timer_on = b->is_enabled();
          timer_display_button[i]->set_sensitive(timer_on);
        }
      cycle_entry->set_sensitive(count != 3);
    }
  else if (name == "main_window")
    {
      for (int i = 0; i < BREAK_ID_SIZEOF; i++)
        {
          auto core = app->get_core();
          auto b = core->get_break(BreakId(i));
          timer_display_button[i]->set_sensitive(b->is_enabled());
        }
      if (count == 3)
        {
          if (GUIConfig::timerbox_enabled(name)())
            {
              GUIConfig::timerbox_enabled(name).set(false);
            }
          enabled_cb->set_active(false);
        }
      enabled_cb->set_sensitive(count != 3);
      place_button->set_sensitive(count != 3);
      cycle_entry->set_sensitive(count != 3);
      if (ontop_cb != nullptr)
        {
          ontop_cb->set_sensitive(count != 3);
        }
      if (hide_from_taskbar_cb != nullptr)
        {
          hide_from_taskbar_cb->set_sensitive(count != 3);
        }
    }
}

//! The applet cycle time has been changed.
void
TimerBoxPreferencePanel::on_cycle_time_changed()
{
  int value = (int)cycle_entry->get_value();
  GUIConfig::timerbox_cycle_time(name).set(value);
}

void
TimerBoxPreferencePanel::on_always_on_top_toggled()
{
  GUIConfig::main_window_always_on_top().set(ontop_cb->get_active());
}

void
TimerBoxPreferencePanel::on_hide_from_taskbar_toggled()
{
  GUIConfig::main_window_hide_from_taskbar().set(hide_from_taskbar_cb->get_active());
}
