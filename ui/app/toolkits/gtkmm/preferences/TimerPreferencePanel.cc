// Copyright (C) 2002 - 2013 Raymond Penners <raymond@dotsphinx.com>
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

#include <gtkmm/button.h>
#include <gtkmm/messagedialog.h>
#include <gtkmm/spinbutton.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/windowgroup.h>

#include "commonui/nls.h"
#include "debug.hh"

#include "core/ICore.hh"
#include "config/IConfigurator.hh"
#include "core/IBreak.hh"

#include "TimeEntry.hh"
#include "TimerPreferencePanel.hh"
#include "GtkUtil.hh"
#include "Hig.hh"
#include "Ui.hh"

#include "ui/GUIConfig.hh"
#include "core/CoreConfig.hh"
#include "ui/TimerPreferences.hh"
#include "DataConnector.hh"

using namespace std;
using namespace workrave;
using namespace workrave::config;

TimerPreferencePanel::TimerPreferencePanel(std::shared_ptr<IApplicationContext> app,
                                           BreakId t,
                                           Glib::RefPtr<Gtk::SizeGroup> hsize_group,
                                           Glib::RefPtr<Gtk::SizeGroup> vsize_group)
  : Gtk::VBox(false, 6)
  , connector(std::make_shared<DataConnector>(app))

{
  break_id = t;

  Gtk::VBox *box = Gtk::manage(new Gtk::VBox(false, 6));

  // Enabled/Disabled checkbox
  Gtk::Label *enabled_lab = Gtk::manage(GtkUtil::create_label(_("Enable timer"), true));
  enabled_cb = Gtk::manage(new Gtk::CheckButton());
  enabled_cb->add(*enabled_lab);
  enabled_cb->signal_toggled().connect(sigc::mem_fun(*this, &TimerPreferencePanel::on_enabled_toggled));

  HigCategoriesPanel *categories = Gtk::manage(new HigCategoriesPanel());

  Gtk::Widget *prelude_frame = Gtk::manage(create_prelude_panel());
  Gtk::Widget *timers_frame = Gtk::manage(create_timers_panel(hsize_group, vsize_group));
  Gtk::Widget *opts_frame = Gtk::manage(create_options_panel());

  categories->add(*timers_frame);
  categories->add(*opts_frame);

  enable_buttons();

  // Overall box
  box->pack_start(*categories, false, false, 0);
  box->pack_start(*prelude_frame, false, false, 0);

  auto *restore = Gtk::manage(new Gtk::Button(_("Restore defaults")));
  restore->signal_clicked().connect(sigc::mem_fun(*this, &TimerPreferencePanel::on_restore_defaults));

  auto *header = Gtk::manage(new Gtk::HBox(false, 6));
  header->pack_start(*enabled_cb, false, false);
  header->pack_end(*restore, false, false);
  pack_start(*header, false, false);
  pack_start(*box, false, false, 0);

  connector->connect(CoreConfig::break_enabled(break_id), dc::wrap(enabled_cb));

  set_border_width(12);
}

TimerPreferencePanel::~TimerPreferencePanel()
{

}

void
TimerPreferencePanel::on_restore_defaults()
{
  auto *parent = dynamic_cast<Gtk::Window *>(get_toplevel());
  if (parent == nullptr)
    {
      return;
    }

  // Keep the modal confirmation from blocking an incoming break window.
  Glib::RefPtr<Gtk::WindowGroup> group;
  if (!parent->has_group())
    {
      group = Gtk::WindowGroup::create();
      group->add_window(*parent);
    }

  const auto question = Glib::ustring::compose(_("Restore default settings for “%1”?"), Ui::get_break_name(break_id));
  Gtk::MessageDialog dialog(*parent, question, false, Gtk::MESSAGE_QUESTION, Gtk::BUTTONS_CANCEL, true);
  dialog.set_title(_("Restore defaults"));
  dialog.add_button(_("Restore defaults"), Gtk::RESPONSE_ACCEPT);
  dialog.set_default_response(Gtk::RESPONSE_CANCEL);
  const auto response = dialog.run();
  dialog.hide();
  if (group)
    {
      group->remove_window(*parent);
    }

  if (response == Gtk::RESPONSE_ACCEPT)
    {
      workrave::ui::restore_timer_defaults(break_id);
    }
}

