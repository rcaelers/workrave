// Copyright (C) 2024 Rob Caelers <robc@krandor.nl>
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

#include <cstdint>
#include <cstdlib>
#include <utility>

#include <spdlog/spdlog.h>
#include <spdlog/fmt/ostr.h>

#include "LoginSession.hh"
#include "GtkUtil.hh"

#include "debug.hh"

namespace
{
  constexpr auto system_bus_type()
  {
#if GLIBMM_CHECK_VERSION(2, 68, 0)
    return Gio::DBus::BusType::SYSTEM;
#else
    return Gio::DBus::BUS_TYPE_SYSTEM;
#endif
  }

  std::optional<std::string> extract_valid_object_path(const Glib::VariantBase &value)
  {
    if (!value || !value.is_of_type(Glib::Variant<Glib::DBusObjectPathString>::variant_type()))
      {
        return std::nullopt;
      }

    const auto path = Glib::VariantBase::cast_dynamic<Glib::Variant<Glib::DBusObjectPathString>>(value).get().raw();
    if (path.empty() || path == "/")
      {
        return std::nullopt;
      }

    return path;
  }

  std::optional<bool> extract_bool_property(const Glib::VariantBase &value)
  {
    if (!value || !value.is_of_type(Glib::Variant<bool>::variant_type()))
      {
        return std::nullopt;
      }

    return Glib::VariantBase::cast_dynamic<Glib::Variant<bool>>(value).get();
  }
} // namespace

LoginSession::LoginSession(std::shared_ptr<IPluginContext> context)
  : context(std::move(context))
{
  TRACE_ENTRY();
  init();
}

LoginSession::~LoginSession()
{
  TRACE_ENTRY();
  manager_signal_connection.disconnect();
  session_properties_connection.disconnect();
}

void
LoginSession::init()
{
  try
    {
      manager_proxy = Gio::DBus::Proxy::create_for_bus_sync(system_bus_type(),
                                                            "org.freedesktop.login1",
                                                            "/org/freedesktop/login1",
                                                            "org.freedesktop.login1.Manager");

      manager_signal_connection = manager_proxy->signal_signal().connect(sigc::mem_fun(*this, &LoginSession::on_manager_signal));
    }
#if GLIBMM_CHECK_VERSION(2, 68, 0)
  catch (const std::exception &e)
    {
      spdlog::warn("Failed to subscribe to events from Login manager: {}", e.what());
      return;
    }
#else
  catch (const Glib::Exception &e)
    {
      spdlog::warn("Failed to subscribe to events from Login manager: {}", std::string(e.what()));
      return;
    }
#endif

  init_session_monitor();
}

void
LoginSession::init_session_monitor()
{
  if (!manager_proxy || manager_proxy->get_name_owner().empty())
    {
      return;
    }

  const auto session_path = resolve_session_path();
  if (!session_path)
    {
      spdlog::debug("No active logind graphical session found for lock monitoring");
      return;
    }

  try
    {
      session_proxy = Gio::DBus::Proxy::create_for_bus_sync(system_bus_type(),
                                                            "org.freedesktop.login1",
                                                            *session_path,
                                                            "org.freedesktop.login1.Session");

      session_properties_connection = session_proxy->signal_properties_changed().connect(
        sigc::mem_fun(*this, &LoginSession::on_session_properties_changed));

      spdlog::info("Monitoring logind session lock state: {}", *session_path);
      spdlog::default_logger()->flush();

      Glib::VariantBase initial_locked_hint;
      session_proxy->get_cached_property(initial_locked_hint, "LockedHint");
      if (const auto initial_locked = extract_bool_property(initial_locked_hint); initial_locked)
        {
          update_locked_state(*initial_locked);
        }
    }
#if GLIBMM_CHECK_VERSION(2, 68, 0)
  catch (const std::exception &e)
    {
      spdlog::warn("Failed to subscribe to lock events from logind session {}: {}", *session_path, e.what());
    }
#else
  catch (const Glib::Exception &e)
    {
      spdlog::warn("Failed to subscribe to lock events from logind session {}: {}", *session_path, std::string(e.what()));
    }
#endif
}

