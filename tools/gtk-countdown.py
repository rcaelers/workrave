#!/usr/bin/env python3
"""Compare GTK 3 repaints during and after fullscreen on each monitor.

Run under Wayland with python3-gi and gir1.2-gtk-3.0. Each phase restarts
the countdown. Compare the visible numbers with the after-paint log.
Escape exits the test early.
"""
import argparse
import time

import gi

gi.require_version("Gtk", "3.0")
gi.require_version("Gdk", "3.0")
from gi.repository import Gdk, GLib, Gtk

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--offscreen", action="store_true", help=argparse.SUPPRESS)
parser.add_argument("--seconds", type=int, default=8, help="seconds per phase")
parser.add_argument(
    "--compare-opacity", action="store_true",
    help="Leave fullscreen with an opaque background, then test 95%% and 10%% opacity",
)
args = parser.parse_args()
if not 2 <= args.seconds <= 60:
    parser.error("Use 2 to 60 seconds per phase")


def quit_test(*_):
    Gtk.main_quit()
    return True


def key_press(_widget, event):
    return event.keyval == Gdk.KEY_Escape and quit_test()


def after_paint(clock, win, number):
    # This is GTK's paint cycle. Only the observer can confirm what appeared.
    fullscreen = bool(win.get_window().get_state() & Gdk.WindowState.FULLSCREEN)
    print(f"{time.monotonic():.3f} monitor={number} {phase} after-paint={remaining} fullscreen={fullscreen} "
          f"frame={clock.get_frame_counter()} {win.get_allocated_width()}x{win.get_allocated_height()}",
          flush=True)


def update(win, number):
    win.get_child().set_markup(
        f'<span size="15000">Monitor {number}   {phase}</span>\n'
        f'<span size="40000">{remaining:02}</span>')
    win.queue_draw()


def tick():
    global remaining, phase
    remaining -= 1
    if remaining == 0:
        previous = phase
        phase = next(phases, None)
        if phase is None:
            quit_test()
            return False
        remaining = args.seconds
        for win in windows:
            if previous == "fullscreen":
                if not args.offscreen:
                    win.unfullscreen()
            else:
                style = win.get_style_context()
                style.remove_class(previous)
                style.add_class(phase)
    print(f"{time.monotonic():.3f} {phase} queued={remaining}", flush=True)
    for number, win in enumerate(windows):
        update(win, number)
    return True


# GTK paints both the background and countdown without a Python Cairo binding.
css = Gtk.CssProvider()
css.load_from_data(b"""
    window { background: rgba(26, 26, 26, 0.1); transition: none; }
    window.opaque { background: rgb(26, 26, 26); }
    window.dimmed { background: rgba(26, 26, 26, 0.95); }
    label { background: white; color: #191926; }
""")
screen = Gdk.Screen.get_default()
display = screen.get_display()
# Keep the background unchanged across unfullscreen. Subsequent phases
# change only the background alpha on the same pair of mapped windows.
phases = iter(("opaque", "dimmed", "overlay") if args.compare_opacity else ("overlay",))
phase = "fullscreen"
remaining = args.seconds
windows = []
for number in range(2 if args.offscreen else display.get_n_monitors()):
    win = Gtk.OffscreenWindow() if args.offscreen else Gtk.Window()
    win.set_decorated(False)
    win.set_resizable(False)
    if args.compare_opacity:
        win.get_style_context().add_class("opaque")
    if screen.get_rgba_visual():
        win.set_visual(screen.get_rgba_visual())
    if args.offscreen:
        win.set_size_request(640 + number * 160, 400)
    else:
        rect = display.get_monitor(number).get_geometry()
        win.set_size_request(rect.width, rect.height)
        win.fullscreen_on_monitor(screen, number)

    label = Gtk.Label()
    label.set_halign(Gtk.Align.CENTER)
    label.set_valign(Gtk.Align.CENTER)
    label.set_justify(Gtk.Justification.CENTER)
    label.set_size_request(330, 140)
    for widget in (win, label):
        widget.get_style_context().add_provider(css, Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)
    win.add(label)
    update(win, number)
    win.connect("key-press-event", key_press)
    win.connect("delete-event", quit_test)
    win.show_all()
    win.get_frame_clock().connect("after-paint", after_paint, win, number)
    windows.append(win)
if not windows:
    raise SystemExit("GTK found no monitors")
GLib.timeout_add(1000, tick)
Gtk.main()