Gtk::Widget *
TimerPreferencePanel::create_prelude_panel()
{
  // Prelude frame
  HigCategoryPanel *hig = Gtk::manage(new HigCategoryPanel(_("Break prompting")));

  prelude_cb = Gtk::manage(new Gtk::CheckButton(_("Prompt before breaking")));
  hig->add_widget(*prelude_cb);

  Gtk::HBox *max_box = Gtk::manage(new Gtk::HBox());
  has_max_prelude_cb = Gtk::manage(new Gtk::CheckButton(std::string(_("Maximum number of prompts")) + ":"));
  max_prelude_spin = Gtk::manage(new Gtk::SpinButton(max_prelude_adjustment));
  max_box->pack_start(*has_max_prelude_cb, false, false, 0);
  max_box->pack_start(*max_prelude_spin, false, false, 0);
  hig->add_widget(*max_box);

  connector->connect(CoreConfig::break_max_preludes(break_id),
                     dc::wrap(prelude_cb),
                     sigc::mem_fun(*this, &TimerPreferencePanel::on_preludes_changed));

  connector->connect(CoreConfig::break_max_preludes(break_id),
                     dc::wrap(has_max_prelude_cb),
                     sigc::mem_fun(*this, &TimerPreferencePanel::on_preludes_changed),
                     dc::NO_CONFIG);

  connector->connect(CoreConfig::break_max_preludes(break_id),
                     dc::wrap(max_prelude_spin),
                     sigc::mem_fun(*this, &TimerPreferencePanel::on_preludes_changed),
                     dc::NO_CONFIG);
  return hig;
}

Gtk::Widget *
TimerPreferencePanel::create_options_panel()
{
  HigCategoryPanel *hig = Gtk::manage(new HigCategoryPanel(_("Options")));

  // Ignorable
  ignorable_cb = Gtk::manage(new Gtk::CheckButton(_("Show 'Postpone' button")));
  hig->add_widget(*ignorable_cb);

  // Skippable
  skippable_cb = Gtk::manage(new Gtk::CheckButton(_("Show 'Skip' button")));
  hig->add_widget(*skippable_cb);

  // Break specific options
  exercises_spin = nullptr;
  monitor_cb = nullptr;
  auto_natural_cb = nullptr;
  allow_shutdown_cb = nullptr;
  quiet_cb = nullptr;

  if (break_id == BREAK_ID_DAILY_LIMIT)
    {
      monitor_cb = Gtk::manage(new Gtk::CheckButton(_("Regard micro-breaks as activity")));
      hig->add_widget(*monitor_cb);

      connector->connect(CoreConfig::timer_daily_limit_use_micro_break_activity(), dc::wrap(monitor_cb));
    }

  if (break_id == BREAK_ID_REST_BREAK)
    {
      exercises_spin = Gtk::manage(new Gtk::SpinButton(exercises_adjustment));
      hig->add_label(std::string(_("Number of exercises")) + ":", *exercises_spin);
    }

  if (break_id == BREAK_ID_REST_BREAK)
    {
      auto_natural_cb = Gtk::manage(new Gtk::CheckButton(_("Start restbreak when screen is locked")));
      hig->add_widget(*auto_natural_cb);

      connector->connect(GUIConfig::break_auto_natural(break_id), dc::wrap(auto_natural_cb));

      allow_shutdown_cb = Gtk::manage(new Gtk::CheckButton(_("Enable shutting down the computer from the rest screen")));
      hig->add_widget(*allow_shutdown_cb);

      connector->connect(GUIConfig::break_enable_shutdown(break_id), dc::wrap(allow_shutdown_cb));
    }

  if (break_id == BREAK_ID_MICRO_BREAK)
    {
      quiet_cb = Gtk::manage(new Gtk::CheckButton(_("Break in quiet-mode")));
      hig->add_widget(*quiet_cb);

      connector->connect(CoreConfig::break_quiet_mode(break_id), dc::wrap(quiet_cb));
    }

  connector->connect(GUIConfig::break_ignorable(break_id), dc::wrap(ignorable_cb));

  connector->connect(GUIConfig::break_skippable(break_id), dc::wrap(skippable_cb));

  if (break_id == BREAK_ID_REST_BREAK)
    {
      connector->connect(GUIConfig::break_exercises(break_id), dc::wrap(exercises_spin));
    }

  return hig;
}

