// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>

#include "rpc/Duration.hh"
#include "rpc/RpcException.hh"

using namespace std::chrono_literals;

TEST(Duration, RetainsSeconds)
{
  EXPECT_EQ(rpc::parse_duration("2m"), 2min);
  EXPECT_EQ(rpc::parse_duration("1h 2m 3s"), 1h + 2min + 3s);
}

TEST(Duration, RejectsOverflowBeforeNarrowingToMinutes)
{
  // A 32-bit conversion before validation would wrap this to two minutes.
  EXPECT_THROW(rpc::parse_duration("4294967298m"), rpc::RpcException);
  EXPECT_THROW(rpc::parse_duration("2147483647m 1m"), rpc::RpcException);
}
