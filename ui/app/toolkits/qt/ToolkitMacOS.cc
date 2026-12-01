// Copyright (C) 2021 Rob Caelers <robc@krandor.nl>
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

#import <AppKit/AppKit.h>

#include "ToolkitMacOS.hh"
#include "commonui/MenuDefs.hh"
#include "MacOSDesktopWindow.hh"
#include "ui/GUIConfig.hh"
#include "ui/macos/MacOSLocker.hh" // TODO: check if we need both

#include <QEvent>
#include <QMenuBar>

using namespace workrave;

#include <QEvent>
#include <QTimer>
#include <QWindow>

// Re-asserts the NSWindow's opaque/background state to match the QWidget's
// Qt::WA_TranslucentBackground attribute. Needed because Qt only decides an
// NSWindow's opacity when the platform window is (re)created, and on macOS a
// window that was ever created translucent can keep rendering with a black
// background even after WA_TranslucentBackground is cleared and the window
// is destroyed/recreated — forcing it here every time is more reliable than
// depending on Qt's own bookkeeping surviving that transition.
static void
configure_native_window(QWindow *qwindow, bool translucent, bool floating)
{
  if (qwindow == nullptr)
    {
      return;
    }
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
  auto *view = (__bridge NSView *)(reinterpret_cast<void *>(qwindow->winId()));
  if (view == nil)
    {
      return;
    }
  NSWindow *nswindow = [view window];
  if (nswindow == nil)
    {
      return;
    }

  [nswindow setOpaque:!translucent];
  [nswindow setBackgroundColor:translucent ? [NSColor clearColor] : [NSColor windowBackgroundColor]];

  if (floating)
    {
      [nswindow setCollectionBehavior:NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorStationary
                                      | NSWindowCollectionBehaviorIgnoresCycle];
      [nswindow setHidesOnDeactivate:NO];
    }
}

int
MacOSMenuStyle::pixelMetric(PixelMetric metric, const QStyleOption *opt, const QWidget *w) const
{
  if (metric == PM_MenuVMargin)
    {
      return QProxyStyle::pixelMetric(metric, opt, w) + 2;
    }
  return QProxyStyle::pixelMetric(metric, opt, w);
}

ToolkitMacOS::ToolkitMacOS(int &argc, char **argv)
  : Toolkit(argc, argv)
{
  QApplication::setStyle(new MacOSMenuStyle(QStringLiteral("macos")));
  locker = std::make_shared<MacOSLocker>();
}

void
ToolkitMacOS::init(std::shared_ptr<IApplicationContext> app)
{
  Toolkit::init(app);

  // LSUIElement in Info.plist already starts us as an agent app; enforce it
  // here too so the behavior does not depend on the bundle plist.
  update_dock_visibility();

  main_window->installEventFilter(this);

  dock_tile = std::make_unique<MacDockTile>(app);
  dock_timer = new QTimer(this);
  connect(dock_timer, &QTimer::timeout, this, [this]() { dock_tile->tick(); });
  dock_timer->start(1000);

  dock_menu = std::make_shared<ToolkitMenu>(app->get_menu_model(),
                                            [](menus::Node::Ptr menu) { return menu->get_id() != MenuId::OPEN; });
  dock_menu->get_menu()->setAsDockMenu();

  // Native macOS menu bar.  QMenuBar with nullptr parent becomes the global
  // system menu bar on macOS.  Qt automatically promotes actions whose text
  // matches "About", "Preferences", or "Quit" into the "Workrave" app menu
  // at the top-left, so they appear there without any extra work.
  menu_bar = new QMenuBar(nullptr);
  menu_bar_menu = std::make_shared<ToolkitMenu>(app->get_menu_model());
  menu_bar_menu->get_menu()->setTitle(QObject::tr("Workrave"));
  menu_bar->addMenu(menu_bar_menu->get_menu());
}

auto
ToolkitMacOS::get_locker() -> std::shared_ptr<Locker>
{
  return locker;
}

