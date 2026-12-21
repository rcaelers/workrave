// Copyright (C) 2026 Rob Caelers <robc@krandor.nl>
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

#include "ui/SoundTheme.hh"
#include "config/ConfiguratorFactory.hh"

#include <cstdlib>
#include <filesystem>
#include <stdexcept>

using namespace workrave::config;

int
main(int argc, char **argv)
{
  if (argc != 3)
    {
      return EXIT_FAILURE;
    }
  const auto appdir = std::filesystem::canonical(argv[1]);
  const auto sounds = appdir / "usr/share/sounds/workrave";
  const auto custom = std::filesystem::canonical(argv[2]);
  setenv("APPDIR", appdir.c_str(), 1);

  auto config = ConfiguratorFactory::create(ConfigFileFormat::Ini);
  config->set_value("sound/events/break_prelude", "/tmp/.mount_workraOLD/usr/share/sounds/workrave/classic/break-prelude.wav");
  config->set_value("sound/events/break_ignored", custom.string());
  config->set_value("sound/events/exercise_step", "classic/exercise-step.wav");
  config->set_value("sound/events/exercise_ended", "missing/exercise-ended.wav");

  SoundTheme theme(config);
  theme.init();
  auto check = [&](SoundEvent event, const std::string &expected) {
    std::string stored;
    auto key = "sound/events/" + SoundTheme::sound_event_to_id(event);
    if (!config->get_value(key, stored) || stored != expected || theme.get_sound_file(event) != sounds / expected)
      {
        throw std::runtime_error(key + " stored " + stored + " and resolved to " + theme.get_sound_file(event));
      }
  };

  check(SoundEvent::BreakPrelude, "classic/break-prelude.wav");
  check(SoundEvent::BreakIgnored, custom.string());
  check(SoundEvent::ExerciseStep, "classic/exercise-step.wav");
  check(SoundEvent::DailyLimit, "subtle/daily-limit.wav");
  check(SoundEvent::ExerciseEnded, "subtle/exercise-ended.wav");

  theme.activate_theme("classic");
  check(SoundEvent::DailyLimit, "classic/daily-limit.wav");
  if (theme.get_active_theme()->theme_id != "classic")
    {
      throw std::runtime_error("Failed to recognize the selected theme");
    }

  theme.set_sound_file(SoundEvent::BreakPrelude, custom.string());
  check(SoundEvent::BreakPrelude, custom.string());
  theme.set_sound_file(SoundEvent::BreakPrelude, (sounds / "subtle/break-prelude.wav").string());
  check(SoundEvent::BreakPrelude, "subtle/break-prelude.wav");
}
