// Copyright (C) 2006, 2007, 2013 Raymond Penners & Rob Caelers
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

#include "MainWindow.hh"

#include <algorithm>

#include <QCloseEvent>
#include <QIcon>
#include <QMoveEvent>
#include <QMouseEvent>
#include <QApplication>
#include <QScreen>
#include <QWindow>

#include "debug.hh"
#include "ui/GUIConfig.hh"
#include "utils/Platform.hh"

#include "ToolkitMenu.hh"
#include "commonui/MenuDefs.hh"
#include "Ui.hh"

MainWindow::MainWindow(std::shared_ptr<IApplicationContext> app, QWidget *parent)
  : QWidget(parent)
  , app(app)
{
  setWindowTitle("Workrave");
  setWindowIcon(QIcon(Ui::get_status_icon_filename(OperationModeIcon::Normal)));

  auto *layout = new QVBoxLayout();
  layout->setContentsMargins(0, 0, 0, 0);
  setLayout(layout);

  // display_style's own Classic value is what used to gate this on
  // sanctuary_ui_enabled; switch_view() already renders Classic identically
  // to the old plain-widget path below, so listening unconditionally here
  // is what makes the "Timer layout" preference (which is reachable and
  // settable regardless of sanctuary_ui_enabled) actually take effect.
  switch_view(GUIConfig::display_style()());
  GUIConfig::display_style().connect(this, [this](DisplayStyle style) { switch_view(style); });

  menu = std::make_shared<ToolkitMenu>(
    app->get_menu_model(),
    [](menus::Node::Ptr menu) { return menu->get_id() != MenuId::OPEN; },
    this);

  setContextMenuPolicy(Qt::CustomContextMenu);
  connect(this, SIGNAL(customContextMenuRequested(const QPoint &)), this, SLOT(on_show_contextmenu(const QPoint &)));

  GUIConfig::main_window_hide_title_bar().connect(this, [this](bool) { update_window_flags(); });
  GUIConfig::main_window_always_on_top().connect(this, [this](bool) { update_window_flags(); });

  GUIConfig::key_timerbox("main_window").connect(this, [this]() { on_enabled_changed(); });
  timer_box_control->update();
  setFixedSize(sizeHint());
  enabled = GUIConfig::timerbox_enabled("main_window")();
  move_to_start_position();

  if (enabled)
    {
      open_window();
    }
}

void
MainWindow::set_classic_window_chrome()
{
  // Must be cleared before the native window is (re)created — a surface
  // created translucent stays translucent and renders a black background.
  setAttribute(Qt::WA_TranslucentBackground, false);
  // Qt::WA_TranslucentBackground implicitly sets WA_NoSystemBackground, but
  // clearing WA_TranslucentBackground does NOT implicitly clear it back —
  // left set, the widget stops erasing its own background before paint, so
  // any area not covered by a child widget (e.g. the layout margins below)
  // shows whatever was left in the old translucent backing store: black.
  setAttribute(Qt::WA_NoSystemBackground, false);
  setAutoFillBackground(true);
#if defined(PLATFORM_OS_MACOS)
  setAttribute(Qt::WA_MacAlwaysShowToolWindow);
#endif
#if defined(PLATFORM_OS_MACOS) || defined(PLATFORM_OS_WINDOWS)
  // macOS windows always have rounded corners (~10px radius), and Windows 11
  // rounds top-level window corners by default too — unlike the Gtk build's
  // windows on Linux/Windows, which stay square. Give the content extra
  // clearance here so it isn't cut off in the corners.
  layout()->setContentsMargins(8, 8, 8, 8);
#else
  // Same 2px border as the Gtk main window (set_border_width(2)).
  layout()->setContentsMargins(2, 2, 2, 2);
#endif
}

