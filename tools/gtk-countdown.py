#!/usr/bin/env python3
"""Compare GTK 3 repaints during and after fullscreen on each monitor.

Run under Wayland with python3-gi, python3-gi-cairo and gir1.2-gtk-3.0.
The two countdowns restart together after leaving fullscreen. Compare the
visible numbers with the draw log. Escape exits the test early.
"""
import argparse
import time
import gi

gi.require_version("Gtk", "3.0")
gi.require_version("Gdk", "3.0")
gi.require_foreign("cairo")
import cairo
from gi.repository import Gdk, GLib, Gtk

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--offscreen", action="store_true", help=argparse.SUPPRESS)
parser.add_argument("--seconds", type=int, default=8, help="seconds per phase")
args = parser.parse_args()
if not 2 <= args.seconds <= 60:
    parser.error("Use 2 to 60 seconds per phase")


def quit_test(*_):
    Gtk.main_quit()
    return True


def key_press(_widget, event):
    return event.keyval == Gdk.KEY_Escape and quit_test()


def paint(win, cr, number):
    cr.save()
    cr.set_operator(cairo.OPERATOR_SOURCE)
    cr.set_source_rgba(0.1, 0.1, 0.1, 0.1)
    cr.paint()
    cr.restore()
    width, height = win.get_allocated_width(), win.get_allocated_height()
    cr.translate(width / 2, height / 2)
    cr.set_source_rgb(1, 1, 1)
    cr.rectangle(-165, -70, 330, 140)
    cr.fill()
    cr.set_source_rgb(0.1, 0.1, 0.15)
    cr.set_font_size(20)
    cr.move_to(-145, -32)
    cr.show_text(f"Monitor {number}   {phase}")
    cr.set_font_size(54)
    cr.move_to(-30, 40)
    cr.show_text(f"{remaining:02}")
    print(f"{time.monotonic():.3f} monitor={number} {phase} drawn={remaining} "
          f"frame={win.get_frame_clock().get_frame_counter()} {width}x{height}", flush=True)
    return True


def tick():
    global remaining, phase
    remaining -= 1
    if remaining == 0:
        if phase == "overlay":
            quit_test()
            return False
        phase = "overlay"
        remaining = args.seconds
        if not args.offscreen:
            for win in windows:
                win.unfullscreen()
    print(f"{time.monotonic():.3f} {phase} queued={remaining}", flush=True)
    for win in windows:
        win.queue_draw()
    return True


screen = Gdk.Screen.get_default()
phase = "fullscreen"
remaining = args.seconds
windows = []
for number in range(2 if args.offscreen else screen.get_n_monitors()):
    win = Gtk.OffscreenWindow() if args.offscreen else Gtk.Window()
    win.set_decorated(False)
    win.set_resizable(False)
    win.set_app_paintable(True)
    if screen.get_rgba_visual():
        win.set_visual(screen.get_rgba_visual())
    if args.offscreen:
        win.set_size_request(640 + number * 160, 400)
    else:
        rect = screen.get_monitor_geometry(number)
        win.set_size_request(rect.width, rect.height)
        win.fullscreen_on_monitor(screen, number)
    win.connect("draw", paint, number)
    win.connect("key-press-event", key_press)
    win.connect("delete-event", quit_test)
    win.show_all()
    windows.append(win)
if not windows:
    raise SystemExit("GTK found no monitors")
GLib.timeout_add(1000, tick)
Gtk.main()
