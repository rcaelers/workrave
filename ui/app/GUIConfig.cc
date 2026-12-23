// Copyright (C) 2007 - 2013 Rob Caelers & Raymond Penners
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

#include "ui/GUIConfig.hh"

#include "config/IConfigurator.hh"
#include "config/SettingCache.hh"
#include "core/CoreConfig.hh"

using namespace workrave::config;

const std::string GUIConfig::CFG_KEY_BREAK_IGNORABLE = "gui/breaks/%b/ignorable_break";
const std::string GUIConfig::CFG_KEY_BREAK_SKIPPABLE = "gui/breaks/%b/skippable_break";
const std::string GUIConfig::CFG_KEY_BREAK_ENABLE_SHUTDOWN = "gui/breaks/%b/enable_shutdown";
const std::string GUIConfig::CFG_KEY_PREFERRED_LOCK_METHOD = "gui/preferred_lock_method";
const std::string GUIConfig::CFG_KEY_PREFERRED_SLEEP_OPERATION = "gui/preferred_sleep_operation";
const std::string GUIConfig::CFG_KEY_CUSTOM_LOCK_COMMAND = "gui/custom_lock_command";
const std::string GUIConfig::CFG_KEY_BREAK_EXERCISES = "gui/breaks/%b/exercises";
const std::string GUIConfig::CFG_KEY_BREAK_AUTO_NATURAL = "gui/breaks/%b/auto_natural";
const std::string GUIConfig::CFG_KEY_BLOCK_MODE = "gui/breaks/block_mode";
const std::string GUIConfig::CFG_KEY_FOCUS_MODE = "gui/breaks/focus_mode";
const std::string GUIConfig::CFG_KEY_FOLLOW_FOCUS_ASSIST_ENABLED = "gui/breaks/follow_focus_assist_enabled";
const std::string GUIConfig::CFG_KEY_LOCALE = "gui/locale";
const std::string GUIConfig::CFG_KEY_TRAYICON_ENABLED = "gui/trayicon_enabled";
const std::string GUIConfig::CFG_KEY_CLOSEWARN_ENABLED = "gui/closewarn_enabled";
const std::string GUIConfig::CFG_KEY_AUTOSTART = "gui/autostart";
const std::string GUIConfig::CFG_KEY_ICONTHEME = "gui/icontheme";
const std::string GUIConfig::CFG_KEY_LIGHT_DARK_MODE = "gui/light_dark_mode";
#if defined(PLATFORM_OS_WINDOWS)
const std::string GUIConfig::CFG_KEY_THEME_NAME = "gui/theme_name";
const std::string GUIConfig::CFG_KEY_THEME_DARK = "gui/theme_dark";
#endif
#if defined(PLATFORM_OS_UNIX)
const std::string GUIConfig::CFG_KEY_FORCE_X11 = "gui/force_x11";
const std::string GUIConfig::CFG_KEY_USE_GNOME_SHELL_PRELUDES = "gui/use_gnome_shell_preludes";
#endif
const std::string GUIConfig::CFG_KEY_SANCTUARY_UI_ENABLED = "gui/sanctuary_ui_enabled";
const std::string GUIConfig::CFG_KEY_DISPLAY_STYLE = "gui/display_style";
const std::string GUIConfig::CFG_KEY_MAIN_WINDOW = "gui/main_window";
const std::string GUIConfig::CFG_KEY_MAIN_WINDOW_ALWAYS_ON_TOP = "gui/main_window/always_on_top";
const std::string GUIConfig::CFG_KEY_MAIN_WINDOW_HIDE_FROM_TASKBAR = "gui/main_window/hide_from_taskbar";
const std::string GUIConfig::CFG_KEY_MAIN_WINDOW_HIDE_TITLE_BAR = "gui/main_window/hide_title_bar";
const std::string GUIConfig::CFG_KEY_MAIN_WINDOW_START_IN_TRAY = "gui/main_window/start_in_tray";
const std::string GUIConfig::CFG_KEY_MAIN_WINDOW_X = "gui/main_window/x";
const std::string GUIConfig::CFG_KEY_MAIN_WINDOW_Y = "gui/main_window/y";
const std::string GUIConfig::CFG_KEY_MAIN_WINDOW_HEAD = "gui/main_window/head";

