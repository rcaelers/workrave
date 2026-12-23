// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "config.h"
#include "core/CoreConfig.hh"
#include "ui/GUIConfig.hh"

namespace workrave::ui
{
  inline void restore_timer_defaults(BreakId id)
  {
    if (id == BREAK_ID_MICRO_BREAK)
      {
        CoreConfig::break_quiet_mode(id).restore_default();
      }
    else if (id == BREAK_ID_REST_BREAK)
      {
        GUIConfig::break_enable_shutdown(id).restore_default();
      }
#if defined(HAVE_APP_QT)
    // Only the Quick daily limit page exposes the shutdown option.
    else if (id == BREAK_ID_DAILY_LIMIT)
      {
        GUIConfig::break_enable_shutdown(id).restore_default();
      }
#endif
    GUIConfig::restore_break_defaults(id);
    CoreConfig::restore_timer_defaults(id);
  }
} // namespace workrave::ui
