// Copyright (C) 2003 - 2011 Raymond Penners <raymond@dotsphinx.com>
// Copyright (C) 2011 Rob Caelers <robc@krandor.nl>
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

#include "GtkUtil.hh"

#include "commonui/nls.h"

#include <spdlog/spdlog.h>

#include "debug.hh"

#include <glib-object.h>
#include <gdk/gdk.h>
#include <gtk/gtk.h>
#include "gdkmm/rgba.h"

#if defined(PLATFORM_OS_WINDOWS)
#  include <windows.h>
#  undef ERROR
#  undef IN
#  undef OUT
#  undef WINDING
#  include <gdk/gdkwin32.h>
#  include "ui/windows/WindowsCompat.hh"
#endif

#include "EventLabel.hh"
#include "EventImage.hh"
#include "HeadInfo.hh"
#include "ui/GUIConfig.hh"

#include "utils/AssetPath.hh"

#include "ui/prefwidgets/gtkmm/Widget.hh"
#include "ui/prefwidgets/gtkmm/Builder.hh"

using namespace std;
using namespace workrave;
using namespace workrave::utils;

Glib::Quark *GtkUtil::label_quark = new Glib::Quark("workrave-button-label");

bool
GtkUtil::has_button_images()
{
  // Bypassing gtkmm is necessary, because it does not offer
  // a find_property method yet.
  GtkSettings *settings = gtk_settings_get_default();
  GObjectClass *klazz = G_OBJECT_GET_CLASS(G_OBJECT(settings));
  bool ret = true;
  if (g_object_class_find_property(klazz, "gtk-button-images") != nullptr)
    {
      gboolean gbi = FALSE;
      g_object_get(G_OBJECT(settings), "gtk-button-images", &gbi, nullptr);
      ret = (gbi != FALSE);
    }
  return ret;
}

Gtk::Button *
GtkUtil::create_custom_stock_button(const char *label_text, const char *icon)
{
  auto *ret = new Gtk::Button();
  update_custom_stock_button(ret, label_text, icon);
  return ret;
}

void
GtkUtil::update_custom_stock_button(Gtk::Button *btn, const char *label_text, const char *icon)
{
  Gtk::Image *img = nullptr;

  if (has_button_images() || (label_text == nullptr))
    {
      img = Gtk::manage(new Gtk::Image());
      img->set_from_icon_name(icon, Gtk::ICON_SIZE_BUTTON);
    }
  btn->remove();
  if (label_text != nullptr)
    {
      Gtk::Label *label = Gtk::manage(new Gtk::Label(label_text));
      Gtk::HBox *hbox = Gtk::manage(new Gtk::HBox(false, 2));
      Gtk::Alignment *align = Gtk::manage(new Gtk::Alignment(0.5, 0.5, 0.0, 0.0));
      if (img != nullptr)
        {
          hbox->pack_start(*img, false, false, 0);
        }
      label->set_use_underline();
      btn->set_data(*label_quark, (void *)label);
      hbox->pack_end(*label, false, false, 0);
      btn->add(*align);
      align->add(*hbox);
      align->show_all();
    }
  else
    {
      btn->add(*img);
      img->show_all();
    }
}

Gtk::Button *
GtkUtil::create_image_button(const char *label_text, const char *image_file, bool label)
{
  auto *btn = new Gtk::Button();
  Gtk::Image *img = nullptr;
  if (has_button_images())
    {
      string icon = AssetPath::complete_directory(image_file, SearchPathId::Images);
      img = Gtk::manage(new Gtk::Image(icon));
    }
  else
    {
      /* Button without images must have a label */
      label = true;
    }
  if (label_text != nullptr && label)
    {
      Gtk::Label *label = Gtk::manage(new Gtk::Label(label_text));
      Gtk::HBox *hbox = Gtk::manage(new Gtk::HBox(false, 2));
      Gtk::Alignment *align = Gtk::manage(new Gtk::Alignment(0.5, 0.5, 0.0, 0.0));
      if (img != nullptr)
        {
          hbox->pack_start(*img, false, false, 0);
        }
      label->set_use_underline();
      btn->set_data(*label_quark, (void *)label);
      hbox->pack_end(*label, false, false, 0);
      btn->add(*align);
      align->add(*hbox);
      align->show_all();
    }
  else
    {
      btn->add(*img);
      img->show_all();
    }
  return btn;
}