const std::string GUIConfig::CFG_KEY_APPLET_FALLBACK_ENABLED = "gui/applet/fallback_enabled";
const std::string GUIConfig::CFG_KEY_APPLET_ICON_ENABLED = "gui/applet/icon_enabled";

const std::string GUIConfig::CFG_KEY_TIMERBOX = "gui/";
const std::string GUIConfig::CFG_KEY_TIMERBOX_CYCLE_TIME = "/cycle_time";
const std::string GUIConfig::CFG_KEY_TIMERBOX_ENABLED = "/enabled";
const std::string GUIConfig::CFG_KEY_TIMERBOX_POSITION = "/position";
const std::string GUIConfig::CFG_KEY_TIMERBOX_FLAGS = "/flags";
const std::string GUIConfig::CFG_KEY_TIMERBOX_IMMINENT = "/imminent";

void
GUIConfig::init(std::shared_ptr<workrave::config::IConfigurator> config)
{
  GUIConfig::config = config;

  for (int i = 0; i < workrave::BREAK_ID_SIZEOF; i++)
    {
      const auto id = static_cast<workrave::BreakId>(i);
      // Older versions used one setting for both Postpone and Skip.
      if (config->has_user_value(break_ignorable(id).key()))
        {
          config->set_value(break_skippable(id).key(), break_ignorable(id)(), CONFIG_FLAG_INITIAL);
        }
      break_ignorable(id).initialize_default();
      break_skippable(id).initialize_default();
      break_exercises(id).initialize_default();
      break_auto_natural(id).initialize_default();
      break_enable_shutdown(id).initialize_default();
    }

  block_mode().initialize_default();
  focus_mode().initialize_default();
  trayicon_enabled().initialize_default();
  closewarn_enabled().initialize_default();
  autostart_enabled().initialize_default();
  locale().initialize_default();
  sanctuary_ui_enabled().initialize_default();
  display_style().initialize_default();

#if defined(PLATFORM_OS_WINDOWS)
  bool dark = false;
  config->get_value_with_default(CFG_KEY_THEME_DARK, dark, false);
  config->set_value(CFG_KEY_LIGHT_DARK_MODE, dark ? 1 : 0, CONFIG_FLAG_INITIAL);
#endif
}

void
GUIConfig::restore_break_defaults(workrave::BreakId id)
{
  break_ignorable(id).restore_default();
  break_skippable(id).restore_default();
  if (id == workrave::BREAK_ID_REST_BREAK)
    {
      break_exercises(id).restore_default();
      break_auto_natural(id).restore_default();
    }
}

std::string
GUIConfig::expand(const std::string &key, workrave::BreakId id)
{
  std::string str = key;
  std::string::size_type pos = 0;
  std::string name = CoreConfig::get_break_name(id);

  while ((pos = str.find("%b", pos)) != std::string::npos)
    {
      str.replace(pos, 2, name);
      pos++;
    }

  return str;
}

auto
GUIConfig::break_auto_natural(workrave::BreakId break_id) -> Setting<bool> &
{
  return SettingCache::get<bool>(config, expand(CFG_KEY_BREAK_AUTO_NATURAL, break_id), false);
}

auto
GUIConfig::break_ignorable(workrave::BreakId break_id) -> Setting<bool> &
{
  return SettingCache::get<bool>(config, expand(CFG_KEY_BREAK_IGNORABLE, break_id), true);
}

auto
GUIConfig::break_skippable(workrave::BreakId break_id) -> Setting<bool> &
{
  return SettingCache::get<bool>(config, expand(CFG_KEY_BREAK_SKIPPABLE, break_id), true);
}

auto
GUIConfig::break_enable_shutdown(workrave::BreakId break_id) -> Setting<bool> &
{
  return SettingCache::get<bool>(config, expand(CFG_KEY_BREAK_ENABLE_SHUTDOWN, break_id), true);
}

