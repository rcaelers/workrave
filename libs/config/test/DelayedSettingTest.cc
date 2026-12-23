// SPDX-License-Identifier: GPL-3.0-or-later

#include "config.h"

#include <gtest/gtest.h>
#include <vector>

#include "Configurator.hh"
#include "IniConfigurator.hh"
#include "SimulatedTime.hh"
#include "XmlConfigurator.hh"
#include "config/Setting.hh"

using namespace workrave::config;
using namespace workrave::utils;

namespace
{
  template<typename Backend>
  class DelayedSetting : public testing::Test
  {
  protected:
    void SetUp() override
    {
      clock->reset();
      TimeSource::sync();
      backend->set_value(limit.key(), 240);
      config->set_delay(limit.key(), 2);
    }

    void expire_delay()
    {
      clock->current_time += 3 * TimeSource::TIME_USEC_PER_SEC;
      TimeSource::sync();
      config->heartbeat();
    }

    SimulatedTime::Ptr clock = SimulatedTime::create();
    Backend *backend = new Backend(); // Owned by Configurator.
    IConfigurator::Ptr config = std::make_shared<Configurator>(backend);
    Setting<int> limit{config, "timers/micro_pause/limit", 180};
  };

  using FileBackends = testing::Types<IniConfigurator, XmlConfigurator>;
  TYPED_TEST_SUITE(DelayedSetting, FileBackends);

  TYPED_TEST(DelayedSetting, InitializationPreservesStoredAndPendingValues)
  {
    this->limit.initialize_default();
    EXPECT_EQ(this->limit(), 240);
    this->limit.set(120);
    this->limit.initialize_default();
    EXPECT_EQ(this->limit(), 120);
    this->expire_delay();
    EXPECT_EQ(this->backend->get_value(this->limit.key(), ConfigType::Int32), ConfigValue{120});
  }

  TYPED_TEST(DelayedSetting, ImmediateWriteSupersedesPendingEdit)
  {
    this->limit.set(120);
    EXPECT_EQ(this->limit(), 120);
    EXPECT_EQ(this->backend->get_value(this->limit.key(), ConfigType::Int32), ConfigValue{240});

    this->limit.restore_default();
    EXPECT_EQ(this->limit(), 180);
    EXPECT_EQ(this->backend->get_value(this->limit.key(), ConfigType::Int32), ConfigValue{180});

    this->expire_delay();
    EXPECT_EQ(this->limit(), 180);
  }

  TYPED_TEST(DelayedSetting, ListenerCanRestoreAnotherPendingSetting)
  {
    Setting<int> duration{this->config, "timers/micro_pause/auto_reset", 30};
    this->config->set_delay(duration.key(), 2);
    Trackable tracker;
    duration.connect(tracker, [this](int) { this->limit.restore_default(); });

    duration.set(45);
    this->limit.set(120);
    this->expire_delay();
    EXPECT_EQ(duration(), 45);
    EXPECT_EQ(this->limit(), 180);
    EXPECT_EQ(this->backend->get_value(this->limit.key(), ConfigType::Int32), ConfigValue{180});
  }

  TYPED_TEST(DelayedSetting, RestoringStoredValueNotifiesListenerOnce)
  {
    this->limit.restore_default();
    Trackable tracker;
    std::vector<int> updates;
    this->limit.connect(tracker, [&](int value) { updates.push_back(value); });

    this->limit.set(120);
    EXPECT_TRUE(updates.empty());
    this->limit.restore_default();
    EXPECT_EQ(updates, std::vector<int>{180});

    this->expire_delay();
    EXPECT_EQ(updates.size(), 1U);
    EXPECT_EQ(this->limit(), 180);
  }
} // namespace