void
MainWindow::switch_view(DisplayStyle style)
{
  bool was_visible = isVisible();
  if (was_visible)
    {
      hide();
    }

  auto *vbox = qobject_cast<QVBoxLayout *>(layout());

  if (qml_timer_box_view != nullptr)
    {
      vbox->removeWidget(qml_timer_box_view);
      qml_timer_box_view->deleteLater();
      qml_timer_box_view = nullptr;
    }
  if (timer_box_view != nullptr)
    {
      vbox->removeWidget(timer_box_view);
      timer_box_view->deleteLater();
      timer_box_view = nullptr;
    }
  timer_box_control.reset();

  // Drop the native window (and its QWindow surface format): translucency
  // cannot be toggled on a live window, only chosen when it is created.
  destroy();

  if (style == DisplayStyle::Classic)
    {
      set_classic_window_chrome();

      timer_box_view = new TimerBoxView(app->get_core());
      timer_box_control = std::make_shared<TimerBoxControl>(app->get_core(), "main_window", timer_box_view);
      vbox->addWidget(timer_box_view);
    }
  else
    {
      setAttribute(Qt::WA_TranslucentBackground);
      // Reset explicitly: set_classic_window_chrome() may have forced these
      // on for a previous Classic view, and they don't clear on their own.
      setAttribute(Qt::WA_NoSystemBackground, true);
      setAutoFillBackground(false);
      vbox->setContentsMargins(0, 0, 0, 0);

      qml_timer_box_view = new QmlTimerBoxView(app->get_core(), this, this);
      timer_box_control = std::make_shared<TimerBoxControl>(app->get_core(), "main_window", qml_timer_box_view);
      vbox->addWidget(qml_timer_box_view);
    }

  update_window_flags();
  timer_box_control->update();
  setFixedSize(sizeHint());

  if (was_visible)
    {
      show();
    }
}

void
MainWindow::open_window()
{
  TRACE_ENTRY();
  if (app->get_toolkit()->get_head_count() <= 0)
    {
      return;
    }

  timer_box_control->update();
  setFixedSize(sizeHint());

  show();
  if (isMinimized())
    {
      showNormal();
    }
  raise();
  activateWindow();
  move_to_start_position();
  GUIConfig::timerbox_enabled("main_window").set(true);
}

void
MainWindow::close_window()
{
  TRACE_ENTRY();
  if (can_close)
    {
      hide();
    }
  else
    {
      showMinimized();
    }

  GUIConfig::timerbox_enabled("main_window").set(false);
}

void
MainWindow::set_can_close(bool can_close)
{
  TRACE_ENTRY_PAR(can_close);
  this->can_close = can_close;

  if (!can_close && !isVisible())
    {
      open_window();
    }
}