std::optional<std::string>
LoginSession::resolve_session_path() const
{
  if (const char *session_id = std::getenv("XDG_SESSION_ID"); session_id != nullptr && session_id[0] != '\0')
    {
      try
        {
          auto args = Glib::VariantContainerBase::create_tuple(Glib::Variant<Glib::ustring>::create(session_id));
          auto reply = manager_proxy->call_sync("GetSession", args);
          if (auto path = extract_session_path_from_reply(reply); path)
            {
              return path;
            }
        }
#if GLIBMM_CHECK_VERSION(2, 68, 0)
      catch (const std::exception &e)
        {
          spdlog::debug("Failed to resolve logind session via XDG_SESSION_ID: {}", e.what());
        }
#else
      catch (const Glib::Exception &e)
        {
          spdlog::debug("Failed to resolve logind session via XDG_SESSION_ID: {}", std::string(e.what()));
        }
#endif
    }

  try
    {
      auto args = Glib::VariantContainerBase::create_tuple(Glib::Variant<uint32_t>::create(0));
      auto reply = manager_proxy->call_sync("GetSessionByPID", args);
      if (auto path = extract_session_path_from_reply(reply); path)
        {
          return path;
        }
    }
#if GLIBMM_CHECK_VERSION(2, 68, 0)
  catch (const std::exception &e)
    {
      spdlog::debug("Failed to resolve logind session via GetSessionByPID: {}", e.what());
    }
#else
  catch (const Glib::Exception &e)
    {
      spdlog::debug("Failed to resolve logind session via GetSessionByPID: {}", std::string(e.what()));
    }
#endif

  // Processes started under systemd --user sit outside any login1 session scope,
  // so GetSessionByPID fails and we fall back to the user's primary display session.
  try
    {
      auto user_proxy = Gio::DBus::Proxy::create_for_bus_sync(system_bus_type(),
                                                              "org.freedesktop.login1",
                                                              "/org/freedesktop/login1/user/self",
                                                              "org.freedesktop.login1.User");

      if (user_proxy)
        {
          Glib::VariantBase display_property;
          user_proxy->get_cached_property(display_property, "Display");
          if (auto path = extract_display_session_path(display_property); path)
            {
              return path;
            }
        }
    }
#if GLIBMM_CHECK_VERSION(2, 68, 0)
  catch (const std::exception &e)
    {
      spdlog::debug("Failed to resolve logind session via user Display property: {}", e.what());
    }
#else
  catch (const Glib::Exception &e)
    {
      spdlog::debug("Failed to resolve logind session via user Display property: {}", std::string(e.what()));
    }
#endif

  return std::nullopt;
}

std::optional<std::string>
LoginSession::extract_session_path_from_reply(const Glib::VariantContainerBase &reply)
{
  if (!reply || reply.get_n_children() < 1)
    {
      return std::nullopt;
    }

  Glib::VariantBase path_variant;
  reply.get_child(path_variant, 0);
  return extract_valid_object_path(path_variant);
}

std::optional<std::string>
LoginSession::extract_display_session_path(const Glib::VariantBase &display_property)
{
  if (!display_property || !display_property.is_of_type(Glib::VARIANT_TYPE_TUPLE))
    {
      return std::nullopt;
    }

  const auto tuple = Glib::VariantBase::cast_dynamic<Glib::VariantContainerBase>(display_property);
  if (tuple.get_n_children() < 2)
    {
      return std::nullopt;
    }

  Glib::VariantBase path_variant;
  tuple.get_child(path_variant, 1);
  return extract_valid_object_path(path_variant);
}

std::optional<bool>
LoginSession::extract_locked_hint(const Gio::DBus::Proxy::MapChangedProperties &changed_properties)
{
  const auto it = changed_properties.find("LockedHint");
  if (it == changed_properties.end())
    {
      return std::nullopt;
    }

  return extract_bool_property(it->second);
}

void
LoginSession::on_manager_signal(const Glib::ustring &sender,
                                const Glib::ustring &signal_name,
                                const Glib::VariantContainerBase &params)
{
  (void)sender;

  try
    {
      if (signal_name == "PrepareForSleep")
        {
          Glib::Variant<bool> start;
          params.get_child(start);
          auto core = context->get_core();
          if (start.get())
            {
              spdlog::info("Prepare for sleep");
            }
          else
            {
              spdlog::info("Prepare for wakeup");
            }
          spdlog::default_logger()->flush();

          core->set_powersave(start.get());
        }
    }
#if GLIBMM_CHECK_VERSION(2, 68, 0)
  catch (const std::exception &e)
    {
      spdlog::warn("Failed to process event from Login Manager: {}", e.what());
    }
#else
  catch (const Glib::Exception &e)
    {
      spdlog::warn("Failed to process event from Login Manager: {}", std::string(e.what()));
    }
#endif
}

void
LoginSession::on_session_properties_changed(const Gio::DBus::Proxy::MapChangedProperties &changed_properties,
                                            const std::vector<Glib::ustring> &invalidated_properties)
{
  (void)invalidated_properties;

  try
    {
      if (const auto locked_hint = extract_locked_hint(changed_properties); locked_hint)
        {
          update_locked_state(*locked_hint);
        }
    }
#if GLIBMM_CHECK_VERSION(2, 68, 0)
  catch (const std::exception &e)
    {
      spdlog::warn("Failed to process session properties event from Login Manager: {}", e.what());
    }
#else
  catch (const Glib::Exception &e)
    {
      spdlog::warn("Failed to process session properties event from Login Manager: {}", std::string(e.what()));
    }
#endif
}

void
LoginSession::update_locked_state(bool new_locked)
{
  if (new_locked == locked)
    {
      return;
    }

  locked = new_locked;
  if (locked)
    {
      spdlog::info("Session locked");
    }
  else
    {
      spdlog::info("Session unlocked");
    }
  spdlog::default_logger()->flush();

  auto toolkit = context->get_toolkit();
  if (!toolkit)
    {
      return;
    }

  toolkit->signal_session_idle_changed()(locked);
  if (!locked)
    {
      toolkit->signal_session_unlocked()();
    }
}