auto
GUIConfig::preferred_lock_method() -> Setting<std::string> &
{
  return SettingCache::get<std::string>(config, CFG_KEY_PREFERRED_LOCK_METHOD, std::string{});
}

auto
GUIConfig::preferred_sleep_operation() -> Setting<std::string> &
{
  return SettingCache::get<std::string>(config, CFG_KEY_PREFERRED_SLEEP_OPERATION, std::string{"suspend"});
}

auto
GUIConfig::custom_lock_command() -> Setting<std::string> &
{
  return SettingCache::get<std::string>(config, CFG_KEY_CUSTOM_LOCK_COMMAND, std::string{});
}

auto
GUIConfig::break_exercises(workrave::BreakId break_id) -> Setting<int> &
{
  const int count = break_id == workrave::BREAK_ID_REST_BREAK ? 3 : 0;
  return SettingCache::get<int>(config, expand(CFG_KEY_BREAK_EXERCISES, break_id), count);
}

auto
GUIConfig::block_mode() -> Setting<int, BlockMode> &
{
  return SettingCache::get<int, BlockMode>(config, CFG_KEY_BLOCK_MODE, BlockMode::Input);
}

auto
GUIConfig::follow_focus_assist_enabled() -> Setting<bool> &
{
  return SettingCache::get<bool>(config, CFG_KEY_FOLLOW_FOCUS_ASSIST_ENABLED, false);
}

auto
GUIConfig::focus_mode() -> Setting<int, FocusMode> &
{
  return SettingCache::get<int, FocusMode>(config, CFG_KEY_FOCUS_MODE, FocusMode::Suspended);
}

auto
GUIConfig::locale() -> Setting<std::string> &
{
  return SettingCache::get<std::string>(config, CFG_KEY_LOCALE, std::string());
}

auto
GUIConfig::trayicon_enabled() -> Setting<bool> &
{
  return SettingCache::get<bool>(config, CFG_KEY_TRAYICON_ENABLED, true);
}

auto
GUIConfig::closewarn_enabled() -> Setting<bool> &
{
  return SettingCache::get<bool>(config, CFG_KEY_CLOSEWARN_ENABLED, true);
}

auto
GUIConfig::autostart_enabled() -> Setting<bool> &
{
  return SettingCache::get<bool>(config, CFG_KEY_AUTOSTART, true);
}

auto
GUIConfig::icon_theme() -> Setting<std::string> &
{
  return SettingCache::get<std::string>(config, CFG_KEY_ICONTHEME, std::string());
}

auto
GUIConfig::light_dark_mode() -> workrave::config::Setting<int, LightDarkTheme> &
{
  return SettingCache::get<int, LightDarkTheme>(config, CFG_KEY_LIGHT_DARK_MODE, LightDarkTheme::Auto);
}

#if defined(PLATFORM_OS_WINDOWS)
auto
GUIConfig::theme_name() -> workrave::config::Setting<std::string> &
{
  return SettingCache::get<std::string>(config, CFG_KEY_THEME_NAME, std::string());
}

auto
GUIConfig::taskbar_position() -> Setting<int> &
{
  return SettingCache::get<int>(config, "gui/applet/taskbar_position", 0);
}

auto
GUIConfig::taskbar_offset() -> Setting<double> &
{
  return SettingCache::get<double>(config, "gui/applet/taskbar_offset", 50.0);
}
#endif

#if defined(PLATFORM_OS_UNIX)
auto
GUIConfig::force_x11() -> workrave::config::Setting<bool> &
{
  return SettingCache::get<bool>(config, CFG_KEY_FORCE_X11, true);
}

auto
GUIConfig::use_gnome_shell_preludes() -> workrave::config::Setting<bool> &
{
  return SettingCache::get<bool>(config, CFG_KEY_USE_GNOME_SHELL_PRELUDES, true);
}
#endif

auto
GUIConfig::key_main_window() -> workrave::config::SettingGroup &
{
  return SettingCache::group(config, CFG_KEY_MAIN_WINDOW);
}

