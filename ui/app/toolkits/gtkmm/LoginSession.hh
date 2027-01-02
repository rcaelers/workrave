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

#ifndef WORKRAVE_UI_LOGIN_SESSION_HH
#define WORKRAVE_UI_LOGIN_SESSION_HH

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <giomm.h>
#include <sigc++/connection.h>

#include "ui/Plugin.hh"

class LoginSession : public Plugin<LoginSession>
{
public:
  using Ptr = std::shared_ptr<LoginSession>;

  explicit LoginSession(std::shared_ptr<IPluginContext> context);
  ~LoginSession() override;

  LoginSession(const LoginSession &) = delete;
  LoginSession &operator=(const LoginSession &) = delete;
  LoginSession(LoginSession &&) = delete;
  LoginSession &operator=(LoginSession &&) = delete;

  void init();

  std::string get_plugin_id() const override
  {
    return "workrave.LoginSession";
  }

  static std::optional<std::string> extract_session_path_from_reply(const Glib::VariantContainerBase &reply);
  static std::optional<std::string> extract_display_session_path(const Glib::VariantBase &display_property);
  static std::optional<bool> extract_locked_hint(const Gio::DBus::Proxy::MapChangedProperties &changed_properties);

private:
  void init_session_monitor();
  std::optional<std::string> resolve_session_path() const;
  void on_manager_signal(const Glib::ustring &sender, const Glib::ustring &signal_name, const Glib::VariantContainerBase &params);
  void on_session_properties_changed(const Gio::DBus::Proxy::MapChangedProperties &changed_properties,
                                     const std::vector<Glib::ustring> &invalidated_properties);
  void update_locked_state(bool new_locked);

private:
  std::shared_ptr<IPluginContext> context;
  Glib::RefPtr<Gio::DBus::Proxy> manager_proxy;
  Glib::RefPtr<Gio::DBus::Proxy> session_proxy;
  sigc::connection manager_signal_connection;
  sigc::connection session_properties_connection;
  bool locked{false};
};

#endif // WORKRAVE_UI_LOGIN_SESSION_HH
