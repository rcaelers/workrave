// SPDX-License-Identifier: GPL-3.0-or-later

#ifdef HAVE_CONFIG_H
#  include "config.h"
#endif

#include <optional>
#include <string>
#include <vector>

#include <glibmm/init.h>
#include <gtest/gtest.h>

#include "LoginSession.hh"

namespace
{
  class LoginSessionTest : public testing::Test
  {
  protected:
    static void SetUpTestSuite()
    {
      Glib::init();
    }
  };

  TEST_F(LoginSessionTest, ExtractsValidSessionPathFromReply)
  {
    auto reply = Glib::VariantContainerBase::create_tuple(
      Glib::Variant<Glib::DBusObjectPathString>::create("/org/freedesktop/login1/session/_32"));

    EXPECT_EQ(LoginSession::extract_session_path_from_reply(reply),
              std::optional<std::string>{"/org/freedesktop/login1/session/_32"});
  }

  TEST_F(LoginSessionTest, RejectsInvalidSessionPathReplies)
  {
    auto root_reply = Glib::VariantContainerBase::create_tuple(Glib::Variant<Glib::DBusObjectPathString>::create("/"));
    EXPECT_EQ(LoginSession::extract_session_path_from_reply(root_reply), std::nullopt);

    auto string_reply = Glib::VariantContainerBase::create_tuple(
      Glib::Variant<Glib::ustring>::create("/org/freedesktop/login1/session/_32"));
    EXPECT_EQ(LoginSession::extract_session_path_from_reply(string_reply), std::nullopt);

    EXPECT_EQ(LoginSession::extract_session_path_from_reply(Glib::VariantContainerBase{}), std::nullopt);
  }

  TEST_F(LoginSessionTest, ExtractsValidDisplaySessionPath)
  {
    std::vector<Glib::VariantBase> fields{
      Glib::Variant<Glib::ustring>::create("2"),
      Glib::Variant<Glib::DBusObjectPathString>::create("/org/freedesktop/login1/session/_32"),
    };
    auto display = Glib::VariantContainerBase::create_tuple(fields);

    EXPECT_EQ(LoginSession::extract_display_session_path(display),
              std::optional<std::string>{"/org/freedesktop/login1/session/_32"});
  }

  TEST_F(LoginSessionTest, RejectsEmptyOrMalformedDisplayProperty)
  {
    std::vector<Glib::VariantBase> empty_display_fields{
      Glib::Variant<Glib::ustring>::create(""),
      Glib::Variant<Glib::DBusObjectPathString>::create("/"),
    };
    auto empty_display = Glib::VariantContainerBase::create_tuple(empty_display_fields);
    EXPECT_EQ(LoginSession::extract_display_session_path(empty_display), std::nullopt);

    auto single_field = Glib::VariantContainerBase::create_tuple(
      Glib::Variant<Glib::DBusObjectPathString>::create("/org/freedesktop/login1/session/_32"));
    EXPECT_EQ(LoginSession::extract_display_session_path(single_field), std::nullopt);

    auto non_tuple = Glib::Variant<Glib::ustring>::create("/org/freedesktop/login1/session/_32");
    EXPECT_EQ(LoginSession::extract_display_session_path(non_tuple), std::nullopt);

    EXPECT_EQ(LoginSession::extract_display_session_path(Glib::VariantBase{}), std::nullopt);
  }

  TEST_F(LoginSessionTest, ExtractsLockedHintFromChangedProperties)
  {
    Gio::DBus::Proxy::MapChangedProperties locked_props;
    locked_props["LockedHint"] = Glib::Variant<bool>::create(true);
    EXPECT_EQ(LoginSession::extract_locked_hint(locked_props), std::optional<bool>{true});

    Gio::DBus::Proxy::MapChangedProperties unlocked_props;
    unlocked_props["LockedHint"] = Glib::Variant<bool>::create(false);
    EXPECT_EQ(LoginSession::extract_locked_hint(unlocked_props), std::optional<bool>{false});

    Gio::DBus::Proxy::MapChangedProperties unrelated_props;
    unrelated_props["IdleHint"] = Glib::Variant<bool>::create(true);
    EXPECT_EQ(LoginSession::extract_locked_hint(unrelated_props), std::nullopt);

    Gio::DBus::Proxy::MapChangedProperties wrong_type_props;
    wrong_type_props["LockedHint"] = Glib::Variant<Glib::ustring>::create("true");
    EXPECT_EQ(LoginSession::extract_locked_hint(wrong_type_props), std::nullopt);
  }
} // namespace