Gtk::Widget *
GtkUtil::create_label_with_icon(string text, const char *icon)
{
  auto *box = new Gtk::HBox(false, 3);
  Gtk::Label *lab = Gtk::manage(new Gtk::Label(text));
  Gtk::Image *img = Gtk::manage(new Gtk::Image(icon));
  box->pack_start(*img, false, false, 0);
  box->pack_start(*lab, false, false, 0);
  return box;
}

Gtk::Widget *
GtkUtil::create_label_for_break(BreakId id)
{
  // FIXME: duplicate:
  const char *icons[] = {"timer-micro-break.png", "timer-rest-break.png", "timer-daily.png"};
  const char *labels[] = {_("Micro-break"), _("Rest break"), _("Daily limit")};

  string icon = AssetPath::complete_directory(string(icons[id]), SearchPathId::Images);

  Gtk::Widget *label = GtkUtil::create_label_with_icon(labels[id], icon.c_str());
  return label;
}

void
GtkUtil::table_attach_aligned(Gtk::Table &table, Gtk::Widget &child, guint left_attach, guint top_attach, bool left)
{
  Gtk::Alignment *a = Gtk::manage(new Gtk::Alignment(left ? Gtk::ALIGN_START : Gtk::ALIGN_END, Gtk::ALIGN_START, 0.0, 0.0));
  a->add(child);
  table.attach(*a, left_attach, left_attach + 1, top_attach, top_attach + 1, Gtk::FILL, Gtk::SHRINK);
}

void
GtkUtil::table_attach_left_aligned(Gtk::Table &table, Gtk::Widget &child, guint left_attach, guint top_attach)
{
  table_attach_aligned(table, child, left_attach, top_attach, true);
}

void
GtkUtil::table_attach_right_aligned(Gtk::Table &table, Gtk::Widget &child, guint left_attach, guint top_attach)
{
  table_attach_aligned(table, child, left_attach, top_attach, false);
}

Gtk::Widget *
GtkUtil::create_label_with_tooltip(string text, string tooltip)
{
#if 0
  // This doesn't (didn't ?) work.
  Gtk::Label *label = Gtk::manage(new Gtk::Label(text));
  Gtk::EventBox *eventbox = Gtk::manage(new Gtk::EventBox());
  eventbox->add(*label);

  eventbox->set_tooltip_text(tooltip);
  return eventbox;
#else
  EventLabel *label = Gtk::manage(new EventLabel(text));
  label->set_tooltip_text(tooltip);
  return label;
#endif
}

EventImage *
GtkUtil::create_image_with_tooltip(string file, string tooltip)
{
  EventImage *image = Gtk::manage(new EventImage(file));

  image->set_tooltip_text(tooltip);
  return image;
}

Gtk::Label *
GtkUtil::create_label(string text, bool bold)
{
  auto *label = new Gtk::Label();
  if (bold)
    {
      label->set_markup(string("<span weight=\"bold\">") + text + "</span>");
    }
  else
    {
      label->set_text(text);
    }
  return label;
}

/*
 * Returns a copy of pixbuf mirrored and or flipped.
 * TO do a 180 degree rotations set both mirror and flipped TRUE
 * if mirror and flip are FALSE, result is a simple copy.
 */
