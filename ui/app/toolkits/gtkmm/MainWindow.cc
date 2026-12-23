// Copyright (C) 2001 - 2013 Rob Caelers & Raymond Penners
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

#if defined(PLATFORM_OS_WINDOWS)
#  include <gdk/gdkwin32.h>
#  include <shellapi.h>
#  undef ERROR
#  undef IN
#  undef OUT
#  undef WINDING
#endif

#include "debug.hh"

#include "MainWindow.hh"

#include <list>
#include <gtkmm.h>

#include "TimerBoxGtkView.hh"
#include "ui/TimerBoxControl.hh"
#include "ui/GUIConfig.hh"
#include "utils/Platform.hh"
#include "GtkUtil.hh"

#include "IToolkitPrivate.hh"
#include "ToolkitMenu.hh"
#include "commonui/MenuDefs.hh"

using namespace std;

MainWindow::MainWindow(std::shared_ptr<IApplicationContext> app)
  : app(app)
{
  init();
}

MainWindow::~MainWindow()
{
  TRACE_ENTRY();
  delete timer_box_control;

#if defined(PLATFORM_OS_UNIX)
  delete leader;
#endif
}

void
MainWindow::open_window()
{
  TRACE_ENTRY();
  // Head count is 0, when monitor is powered off due to sleeping on Sway.
  if (timer_box_view->get_visible_count() > 0 && app->get_toolkit()->get_head_count() > 0)
    {
      stick();
      show_all();
      deiconify();

      set_position(Gtk::WIN_POS_NONE);
      set_gravity(Gdk::GRAVITY_NORTH_WEST);

      move_to_start_position();

      GUIConfig::timerbox_enabled("main_window").set(true);

      bool always_on_top = GUIConfig::main_window_always_on_top()();
      GtkUtil::set_always_on_top(this, always_on_top);

      if (always_on_top)
        {
          raise();
        }
    }
}

void
MainWindow::close_window()
{
  TRACE_ENTRY();
  if (can_close)
    {
      TRACE_MSG("hide");
      hide();
    }
  else
    {
      TRACE_MSG("iconify");
      iconify();
    }

  GUIConfig::timerbox_enabled("main_window").set(false);
}

void
MainWindow::set_can_close(bool can_close)
{
  TRACE_ENTRY_PAR(can_close);
  this->can_close = can_close;

  TRACE_VAR("enabled", enabled);
  TRACE_VAR("visible", is_visible());

  if (!can_close && !is_visible())
    {
      open_window();
    }
}

void
MainWindow::update()
{
  timer_box_control->update();
}