auto
GUIConfig::sanctuary_ui_enabled() -> Setting<bool> &
{
  return SettingCache::get<bool>(config, CFG_KEY_SANCTUARY_UI_ENABLED, false);
}

auto
GUIConfig::display_style() -> Setting<int, DisplayStyle> &
{
  return SettingCache::get<int, DisplayStyle>(config, CFG_KEY_DISPLAY_STYLE, DisplayStyle::Rings);
}

auto
GUIConfig::main_window_always_on_top() -> Setting<bool> &
{
  return SettingCache::get<bool>(config, CFG_KEY_MAIN_WINDOW_ALWAYS_ON_TOP, false);
}

auto
GUIConfig::main_window_hide_from_taskbar() -> Setting<bool> &
{
  return SettingCache::get<bool>(config, CFG_KEY_MAIN_WINDOW_HIDE_FROM_TASKBAR, true);
}

auto
GUIConfig::main_window_hide_title_bar() -> Setting<bool> &
{
  return SettingCache::get<bool>(config, CFG_KEY_MAIN_WINDOW_HIDE_TITLE_BAR, false);
}

auto
GUIConfig::main_window_start_in_tray() -> Setting<bool> &
{
  return SettingCache::get<bool>(config, CFG_KEY_MAIN_WINDOW_START_IN_TRAY, false);
}

auto
GUIConfig::main_window_x() -> Setting<int> &
{
  return SettingCache::get<int>(config, CFG_KEY_MAIN_WINDOW_X, 256);
}

auto
GUIConfig::main_window_y() -> Setting<int> &
{
  return SettingCache::get<int>(config, CFG_KEY_MAIN_WINDOW_Y, 256);
}

auto
GUIConfig::main_window_head() -> Setting<int> &
{
  return SettingCache::get<int>(config, CFG_KEY_MAIN_WINDOW_HEAD, 0);
}

auto
GUIConfig::key_timerbox(const std::string &box) -> workrave::config::SettingGroup &
{
  return SettingCache::group(config, CFG_KEY_TIMERBOX + box);
}

auto
GUIConfig::timerbox_cycle_time(const std::string &box) -> Setting<int> &
{
  return SettingCache::get<int>(config, CFG_KEY_TIMERBOX + box + CFG_KEY_TIMERBOX_CYCLE_TIME, 10);
}

auto
GUIConfig::timerbox_slot(const std::string &box, workrave::BreakId break_id) -> Setting<int> &
{
  return SettingCache::get<int>(config,
                                CFG_KEY_TIMERBOX + box + "/" + CoreConfig::get_break_name(break_id) + CFG_KEY_TIMERBOX_POSITION,
                                (box == "applet" ? 0 : break_id));
}

auto
GUIConfig::timerbox_flags(const std::string &box, workrave::BreakId break_id) -> Setting<int> &
{
  return SettingCache::get<int>(config, CFG_KEY_TIMERBOX + box + "/" + CoreConfig::get_break_name(break_id) + CFG_KEY_TIMERBOX_FLAGS, 0);
}

auto
GUIConfig::timerbox_imminent(const std::string &box, workrave::BreakId break_id) -> Setting<int> &
{
  return SettingCache::get<int>(config, CFG_KEY_TIMERBOX + box + "/" + CoreConfig::get_break_name(break_id) + CFG_KEY_TIMERBOX_IMMINENT, 30);
}

auto
GUIConfig::timerbox_enabled(const std::string &box) -> Setting<bool> &
{
  return SettingCache::get<bool>(config, CFG_KEY_TIMERBOX + box + CFG_KEY_TIMERBOX_ENABLED, true);
}

auto
GUIConfig::applet_fallback_enabled() -> Setting<bool> &
{
  return SettingCache::get<bool>(config, CFG_KEY_APPLET_FALLBACK_ENABLED, false);
}

auto
GUIConfig::applet_icon_enabled() -> Setting<bool> &
{
  return SettingCache::get<bool>(config, CFG_KEY_APPLET_ICON_ENABLED, true);
}
