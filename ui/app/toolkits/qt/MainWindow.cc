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

MainWindow::MainWindow(std::shared_ptr<IApplicationContext> app, QWidget *parent)
  : QWidget(parent)
{
  setFixedSize(minimumSize());

  timer_box_view = new TimerBoxView;
  timer_box_control = std::make_shared<TimerBoxControl>(app->get_core(), "main_window", timer_box_view);

  auto *layout = new QVBoxLayout();
  layout->setContentsMargins(1, 1, 1, 1);
  setLayout(layout);

  layout->addWidget(timer_box_view);

  menu = std::make_shared<ToolkitMenu>(app->get_menu_model(),
                                       [](menus::Node::Ptr menu) { return menu->get_id() != MenuId::OPEN; });

  setContextMenuPolicy(Qt::CustomContextMenu);
  connect(this, SIGNAL(customContextMenuRequested(const QPoint &)), this, SLOT(on_show_contextmenu(const QPoint &)));

  GUIConfig::main_window_hide_title_bar().connect(this, [this](bool) { update_window_flags(); });
  GUIConfig::main_window_always_on_top().connect(this, [this](bool) { update_window_flags(); });
  update_window_flags();

  move_to_start_position();
}

void
MainWindow::update_window_flags()
{
  // Changing the frame hides the widget and can shift its top-left corner.
  const bool visible = isVisible();
  const auto position = pos();
  Qt::WindowFlags flags = Qt::Tool;
  flags.setFlag(Qt::FramelessWindowHint, GUIConfig::main_window_hide_title_bar()());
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

  QList<QScreen *> screens = QGuiApplication::screens();
  QScreen *screen = nullptr;

  if (head < 0 || head >= screens.size())
    {
      screen = QGuiApplication::primaryScreen();
    }
  else
    {
      screen = screens.at(head);
    }

  const QRect availableGeometry = screen->availableGeometry();

  QRect geometry = frameGeometry();
  geometry.moveTo(x, y);

  if (!geometry.intersects(availableGeometry))
    {
      geometry.moveBottom(qMin(geometry.bottom(), availableGeometry.bottom()));
      geometry.moveLeft(qMax(geometry.left(), availableGeometry.left()));
      geometry.moveRight(qMin(geometry.right(), availableGeometry.right()));
    }
  geometry.moveTop(qMax(geometry.top(), availableGeometry.top()));

  TRACE_VAR(x, y, head);
  TRACE_VAR(geometry.x(), geometry.y(), head);

  move(geometry.topLeft());
}

void
MainWindow::on_show_contextmenu(const QPoint &pos)
{
  QPoint globalPos = mapToGlobal(pos);
  menu->get_menu()->popup(globalPos);
}

void
MainWindow::moveEvent(QMoveEvent *event)
{
  if (isVisible() && workrave::utils::Platform::can_position_windows())
    {
      GUIConfig::main_window_x().set(frameGeometry().x());
      GUIConfig::main_window_y().set(frameGeometry().y());

      QScreen *screen = window()->windowHandle()->screen();
      auto screen_index = QGuiApplication::screens().indexOf(screen);
      GUIConfig::main_window_head().set(screen_index);
    }
  QWidget::moveEvent(event);
}