void
MainWindow::init()
{
  TRACE_ENTRY();

  set_border_width(2);
  set_resizable(false);
  set_gravity(Gdk::GRAVITY_NORTH_WEST);
  set_position(Gtk::WIN_POS_NONE);
  set_title("Workrave");

#if GLIBMM_CHECK_VERSION(2, 68, 0)
  std::vector<Glib::RefPtr<Gdk::Pixbuf>> icons;
#else
  std::list<Glib::RefPtr<Gdk::Pixbuf>> icons;
#endif

  const char *icon_files[] = {
#if !defined(PLATFORM_OS_WINDOWS)
    // This causes a crash on windows
    "scalable" G_DIR_SEPARATOR_S "apps" G_DIR_SEPARATOR_S "workrave.svg",
    "16x16" G_DIR_SEPARATOR_S "apps" G_DIR_SEPARATOR_S "workrave.png",
    "24x24" G_DIR_SEPARATOR_S "apps" G_DIR_SEPARATOR_S "workrave.png",
    "32x32" G_DIR_SEPARATOR_S "apps" G_DIR_SEPARATOR_S "workrave.png",
    "48x48" G_DIR_SEPARATOR_S "apps" G_DIR_SEPARATOR_S "workrave.png",
    "64x64" G_DIR_SEPARATOR_S "apps" G_DIR_SEPARATOR_S "workrave.png",
    "96x96" G_DIR_SEPARATOR_S "apps" G_DIR_SEPARATOR_S "workrave.png",
    "128x128" G_DIR_SEPARATOR_S "apps" G_DIR_SEPARATOR_S "workrave.png",
#else
    "16x16" G_DIR_SEPARATOR_S "workrave.png",
    "24x24" G_DIR_SEPARATOR_S "workrave.png",
    "32x32" G_DIR_SEPARATOR_S "workrave.png",
    "48x48" G_DIR_SEPARATOR_S "workrave.png",
    "64x64" G_DIR_SEPARATOR_S "workrave.png",
    "96x96" G_DIR_SEPARATOR_S "workrave.png",
    "128x128" G_DIR_SEPARATOR_S "workrave.png",
#endif
  };

  for (auto &icon_file: icon_files)
    {
      Glib::RefPtr<Gdk::Pixbuf> pixbuf = GtkUtil::create_pixbuf(icon_file);
      if (pixbuf)
        {
          icons.push_back(pixbuf);
        }
    }

#if GLIBMM_CHECK_VERSION(2, 68, 0)
  Gtk::Window::set_default_icon_list(icons);
#else
  Glib::ListHandle<Glib::RefPtr<Gdk::Pixbuf>> icon_list(icons);
  Gtk::Window::set_default_icon_list(icon_list);
#endif
  // Gtk::Window::set_default_icon_name("workrave");

  timer_box_view = Gtk::manage(new TimerBoxGtkView(app->get_core()));
  timer_box_control = new TimerBoxControl(app->get_core(), "main_window", timer_box_view);
  timer_box_view->set_geometry(ORIENTATION_HORIZONTAL, -1);
  timer_box_control->update();

  auto *eventbox = Gtk::manage(new Gtk::EventBox);
  eventbox->set_visible_window(false);
  eventbox->set_events(eventbox->get_events() | Gdk::BUTTON_PRESS_MASK);
  eventbox->signal_button_press_event().connect(sigc::mem_fun(*this, &MainWindow::on_timer_view_button_press_event), false);
  eventbox->add(*timer_box_view);
  add(*eventbox);

  GUIConfig::main_window_hide_from_taskbar().attach(this, [this](bool hidden) { on_hide_from_taskbar_changed(hidden); });

  GUIConfig::main_window_hide_title_bar().attach(this, [this](bool hidden) { on_hide_title_bar_changed(hidden); });

#if defined(PLATFORM_OS_UNIX)
  // HACK. this sets a different group leader in the WM_HINTS....
  // Without this hack, metacity makes ALL windows on-top.
  leader = new Gtk::Window(Gtk::WINDOW_POPUP);
  gtk_widget_realize(GTK_WIDGET(leader->gobj()));
  Glib::RefPtr<Gdk::Window> leader_window = leader->get_window();
  get_window()->set_group(leader_window);
#endif

  menu = std::make_shared<ToolkitMenu>(app->get_menu_model(),
                                       [](menus::Node::Ptr menu) { return menu->get_id() != MenuId::OPEN; });
  menu->get_menu()->attach_to_widget(*this);
  insert_action_group("app", menu->get_action_group());

  signal_configure_event().connect(
    [this](GdkEventConfigure *event) {
      locate_window(event);
      return false;
    },
    false);

  GUIConfig::key_timerbox("main_window").connect(this, [this]() { on_enabled_changed(); });

  enabled = GUIConfig::timerbox_enabled("main_window")();
  if (enabled)
    {
      open_window();
    }

  GUIConfig::main_window_always_on_top().attach(this, [&](bool enabled) { GtkUtil::set_always_on_top(this, enabled); });
}