static GdkPixbuf *
pixbuf_copy_mirror(GdkPixbuf *src, gint mirror, gint flip)
{
  GdkPixbuf *dest;
  gint has_alpha;
  gint w, h, srs;
  gint drs;
  guchar *s_pix;
  guchar *d_pix;
  guchar *sp;
  guchar *dp;
  gint i, j;
  gint a;

  if (!src)
    {
      return nullptr;
    }

  w = gdk_pixbuf_get_width(src);
  h = gdk_pixbuf_get_height(src);
  has_alpha = gdk_pixbuf_get_has_alpha(src);
  srs = gdk_pixbuf_get_rowstride(src);
  s_pix = gdk_pixbuf_get_pixels(src);

  dest = gdk_pixbuf_new(GDK_COLORSPACE_RGB, has_alpha, 8, w, h);
  drs = gdk_pixbuf_get_rowstride(dest);
  d_pix = gdk_pixbuf_get_pixels(dest);

  a = has_alpha ? 4 : 3;

  for (i = 0; i < h; i++)
    {
      sp = s_pix + (i * srs);
      if (flip)
        {
          dp = d_pix + ((h - i - 1) * drs);
        }
      else
        {
          dp = d_pix + (i * drs);
        }
      if (mirror)
        {
          dp += (w - 1) * a;
          for (j = 0; j < w; j++)
            {
              *(dp++) = *(sp++); /* r */
              *(dp++) = *(sp++); /* g */
              *(dp++) = *(sp++); /* b */
              if (has_alpha)
                {
                  *(dp) = *(sp++); /* a */
                }
              dp -= (a + 3);
            }
        }
      else
        {
          for (j = 0; j < w; j++)
            {
              *(dp++) = *(sp++); /* r */
              *(dp++) = *(sp++); /* g */
              *(dp++) = *(sp++); /* b */
              if (has_alpha)
                {
                  *(dp++) = *(sp++); /* a */
                }
            }
        }
    }

  return dest;
}

Glib::RefPtr<Gdk::Pixbuf>
GtkUtil::flip_pixbuf(Glib::RefPtr<Gdk::Pixbuf> pixbuf, bool horizontal, bool vertical)
{
  GdkPixbuf *pb = pixbuf->gobj();
  GdkPixbuf *pbflip = pixbuf_copy_mirror(pb, horizontal, vertical);
  return Glib::wrap(pbflip, false);
}

//! Centers the window.
void
GtkUtil::center_window(Gtk::Window &window, HeadInfo &head)
{
  TRACE_ENTRY();
  Gtk::Requisition size;
  Gtk::Requisition minsize;
  window.get_preferred_size(minsize, size);

  int x = head.geometry.get_x() + (head.geometry.get_width() - size.width) / 2;
  int y = head.geometry.get_y() + (head.geometry.get_height() - size.height) / 2;

  TRACE_VAR(head.geometry.get_x(), head.geometry.get_width(), size.width);
  TRACE_VAR(head.geometry.get_y(), head.geometry.get_height(), size.height);

  window.set_position(Gtk::WIN_POS_NONE);
  window.move(x, y);
}