void
MainWindow::on_enabled_changed()
{
  TRACE_ENTRY();
  bool new_enabled = GUIConfig::timerbox_enabled("main_window")();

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

void
MainWindow::update_window_flags()
{
  // Changing the frame hides the widget and can shift its top-left corner.
  const bool visible = isVisible();
  const auto position = pos();
  // Quick layouts draw their own frameless, translucent surface.
  Qt::WindowFlags flags = Qt::Window;
#if defined(PLATFORM_OS_MACOS)
  if (timer_box_view != nullptr)
    {
      flags = Qt::Tool;
    }
#endif
  if (qml_timer_box_view != nullptr || GUIConfig::main_window_hide_title_bar()())
    {
      flags |= Qt::FramelessWindowHint;
    }
  else
    {
      flags |= Qt::WindowTitleHint | Qt::WindowCloseButtonHint;
#if !defined(PLATFORM_OS_MACOS)
      flags |= Qt::WindowSystemMenuHint;
#endif
    }
  flags.setFlag(Qt::WindowStaysOnTopHint, GUIConfig::main_window_always_on_top()());
#if defined(PLATFORM_OS_WINDOWS)
  if (windowHandle() && flags.testFlag(Qt::FramelessWindowHint) != windowFlags().testFlag(Qt::FramelessWindowHint))
    {
      // Recreate the native frame so its caption does not shrink the timer area.
      hide();
      destroy();
    }
#endif
  setWindowFlags(flags);
  if (workrave::utils::Platform::can_position_windows())
    {
      move(position);
    }
  if (visible)
    {
      show();
    }
}

void
MainWindow::mousePressEvent(QMouseEvent *event)
{
  if (event->button() == Qt::LeftButton && windowHandle())
    {
      drag_offset.reset();
      // Let the window manager handle the drag, especially on Wayland.
      if (windowHandle()->startSystemMove())
        {
          event->accept();
          return;
        }
      if (workrave::utils::Platform::can_position_windows())
        {
          drag_offset = event->globalPosition().toPoint() - pos();
          event->accept();
          return;
        }
    }
  QWidget::mousePressEvent(event);
}

void
MainWindow::mouseMoveEvent(QMouseEvent *event)
{
  if (drag_offset && event->buttons().testFlag(Qt::LeftButton))
    {
      move(event->globalPosition().toPoint() - *drag_offset);
      event->accept();
      return;
    }
  QWidget::mouseMoveEvent(event);
}

void
MainWindow::mouseReleaseEvent(QMouseEvent *event)
{
  if (drag_offset && event->button() == Qt::LeftButton)
    {
      drag_offset.reset();
      event->accept();
      return;
    }
  QWidget::mouseReleaseEvent(event);
}

void
MainWindow::heartbeat()
{
  timer_box_control->update();

  // Resize the main window to match QML implicit size when display style changes
  if (qml_timer_box_view != nullptr)
    {
      setFixedSize(sizeHint());
    }
}

auto
MainWindow::signal_closed() -> boost::signals2::signal<void()> &
{
  return closed_signal;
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

  QScreen *screen = QGuiApplication::screenAt(QPoint(x, y));
  if (screen == nullptr)
    {
      screen = QGuiApplication::primaryScreen();
    }
  if (screen == nullptr)
    {
      return;
    }

  const QRect availableGeometry = screen->availableGeometry();

  QRect target_frame_geometry = frameGeometry();
  target_frame_geometry.moveTo(x, y);

  if (!target_frame_geometry.intersects(availableGeometry))
    {
      target_frame_geometry.moveBottom(qMin(target_frame_geometry.bottom(), availableGeometry.bottom()));
      target_frame_geometry.moveLeft(qMax(target_frame_geometry.left(), availableGeometry.left()));
      target_frame_geometry.moveRight(qMin(target_frame_geometry.right(), availableGeometry.right()));
    }
  target_frame_geometry.moveTop(qMax(target_frame_geometry.top(), availableGeometry.top()));

  TRACE_VAR(x, y, head);
  TRACE_VAR(target_frame_geometry.x(), target_frame_geometry.y(), head);

  const QPoint frame_offset = geometry().topLeft() - frameGeometry().topLeft();
  move(target_frame_geometry.topLeft() + frame_offset);
}

int
MainWindow::convert_display_to_monitor(int &x, int &y)
{
  const QList<QScreen *> screens = QGuiApplication::screens();
  const QRect frame = frameGeometry();

  for (int i = 0; i < screens.size(); i++)
    {
      QScreen *screen = screens.at(i);
      if (screen == nullptr)
        {
          continue;
        }

      QRect geometry = screen->geometry();
      if (x >= geometry.left() && y >= geometry.top() && x < geometry.left() + geometry.width()
          && y < geometry.top() + geometry.height())
        {
          if (x - geometry.left() >= geometry.width() / 2)
            {
              const int frame_right = x + frame.width();
              const int screen_right = geometry.left() + geometry.width();
              x = frame_right - screen_right - 1;
            }
          else
            {
              x -= geometry.left();
            }

          if (y - geometry.top() >= geometry.height() / 2)
            {
              const int frame_bottom = y + frame.height();
              const int screen_bottom = geometry.top() + geometry.height();
              y = frame_bottom - screen_bottom - 1;
            }
          else
            {
              y -= geometry.top();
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
  const QList<QScreen *> screens = QGuiApplication::screens();
  if (head < 0 || head >= screens.size() || screens.at(head) == nullptr)
    {
      return;
    }

  QRect geometry = screens.at(head)->geometry();
  const QSize frame_size = frameGeometry().size();

  if (x < 0)
    {
      const int screen_right = geometry.left() + geometry.width();
      x = x <= -frame_size.width() ? screen_right + x : screen_right + x + 1 - frame_size.width();
    }
  else
    {
      x = std::clamp(x, 0, geometry.width());
      x += geometry.left();
    }

  if (y < 0)
    {
      const int screen_bottom = geometry.top() + geometry.height();
      y = y <= -frame_size.height() ? screen_bottom + y : screen_bottom + y + 1 - frame_size.height();
    }
  else
    {
      y = std::clamp(y, 0, geometry.height());
      y += geometry.top();
    }
}

void
MainWindow::on_show_contextmenu(const QPoint &pos)
{
  bool taking = app->get_core()->is_taking();
  if (taking && (GUIConfig::block_mode()() == BlockMode::All || GUIConfig::block_mode()() == BlockMode::Input))
    {
      return;
    }

  app->get_menu_model()->update();
  QPoint globalPos = mapToGlobal(pos);
  menu->get_menu()->popup(globalPos);
}

void
MainWindow::closeEvent(QCloseEvent *event)
{
  TRACE_ENTRY();
  if (can_close)
    {
      close_window();
    }
  closed_signal();
  event->ignore();
}

void
MainWindow::moveEvent(QMoveEvent *event)
{
  if (isVisible() && workrave::utils::Platform::can_position_windows())
    {
      int x = frameGeometry().x();
      int y = frameGeometry().y();
      int screen_index = convert_display_to_monitor(x, y);

      GUIConfig::main_window_x().set(x);
      GUIConfig::main_window_y().set(y);
      GUIConfig::main_window_head().set(screen_index);
    }
  QWidget::moveEvent(event);
}

void
MainWindow::refresh()
{
  timer_box_control->refresh();
}