auto
ToolkitMacOS::get_desktop_image() -> QPixmap
{
  return MacOSDesktopWindow::get_desktop_image();
}

bool
ToolkitMacOS::event(QEvent *e)
{
  if (e->type() == QEvent::ApplicationActivate)
    {
      // Opening a tray menu item (Preferences, Statistics, ...) activates the
      // app; only auto-show the main window if the user has "Show status
      // window" enabled, otherwise the window pops up against that setting.
      if (GUIConfig::timerbox_enabled("main_window")())
        {
          show_window(IToolkit::WindowType::Main);
        }
    }
  return Toolkit::event(e);
}

bool
ToolkitMacOS::eventFilter(QObject *obj, QEvent *event)
{
  if (obj == main_window && event->type() == QEvent::WinIdChange)
    {
      bool floating = main_window->windowFlags().testFlag(Qt::FramelessWindowHint) || main_window->windowType() == Qt::Tool;
      configure_native_window(main_window->windowHandle(), main_window->testAttribute(Qt::WA_TranslucentBackground), floating);
    }
  else if (obj == debug_dialog && (event->type() == QEvent::Show || event->type() == QEvent::Hide))
    {
      update_dock_visibility();
    }
  return Toolkit::eventFilter(obj, event);
}

void
ToolkitMacOS::show_about()
{
  Toolkit::show_about();
  if (about_dialog)
    {
      connect(about_dialog.get(), &QmlAboutDialog::signal_visibility_changed, this, &ToolkitMacOS::on_dock_dialog_visibility_changed, Qt::UniqueConnection);
    }
  update_dock_visibility();
}

void
ToolkitMacOS::show_preferences()
{
  Toolkit::show_preferences();
  if (preferences_dialog)
    {
      connect(preferences_dialog.get(), &QmlPrefsDialog::signal_visibility_changed, this, &ToolkitMacOS::on_dock_dialog_visibility_changed, Qt::UniqueConnection);
    }
  update_dock_visibility();
}

void
ToolkitMacOS::show_statistics()
{
  Toolkit::show_statistics();
  if (statistics_dialog)
    {
      connect(statistics_dialog.get(), &QmlStatisticsDialog::signal_visibility_changed, this, &ToolkitMacOS::on_dock_dialog_visibility_changed, Qt::UniqueConnection);
    }
  update_dock_visibility();
}

void
ToolkitMacOS::show_exercises()
{
  Toolkit::show_exercises();
  if (exercises_dialog)
    {
      connect(exercises_dialog.get(), &QmlExercisesDialog::signal_visibility_changed, this, &ToolkitMacOS::on_dock_dialog_visibility_changed, Qt::UniqueConnection);
    }
  update_dock_visibility();
}

void
ToolkitMacOS::show_debug()
{
  Toolkit::show_debug();
  if (debug_dialog)
    {
      debug_dialog->installEventFilter(this);
    }
  update_dock_visibility();
}

void
ToolkitMacOS::on_dock_dialog_visibility_changed(bool)
{
  update_dock_visibility();
}

void
ToolkitMacOS::update_dock_visibility()
{
  // While any Workrave window other than the status window (Preferences,
  // About, Statistics, Exercises, Debug) is open, run as a regular app so
  // Workrave shows in the Dock and Cmd-Tab; otherwise stay an agent app.
  // The main status window is deliberately ignored.
  bool show_in_dock = (about_dialog != nullptr && about_dialog->is_visible())
                      || (preferences_dialog != nullptr && preferences_dialog->is_visible())
                      || (statistics_dialog != nullptr && statistics_dialog->is_visible())
                      || (exercises_dialog != nullptr && exercises_dialog->is_visible())
                      || (debug_dialog != nullptr && debug_dialog->isVisible());
  NSApplicationActivationPolicy policy = show_in_dock ? NSApplicationActivationPolicyRegular : NSApplicationActivationPolicyAccessory;
  if ([NSApp activationPolicy] != policy)
    {
      [NSApp setActivationPolicy:policy];
    }
}
