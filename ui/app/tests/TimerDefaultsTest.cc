// SPDX-License-Identifier: GPL-3.0-or-later

#include "config.h"

#include <gtest/gtest.h>

#include "config/ConfiguratorFactory.hh"
#include "config/SettingCache.hh"
#include "core/CoreConfig.hh"
#include "ui/GUIConfig.hh"
#include "ui/TimerPreferences.hh"

using namespace workrave;
using namespace workrave::config;

namespace
{
  class TimerDefaults : public testing::Test
  {
  protected:
    void SetUp() override
    {
      CoreConfig::init(config);
      GUIConfig::init(config);
    }

    void customize_timers()
    {
      for (auto id: timers)
        {
          CoreConfig::timer_reset_pred(id).set("day/6:00");
          CoreConfig::timer_limit(id).set(123);
          CoreConfig::timer_auto_reset(id).set(42);
          CoreConfig::timer_snooze(id).set(17);
          CoreConfig::break_max_preludes(id).set(-1);
          CoreConfig::break_enabled(id).set(false);
          GUIConfig::break_ignorable(id).set(false);
          GUIConfig::break_skippable(id).set(false);
        }
      CoreConfig::break_quiet_mode(BREAK_ID_MICRO_BREAK).set(true);
      GUIConfig::break_exercises(BREAK_ID_REST_BREAK).set(7);
      GUIConfig::break_auto_natural(BREAK_ID_REST_BREAK).set(true);
      GUIConfig::break_enable_shutdown(BREAK_ID_REST_BREAK).set(false);
      GUIConfig::break_enable_shutdown(BREAK_ID_DAILY_LIMIT).set(false);
      CoreConfig::timer_daily_limit_use_micro_break_activity().set(true);
    }

    void TearDown() override
    {
      SettingCache::reset();
    }

    void check_restore(BreakId selected, int limit, int duration, int snooze)
    {
      customize_timers();
      workrave::ui::restore_timer_defaults(selected);

      for (auto id: timers)
        {
          SCOPED_TRACE(CoreConfig::get_break_name(id));
          const bool reset = id == selected;
          EXPECT_EQ(CoreConfig::timer_reset_pred(id)(), "day/6:00");
          EXPECT_EQ(CoreConfig::timer_limit(id)(), reset ? limit : 123);
          EXPECT_EQ(CoreConfig::timer_auto_reset(id)(), reset ? duration : 42);
          EXPECT_EQ(CoreConfig::timer_snooze(id)(), reset ? snooze : 17);
          EXPECT_EQ(CoreConfig::break_max_preludes(id)(), reset ? 3 : -1);
          EXPECT_EQ(CoreConfig::break_enabled(id)(), reset);
          EXPECT_EQ(GUIConfig::break_ignorable(id)(), reset);
          EXPECT_EQ(GUIConfig::break_skippable(id)(), reset);
        }

      const bool rest = selected == BREAK_ID_REST_BREAK;
      EXPECT_EQ(GUIConfig::break_exercises(BREAK_ID_REST_BREAK)(), rest ? 3 : 7);
      EXPECT_EQ(GUIConfig::break_auto_natural(BREAK_ID_REST_BREAK)(), !rest);
      EXPECT_EQ(CoreConfig::timer_daily_limit_use_micro_break_activity()(), selected != BREAK_ID_DAILY_LIMIT);
      EXPECT_EQ(CoreConfig::break_quiet_mode(BREAK_ID_MICRO_BREAK)(), selected != BREAK_ID_MICRO_BREAK);
      EXPECT_EQ(GUIConfig::break_enable_shutdown(BREAK_ID_REST_BREAK)(), rest);
#if defined(HAVE_APP_QT)
      EXPECT_EQ(GUIConfig::break_enable_shutdown(BREAK_ID_DAILY_LIMIT)(), selected == BREAK_ID_DAILY_LIMIT);
#else
      EXPECT_FALSE(GUIConfig::break_enable_shutdown(BREAK_ID_DAILY_LIMIT)());
#endif
    }

    IConfigurator::Ptr config = ConfiguratorFactory::create(ConfigFileFormat::Ini);
    static constexpr BreakId timers[] = {BREAK_ID_MICRO_BREAK, BREAK_ID_REST_BREAK, BREAK_ID_DAILY_LIMIT};
  };

  TEST_F(TimerDefaults, MissingKeysUseTheSameDefaultsAsStartup)
  {
    auto &limit = CoreConfig::timer_limit(BREAK_ID_REST_BREAK);
    auto &exercises = GUIConfig::break_exercises(BREAK_ID_REST_BREAK);
    int stored = 0;
    ASSERT_TRUE(config->get_value(limit.key(), stored));
    EXPECT_EQ(stored, 45 * 60);
    ASSERT_TRUE(config->get_value(exercises.key(), stored));
    EXPECT_EQ(stored, 3);

    config->remove_key(limit.key());
    config->remove_key(exercises.key());
    EXPECT_EQ(limit(), 45 * 60);
    EXPECT_EQ(exercises(), 3);
    EXPECT_EQ(GUIConfig::break_exercises(BREAK_ID_DAILY_LIMIT)(), 0);
    EXPECT_EQ(CoreConfig::timer_reset_pred(BREAK_ID_DAILY_LIMIT)(), "day/4:00");
  }

  TEST_F(TimerDefaults, CoreAndGuiRestoreTheirOwnSettings)
  {
    constexpr auto id = BREAK_ID_REST_BREAK;
    customize_timers();
    GUIConfig::restore_break_defaults(id);
    EXPECT_EQ(GUIConfig::break_exercises(id)(), 3);
    EXPECT_EQ(CoreConfig::timer_limit(id)(), 123);

    GUIConfig::break_exercises(id).set(9);
    CoreConfig::restore_timer_defaults(id);
    EXPECT_EQ(CoreConfig::timer_limit(id)(), 45 * 60);
    EXPECT_EQ(GUIConfig::break_exercises(id)(), 9);
  }

  TEST_F(TimerDefaults, StartupPreservesPreferencesAndMigratesCombinedSkipOption)
  {
    constexpr auto id = BREAK_ID_MICRO_BREAK;
    GUIConfig::break_ignorable(id).set(false);
    config->remove_key(GUIConfig::break_skippable(id).key());
    CoreConfig::timer_snooze(id).set(21);
    CoreConfig::init(config);
    GUIConfig::init(config);
    EXPECT_EQ(CoreConfig::timer_snooze(id)(), 21);
    EXPECT_FALSE(GUIConfig::break_ignorable(id)());
    EXPECT_FALSE(GUIConfig::break_skippable(id)());

    GUIConfig::break_skippable(id).set(true);
    GUIConfig::init(config);
    EXPECT_TRUE(GUIConfig::break_skippable(id)());
    EXPECT_FALSE(GUIConfig::break_ignorable(id)());
  }

  TEST_F(TimerDefaults, RestoresOnlyMicroBreak)
  {
    check_restore(BREAK_ID_MICRO_BREAK, 3 * 60, 30, 150);
  }

  TEST_F(TimerDefaults, RestoresOnlyRestBreak)
  {
    check_restore(BREAK_ID_REST_BREAK, 45 * 60, 10 * 60, 180);
  }

  TEST_F(TimerDefaults, RestoresOnlyDailyLimit)
  {
    // The daily limit page has no duration control, so keep its existing value.
    check_restore(BREAK_ID_DAILY_LIMIT, 4 * 60 * 60, 42, 20 * 60);
  }
} // namespace