// Without layer-shell, fullscreen is the only way to request a particular
// output. Leave fullscreen again to restore the desktop behind the overlay.
sigc::connection
GtkUtil::place_wayland_overlay(Gtk::Window &window, const HeadInfo &head, const char *role)
{
  const auto screen = window.get_screen();
  const int index = head.get_monitor_index(screen);
  const auto clock = window.get_frame_clock();
  if (index < 0 || !clock)
    {
      spdlog::warn("Wayland {} placement requires a monitor and a frame clock", role);
      return {};
    }

  enum class Phase
  {
    WaitForFullscreen,
    WaitForExit,
    RestoreSize
  };
  // Leave fullscreen promptly once the compositor has presented the window.
  constexpr int poll_ms = 20;
  constexpr int max_attempts = 1000 / poll_ms;

  // Keep the content centered at the same position while the right edge moves.
  auto resize = [&window, width = head.get_width(), height = head.get_height()](int inset) {
    if (auto *child = window.get_child())
      {
        if (child->get_direction() == Gtk::TEXT_DIR_RTL)
          {
            child->set_margin_end(inset);
          }
        else
          {
            child->set_margin_start(inset);
          }
      }
    window.set_size_request(width - inset, height);
    window.resize(width - inset, height);
  };

  // GTK synthesizes a fullscreen state event even before the first map.
  // On Wayland, GDK marks a frame complete on the compositor's frame callback.
  const auto target = head.get_monitor();
  const auto first_frame = clock->get_frame_counter() + 1;
  window.fullscreen_on_monitor(screen, index);
  auto check =
    [&window, target, role, index, clock, first_frame, resize, attempts = 0, phase = Phase::WaitForFullscreen]() mutable {
      const auto surface = window.get_window();
      if (!surface || !window.get_mapped())
        {
          return false;
        }

      if (phase == Phase::RestoreSize)
        {
          // Keep the intermediate size for about 100 ms so GTK paints it
          // before we restore the full width, even on a slow output.
          if (++attempts * poll_ms < 100)
            {
              return true;
            }
          resize(0);
          return false;
        }

      const auto display = surface->get_display();
      const auto output = display->get_monitor_at_window(surface);
      const bool fullscreen = (surface->get_state() & Gdk::WINDOW_STATE_FULLSCREEN) != 0;
      if (phase == Phase::WaitForExit)
        {
          if (fullscreen && ++attempts < max_attempts)
            {
              return true;
            }
          spdlog::debug("Wayland {} after fullscreen: target #{} matched={}, fullscreen={}",
                        role,
                        index,
                        output == target,
                        fullscreen);
          if (fullscreen)
            {
              resize(0);
              window.queue_draw();
              return false;
            }

          // GTK may have ignored the resize while still fullscreen.
          if (window.get_allocated_width() != window.property_width_request())
            {
              resize(1);
            }
          attempts = 0;
          phase = Phase::RestoreSize;
          return true;
        }

      bool complete = false;
      for (auto frame = clock->get_frame_counter(); frame >= first_frame && frame >= clock->get_history_start(); --frame)
        {
          const auto timings = clock->get_timings(frame);
          if (timings && timings->get_complete())
            {
              complete = true;
              break;
            }
        }

      // Bound the wait if an output disappears or the compositor ignores the request.
      if ((!fullscreen || !complete || output != target) && ++attempts < max_attempts)
        {
          return true;
        }
      spdlog::debug("Wayland {} placement: target #{} matched={}, fullscreen={}, frame complete={}",
                    role,
                    index,
                    output == target,
                    fullscreen,
                    complete);
      phase = Phase::WaitForExit;
      attempts = 0;
      window.unfullscreen();
      if (fullscreen)
        {
          // On GNOME, leaving fullscreen without changing size can leave
          // stale frames. Request the narrower width in the same main loop
          // turn so Shell needn't replay the black fullscreen snapshot later.
          resize(1);
        }
      return fullscreen;
    };
#if SIGCXX_MAJOR_VERSION == 2 && SIGCXX_MINOR_VERSION < 12
  return Glib::signal_timeout().connect(sigc::track_obj(check, window), poll_ms);
#else
  return Glib::signal_timeout().connect(sigc::track_object(check, window), poll_ms);
#endif
}

std::pair<int, int>
GtkUtil::get_centered_position(Gtk::Window &window, HeadInfo &head)
{
  TRACE_ENTRY();
  Gtk::Requisition size;
  Gtk::Requisition minsize;
  window.get_preferred_size(minsize, size);

  int x = head.geometry.get_x() + (head.geometry.get_width() - size.width) / 2;
  int y = head.geometry.get_y() + (head.geometry.get_height() - size.height) / 2;

  return {x, y};
}

void
GtkUtil::update_mnemonic(Gtk::Widget *widget, Glib::RefPtr<Gtk::AccelGroup> accel_group)
{
  auto *label = (Gtk::Label *)widget->get_data(*label_quark);
  if (label != nullptr)
    {
      guint mnemonic = label->get_mnemonic_keyval();
      if (mnemonic != GDK_KEY_VoidSymbol)
        {
          widget->add_accelerator("activate", accel_group, mnemonic, (Gdk::ModifierType)0, Gtk::ACCEL_VISIBLE);
        }
    }
}

/* GtkUtil::get_visible_tooltip_window()

returns the visible tooltip window or NULL
*/
GtkWindow *
GtkUtil::get_visible_tooltip_window()
{
  GtkWindow *func_retval = nullptr;

  GList *list = gtk_window_list_toplevels();
  for (GList *item = list; item; item = item->next)
    {
      auto *widget = (GtkWidget *)item->data;
      if ((widget == nullptr) || !GTK_IS_WINDOW(widget) || !gtk_widget_get_visible(widget))
        {
          continue;
        }

      const char *widget_name = gtk_widget_get_name(widget);
      if (widget_name == nullptr)
        {
          continue;
        }

      if (strcmp(widget_name, "gtk-tooltip") == 0)
        {
          func_retval = (GtkWindow *)widget;
          break;
        }
    }

  g_list_free(list);
  return func_retval;
}