Gtk::Widget *
TimerPreferencePanel::create_timers_panel(Glib::RefPtr<Gtk::SizeGroup> hsize_group, Glib::RefPtr<Gtk::SizeGroup> vsize_group)
{
  HigCategoryPanel *hig = Gtk::manage(new HigCategoryPanel(_("Timers")));

  // Limit time
  limit_tim = Gtk::manage(new TimeEntry());
  Gtk::Label *limit_lab = hig->add_label(break_id == BREAK_ID_DAILY_LIMIT ? _("Time before end:") : std::string(_("Time between breaks")) + ":",
                                         *limit_tim);
  hsize_group->add_widget(*limit_lab);

  // Auto-reset time
  if (break_id != BREAK_ID_DAILY_LIMIT)
    {
      std::string auto_reset_txt = std::string(_("Break duration")) + ":";

      auto_reset_tim = Gtk::manage(new TimeEntry());

      Gtk::Label *auto_reset_lab = Gtk::manage(new Gtk::Label(auto_reset_txt));
      hsize_group->add_widget(*auto_reset_lab);
      hig->add_label(*auto_reset_lab, *auto_reset_tim);
    }
  else
    {
      auto_reset_tim = nullptr;
    }

  // Snooze time
  snooze_tim = Gtk::manage(new TimeEntry());
  Gtk::Label *snooze_lab = hig->add_label(std::string(_("Postpone time")) + ":", *snooze_tim);
  hsize_group->add_widget(*snooze_lab);

  vsize_group->add_widget(*hig);

  connector->connect(CoreConfig::timer_limit(break_id), dc::wrap(limit_tim));
  connector->connect(CoreConfig::timer_auto_reset(break_id), dc::wrap(auto_reset_tim));
  connector->connect(CoreConfig::timer_snooze(break_id), dc::wrap(snooze_tim));

  return hig;
}

void
TimerPreferencePanel::set_prelude_sensitivity()
{
  bool on = enabled_cb->get_active();
  bool has_preludes = prelude_cb->get_active();
  bool has_max = has_max_prelude_cb->get_active();
  has_max_prelude_cb->set_sensitive(has_preludes && on);
  max_prelude_spin->set_sensitive(has_preludes && has_max && on);
}

bool
TimerPreferencePanel::on_preludes_changed(const std::string &key, bool write)
{
  static bool inside = false;

  if (inside)
    return true;

  inside = true;

  if (write)
    {
      int mp;
      if (prelude_cb->get_active())
        {
          if (has_max_prelude_cb->get_active())
            {
              mp = (int)max_prelude_adjustment->get_value();
            }
          else
            {
              mp = -1;
            }
        }
      else
        {
          mp = 0;
        }
      CoreConfig::break_max_preludes(break_id).set(mp);
      set_prelude_sensitivity();
    }
  else
    {
      int value = CoreConfig::break_max_preludes(break_id)();
      if (value == -1)
        {
          prelude_cb->set_active(true);
          has_max_prelude_cb->set_active(false);
        }
      else if (value == 0)
        {
          prelude_cb->set_active(false);
          has_max_prelude_cb->set_active(false);
        }
      else
        {
          prelude_cb->set_active(true);
          has_max_prelude_cb->set_active(true);
          max_prelude_adjustment->set_value(value);
        }

      set_prelude_sensitivity();
    }

  inside = false;
  return true;
}

void
TimerPreferencePanel::on_enabled_toggled()
{
  enable_buttons();
  set_prelude_sensitivity();
}

//! Enable widgets
void
TimerPreferencePanel::enable_buttons()
{
  bool on = enabled_cb->get_active();

  ignorable_cb->set_sensitive(on);
  skippable_cb->set_sensitive(on);

  if (monitor_cb != nullptr)
    {
      monitor_cb->set_sensitive(on);
    }

  prelude_cb->set_sensitive(on);
  has_max_prelude_cb->set_sensitive(on);
  limit_tim->set_sensitive(on);

  if (auto_reset_tim != nullptr)
    {
      auto_reset_tim->set_sensitive(on);
    }

  snooze_tim->set_sensitive(on);

  if (exercises_spin != nullptr)
    {
      exercises_spin->set_sensitive(on);
    }

  if (auto_natural_cb != nullptr)
    {
      auto_natural_cb->set_sensitive(on);
    }
  if (allow_shutdown_cb != nullptr)
    {
      allow_shutdown_cb->set_sensitive(on);
    }
  if (quiet_cb != nullptr)
    {
      quiet_cb->set_sensitive(on);
    }
  // max_prelude_spin->set_sensitive(on);
}