void
MainWindow::on_hide_title_bar_changed(bool hidden)
{
#if defined(PLATFORM_OS_WINDOWS)
  // GTK 3 keeps using a layered window after removing the frame. Recreate
  // the native window so GDK and Windows agree on how to paint the caption.
  const bool visible = get_visible();
  RECT frame{};
  bool keep_position = false;
  if (get_realized())
    {
      if (visible)
        {
          HWND hwnd = GtkUtil::get_hwnd(*this, "MainWindow::on_hide_title_bar_changed");
          keep_position = hwnd && !IsIconic(hwnd) && GetWindowRect(hwnd, &frame);
          hide();
        }
      unrealize();
    }
#endif

  set_decorated(!hidden);
  realize_if_needed();
  if (!hidden)
    {
      get_window()->set_decorations(Gdk::DECOR_BORDER | Gdk::DECOR_TITLE | Gdk::DECOR_MENU);
    }

#if defined(PLATFORM_OS_WINDOWS)
  HWND hwnd = GtkUtil::get_hwnd(*this, "MainWindow::on_hide_title_bar_changed");
  if (hwnd && !hidden)
    {
      SetWindowLong(hwnd, GWL_STYLE, GetWindowLong(hwnd, GWL_STYLE) & ~(WS_MINIMIZEBOX | WS_MAXIMIZEBOX));
    }
  if (visible)
    {
      const bool focus_on_map = get_focus_on_map();
      set_focus_on_map(false);
      show();
      set_focus_on_map(focus_on_map);
      if (hwnd && keep_position)
        {
          SetWindowPos(hwnd, nullptr, frame.left, frame.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
      GtkUtil::set_always_on_top(this, GUIConfig::main_window_always_on_top()());
    }
#endif
}

void
MainWindow::on_hide_from_taskbar_changed(bool hidden)
{
  if (get_skip_taskbar_hint() == hidden)
    {
      return;
    }

  // Remap after changing the hints so window managers refresh the taskbar.
  const bool visible = get_visible();
#if defined(PLATFORM_OS_WINDOWS)
  int x = 0;
  int y = 0;
  if (visible)
    {
      get_position(x, y);
    }
#endif
  if (visible)
    {
      hide();
    }
#if defined(PLATFORM_OS_WINDOWS)
  set_type_hint(hidden ? Gdk::WINDOW_TYPE_HINT_UTILITY : Gdk::WINDOW_TYPE_HINT_NORMAL);
#endif

  set_skip_taskbar_hint(hidden);
  set_skip_pager_hint(hidden);

  if (visible)
    {
      const bool focus_on_map = get_focus_on_map();
      set_focus_on_map(false);
      show();
#if defined(PLATFORM_OS_WINDOWS)
      move(x, y);
      GtkUtil::set_always_on_top(this, GUIConfig::main_window_always_on_top()());
#endif
      set_focus_on_map(focus_on_map);
    }
}

void
MainWindow::on_enabled_changed()
{
  TRACE_ENTRY();
  bool new_enabled = GUIConfig::timerbox_enabled("main_window")();
  TRACE_MSG("enabled changed from {} to {}", enabled, new_enabled);

  if (enabled != new_enabled)
    {
      enabled = new_enabled;
      if (enabled)
        {
          open_window();
        }
      else
        {
          close_window();
        }
    }
}

bool
MainWindow::on_delete_event(GdkEventAny * /*any_event*/)
{
  TRACE_ENTRY();
  if (can_close)
    {
      close_window();
    }
  closed_signal();
  return true;
}

bool
MainWindow::on_timer_view_button_press_event(GdkEventButton *event)
{
  TRACE_ENTRY();

  if (event->type != GDK_BUTTON_PRESS)
    {
      return false;
    }

  auto *gdk_event = reinterpret_cast<GdkEvent *>(event);
  if (gdk_event_triggers_context_menu(gdk_event))
    {
      bool taking = app->get_core()->is_taking();
      if (!taking || (GUIConfig::block_mode()() != BlockMode::All && GUIConfig::block_mode()() != BlockMode::Input))
        {
          // Workaround for https://gitlab.gnome.org/GNOME/gtk/-/issues/5238
          app->get_menu_model()->update();

          menu->get_menu()->popup_at_pointer(gdk_event);
          return true;
        }
    }
  else if (event->button == GDK_BUTTON_PRIMARY)
    {
      // Leave the clickable rest-break icon to its button handler.
      auto *target = gtk_get_event_widget(gdk_event);
      if (target != nullptr && gtk_widget_get_ancestor(target, GTK_TYPE_BUTTON) == nullptr)
        {
          begin_move_drag(event->button, static_cast<int>(event->x_root), static_cast<int>(event->y_root), event->time);
          return true;
        }
    }

  return false;
}

void
MainWindow::move_to_start_position()
{
  TRACE_ENTRY();
  if (!workrave::utils::Platform::can_position_windows())
    {
      return;
    }

  int x = GUIConfig::main_window_x()();
  int y = GUIConfig::main_window_y()();
  int head = GUIConfig::main_window_head()();

  if (head >= app->get_toolkit()->get_head_count())
    {
      head = 0;
    }
  convert_monitor_to_display(x, y, head);

  TRACE_MSG("moving to {} {}", x, y);
  move(x, y);
}

void
MainWindow::locate_window(GdkEventConfigure *event)
{
  TRACE_ENTRY();
  (void)event;
  if (!workrave::utils::Platform::can_position_windows())
    {
      return;
    }

  Glib::RefPtr<Gdk::Window> window = get_window();
  if ((window->get_state() & (Gdk::WINDOW_STATE_ICONIFIED | Gdk::WINDOW_STATE_WITHDRAWN)) != 0)
    {
      return;
    }

  int x = 0;
  int y = 0;
  get_position(x, y);

  int width = 0;
  int height = 0;
  get_size(width, height);

  TRACE_MSG("main window = ({} {}) x ({} {})", x, y, width, height);

  int head = convert_display_to_monitor(x, y);
  TRACE_MSG("main window head = ({}, {}) {}", x, y, head);

  GUIConfig::main_window_x().set(x);
  GUIConfig::main_window_y().set(y);
  GUIConfig::main_window_head().set(head);
}

int
MainWindow::convert_display_to_monitor(int &x, int &y)
{
  auto toolkit_priv = std::dynamic_pointer_cast<IToolkitPrivate>(app->get_toolkit());

  for (int i = 0; i < app->get_toolkit()->get_head_count(); i++)
    {
      auto optional_head = toolkit_priv->get_head_info(i);
      if (!optional_head)
        {
          continue;
        }
      HeadInfo head = *optional_head;

      int left = head.get_x();
      int top = head.get_y();
      int width = head.get_width();
      int height = head.get_height();

      if (x >= left && y >= top && x < left + width && y < top + height)
        {
          x -= left;
          y -= top;

          if (x >= width / 2)
            {
              x -= width;
            }
          if (y >= height / 2)
            {
              y -= height;
            }
          return i;
        }
    }

  x = y = 100;
  return 0;
}

void
MainWindow::convert_monitor_to_display(int &x, int &y, int head)
{
  auto toolkit_priv = std::dynamic_pointer_cast<IToolkitPrivate>(app->get_toolkit());
  auto optional_head = toolkit_priv->get_head_info(head);
  if (!optional_head)
    {
      return;
    }
  HeadInfo h = *optional_head;

  if (x < 0)
    {
      x += h.get_width();
    }

  if (y < 0)
    {
      y += h.get_height();
    }

  x += h.get_x();
  y += h.get_y();

  Gdk::Rectangle workarea = h.geometry;
  if (auto monitor = h.get_monitor())
    {
      monitor->get_workarea(workarea);
    }

  int width = 0;
  int height = 0;
  get_size(width, height);
  if (auto window = get_window())
    {
      Gdk::Rectangle frame;
      window->get_frame_extents(frame);
      width = std::max(width, frame.get_width());
      height = std::max(height, frame.get_height());
    }

  // Clamp the entire decorated window, not just its top-left corner. Saved
  // offsets such as -1 otherwise leave the window beyond the screen edge.
  x = std::clamp(x, workarea.get_x(), workarea.get_x() + std::max(0, workarea.get_width() - width));
  y = std::clamp(y, workarea.get_y(), workarea.get_y() + std::max(0, workarea.get_height() - height));
}

MainWindow::closed_signal_t &
MainWindow::signal_closed()
{
  return closed_signal;
}

void
MainWindow::refresh()
{
  timer_box_control->refresh();
}