void
GtkUtil::set_theme_fg_color(Gtk::Widget *widget)
{
  const char style[] =
    "* {\n"
    "color: @theme_fg_color;\n"
    "}";

  Glib::RefPtr<Gtk::CssProvider> css_provider = Gtk::CssProvider::create();
  Glib::RefPtr<Gtk::StyleContext> style_context = widget->get_style_context();

  css_provider->load_from_data(style);
  style_context->add_provider(css_provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
}

std::string
GtkUtil::get_image_filename(const std::string &image)
{
  std::string theme = GUIConfig::icon_theme()();

  if (!theme.empty())
    {
      theme += G_DIR_SEPARATOR_S;
    }

  std::string path;
  bool found = AssetPath::complete_directory(theme + image, SearchPathId::Images, path);
  if (!found)
    {
      found = AssetPath::complete_directory(image, SearchPathId::Images, path);
    }

  return path;
}

Glib::RefPtr<Gdk::Pixbuf>
GtkUtil::create_pixbuf(const std::string &name)
{
  std::string filename = get_image_filename(name);
  Glib::RefPtr<Gdk::Pixbuf> ret;

  try
    {
      ret = Gdk::Pixbuf::create_from_file(filename);
    }
#if GLIBMM_CHECK_VERSION(2, 68, 0)
  catch (std::exception &)
    {
    }
#else
  catch (const Glib::Exception &)
    {
    }
#endif
  return ret;
}

Gtk::Image *
GtkUtil::create_image(const std::string &name)
{
  std::string filename = get_image_filename(name);
  Gtk::Image *ret = nullptr;

  try
    {
      ret = Gtk::manage(new Gtk::Image(filename));
    }
#if GLIBMM_CHECK_VERSION(2, 68, 0)
  catch (std::exception &)
    {
    }
#else
  catch (const Glib::Exception &)
    {
    }
#endif
  return ret;
}

#if defined(PLATFORM_OS_WINDOWS)
HWND
GtkUtil::get_hwnd(Gtk::Widget &widget, const char *context)
{
  GdkWindow *gdk_window = gtk_widget_get_window(widget.Gtk::Widget::gobj());
  if (gdk_window == nullptr)
    {
      // Realized once, so this means the window was unrealized again while we
      // were still working with it. Log where, and let the caller skip.
      spdlog::error("{}: widget has no window; it is not realized", context);
      return nullptr;
    }
  return static_cast<HWND>(GDK_WINDOW_HWND(gdk_window));
}
#endif

void
GtkUtil::set_always_on_top(Gtk::Window *window, bool ontop)
{
#if defined(PLATFORM_OS_WINDOWS)

  HWND hwnd = get_hwnd(*window, "GtkUtil::set_always_on_top");
  if (hwnd != nullptr)
    {
      WindowsCompat::SetWindowOnTop(hwnd, ontop);
    }

#else

  window->set_keep_above(ontop);

#endif
}

void
GtkUtil::override_color(const std::string &color_name, const std::string &widget_name, Gdk::RGBA &color)
{
  Gtk::Label label;

  try
    {
      auto context = label.get_style_context();

      context->add_class(color_name);
      if (!widget_name.empty())
        {
          label.set_name(widget_name);
        }
      color = context->get_color(context->get_state());
    }
  catch (const Glib::Error &error)
    {
      spdlog::error("Error retrieving CSS property '{}': {}", color_name, error.what().c_str());
    }
}

void
GtkUtil::override_bg_color(const std::string &color_name, const std::string &widget_name, Gdk::RGBA &color)
{
  Gtk::Label label;

  try
    {
      auto context = label.get_style_context();
      context->add_class(color_name);
      if (!widget_name.empty())
        {
          label.set_name(widget_name);
        }
      color = context->get_background_color(context->get_state());
    }
  catch (const Glib::Error &error)
    {
      spdlog::error("Error retrieving CSS property '{}': {}", color_name, error.what().c_str());
    }
}
