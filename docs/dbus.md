# Workrave 1.11 D-Bus reference

Workrave uses the desktop user's **session bus**. The GTK application owns
`org.workrave.Workrave`. The examples below use that destination and require a
running D-Bus-enabled build. The 1.11 Qt backend registers object paths on its
session-bus connection but lacks registration for that well-known name.

| Interface | Object path | Availability |
| --- | --- | --- |
| `org.workrave.CoreInterface` | `/org/workrave/Workrave/Core` | Both cores. The original core includes timer and break methods here. |
| `org.workrave.ConfigInterface` | `/org/workrave/Workrave/Core` | Both cores |
| `org.workrave.ControlInterface` | `/org/workrave/Workrave/UI` | Both cores |
| `org.workrave.AppletInterface` | `/org/workrave/Workrave/UI` | When the D-Bus applet provider is active |
| `org.workrave.BreakInterface` | `/org/workrave/Workrave/Break/<name>` | CoreNext only. See the method limitation below. |
| `org.workrave.DebugInterface` | `/org/workrave/Workrave/Debug` | Original core with `HAVE_TESTS` |

The tables list arguments in wire order, with their D-Bus types in parentheses. `s` is a
string, `b` a boolean, `i` a signed 32-bit integer, `u` an unsigned 32-bit
integer, `x` a signed 64-bit integer, `d` a double, and `y` a byte. A dash
means the method has no arguments or returns no values.

Inspect the interfaces available in your build and watch for emitted signals.

```sh
gdbus introspect --session --dest org.workrave.Workrave \
  --object-path /org/workrave/Workrave/Core

gdbus monitor --session --dest org.workrave.Workrave
```

## CoreInterface

| Method | In | Out | Behavior |
| --- | --- | --- | --- |
| `SetOperationMode` | `mode (s)` | — | Set the regular operation mode and clear any scheduled reset. |
| `SetOperationModeFor` | `mode (s), duration (s)` | — | Set the operation mode for a fixed duration, then return to normal. |
| `SetOperationModeUntilNextDay` | `mode (s)` | — | Set the operation mode until the daily limit resets. |
| `GetOperationMode` | — | `mode (s)` | Read the regular mode selected by the user or a client. Temporary system overrides can change the effective mode. |
| `SetUsageMode` | `mode (s)` | — | Set normal or reading mode. |
| `GetUsageMode` | — | `mode (s)` | Read the usage mode. |
| `ReportActivity` | `who (s), act (b)` | — | On the original core, `true` reports activity for the named source for about 10 seconds. `false` clears that source. CoreNext accepts the call as a no-op. |
| `IsActive` | — | `value (b)` | Read whether Workrave currently considers the user active. |

Operation modes are `normal`, `quiet`, and `suspended`. Quiet mode keeps
tracking time while suppressing automatic breaks. Suspended mode pauses
activity monitoring. Usage modes are `normal` and `reading`. Reading mode
lets timers advance without keyboard or mouse activity.

For `SetOperationModeFor`, a bare number means minutes. The duration string
also accepts `h`, `m`, and `s` suffixes, as in `90m`, `1h30m`, or
`1h 30m`. Workrave truncates the total to whole minutes. Use at least one
minute for a scheduled reset. Zero whole minutes leaves the mode in effect
without a deadline. Use `SetOperationModeUntilNextDay` for the daily reset.

```sh
gdbus call --session --dest org.workrave.Workrave \
  --object-path /org/workrave/Workrave/Core \
  --method org.workrave.CoreInterface.SetOperationModeFor quiet 30m

gdbus call --session --dest org.workrave.Workrave \
  --object-path /org/workrave/Workrave/Core \
  --method org.workrave.CoreInterface.SetOperationModeUntilNextDay suspended
```

### Timer and break methods on the original core

Pass one of the timer IDs `microbreak`, `restbreak`, or `dailylimit`.

| Method | In | Out | Behavior |
| --- | --- | --- | --- |
| `IsTimerRunning` | `timer_id (s)` | `value (b)` | Check whether the timer is running. |
| `GetTimerIdle` | `timer_id (s)` | `value (i)` | Timer's elapsed idle time in seconds. |
| `GetTimerElapsed` | `timer_id (s)` | `value (i)` | Timer's elapsed time in seconds. |
| `GetTimerRemaining` | `timer_id (s)` | `value (i)` | Seconds remaining until the limit, floored at zero. Returns `-1` when the limit is disabled. |
| `GetTimerOverdue` | `timer_id (s)` | `value (i)` | Total overdue time in seconds. |
| `GetTime` | — | `value (i)` | Workrave's wall-clock time in Unix seconds, returned as a signed 32-bit integer. |
| `GetBreakState` | `timer_id (s)` | `stage (s)` | `none` for idle or snoozed, `prelude` for a warning, `break` while a break is in progress, or an empty string while delayed. |
| `PostponeBreak` | `timer_id (s)` | — | Ask Workrave to postpone the selected break. |
| `SkipBreak` | `timer_id (s)` | — | Ask Workrave to skip the selected break. |

```sh
gdbus call --session --dest org.workrave.Workrave \
  --object-path /org/workrave/Workrave/Core \
  --method org.workrave.CoreInterface.GetTimerRemaining microbreak
```

### Core signals

| Signal | Payload | Availability and meaning |
| --- | --- | --- |
| `OperationModeChanged` | `mode (s)` | Both cores. The regular operation mode changed. |
| `UsageModeChanged` | `mode (s)` | Both cores. The usage mode changed. |
| `MicrobreakChanged` | `progress (s)` | Original core. The microbreak stage changed. |
| `RestbreakChanged` | `progress (s)` | Original core. The rest break stage changed. |
| `DailylimitChanged` | `progress (s)` | Original core. The daily limit stage changed. |
| `BreakPostponed` | `timer_id (s)` | Original core. A break was postponed. |
| `BreakSkipped` | `timer_id (s)` | Original core. A break was skipped. |

The three stage-change signals send `none`, `prelude`, or `break`.
The delayed stage produces no stage-change signal.

## ConfigInterface

Use slash-separated Workrave setting keys, for example
`timers/micro_pause/limit` (seconds) or `breaks/rest_break/enabled` (boolean).
Check `found` in the reply before using the returned value. The reply order
differs for `GetString`.

| Method | In | Out | Behavior |
| --- | --- | --- | --- |
| `SetString` | `key (s), value (s)` | — | Write a string setting. |
| `SetInt` | `key (s), value (i)` | — | Write a signed 32-bit integer setting. |
| `SetInt64` | `key (s), value (x)` | — | Write a signed 64-bit integer setting. CoreNext only. |
| `SetBool` | `key (s), value (b)` | — | Write a boolean setting. |
| `SetDouble` | `key (s), value (d)` | — | Write a double setting. |
| `GetString` | `key (s)` | `found (b), value (s)` | Read a string setting. |
| `GetInt` | `key (s)` | `value (i), found (b)` | Read a signed 32-bit integer setting. |
| `GetBool` | `key (s)` | `value (b), found (b)` | Read a boolean setting. |
| `GetDouble` | `key (s)` | `value (d), found (b)` | Read a double setting. |

```sh
gdbus call --session --dest org.workrave.Workrave \
  --object-path /org/workrave/Workrave/Core \
  --method org.workrave.ConfigInterface.GetInt timers/micro_pause/limit
```

Examples of valid keys and their types are in the
[core GSettings schema](../libs/core/src/org.workrave.gschema.xml.in) and
[GUI GSettings schema](../ui/app/org.workrave.gui.gschema.xml.in).

## ControlInterface

All methods have an empty reply.

| Method | In | Behavior |
| --- | --- | --- |
| `OpenMain` | — | Open the main window. |
| `Preferences` | — | Open Preferences. |
| `SetOperationMode` | `mode (s)` | Reserved stub. Use `org.workrave.CoreInterface.SetOperationMode`. |
| `ReadingMode` | `show (b)` | Enable (`true`) or disable (`false`) reading mode. |
| `Statistics` | — | Open the statistics window. |
| `Exercises` | — | Open the exercises window. |
| `RestBreak` | — | Request an immediate rest break through the menu action. |
| `Quit` | — | Quit Workrave. |
| `About` | — | Open the About dialog. |

```sh
gdbus call --session --dest org.workrave.Workrave \
  --object-path /org/workrave/Workrave/UI \
  --method org.workrave.ControlInterface.OpenMain
```

## AppletInterface

Panel applets use this interface to display Workrave's timers and menus.

| Method | In | Out | Behavior |
| --- | --- | --- | --- |
| `Embed` | `enabled (b), sender (s)` | — | Set whether a panel applet is embedded. Pass the applet's session-bus name so Workrave can track its presence. |
| `Command` | `command (i)` | — | Activate the item identified by a command number from the menu. |
| `MenuAction` | `action (s)` | — | Activate the item identified by an action string from the menu. |
| `ButtonClicked` | `button (u)` | — | Request a cycle of the displayed timers. |
| `GetMenu` | — | `menuitems (a(sssuyy))` | Return the current menu as a flat array of items. |
| `GetTrayIconEnabled` | — | `enabled (b)` | Read whether the applet icon is enabled. |

| Signal | Payload | Meaning |
| --- | --- | --- |
| `TimersUpdated` | `micro ((siuuuuuu)), rest ((siuuuuuu)), daily ((siuuuuuu))` | Updated timer display data for microbreak, rest break, and daily limit, in that order. |
| `MenuUpdated` | `menuitems (a(sssuyy))` | The menu was rebuilt. |
| `MenuItemUpdated` | `menuitem ((sssuyy))` | A single menu item changed. |
| `TrayIconUpdated` | `enabled (b)` | Applet icon setting as reported by the provider. |

A timer struct contains the display text and timer ID in display-slot order,
then the secondary and primary bar data. Each bar has a color ID, current
value, and maximum. Timer IDs `0`, `1`, and `2` represent microbreak, rest
break, and daily limit. `-1` marks an unused slot. Color IDs `0` through
`5` mean active, inactive, overdue, inactive over active, inactive over
overdue, and background.

A menu item struct contains the label, dynamic label, action string, command
number, item type, and flags. Types `1` through `8` are submenu start,
submenu end, radio group start, radio group end, action, checkbox, radio
button, and separator. Flag bit `1` marks a checked item and bit `2` marks
a visible item.

## BreakInterface (CoreNext)

CoreNext declares this interface on three per-break paths ending in
`/Break/micro_pause`, `/Break/rest_break`, and `/Break/daily_limit`, under
`/org/workrave/Workrave`. The path selects the timer for each call.

In 1.11 the registration passes a `BreakDBus` object to handlers that expect
a `Break` object. The methods below describe the declared protocol. The
binding mismatch makes these calls unsafe in that build.
[Registration](../libs/corenext/src/BreakDBus.cc) ·
[Interface definition](../libs/corenext/src/workrave-service.xml)

| Method | In | Out | Declared behavior |
| --- | --- | --- | --- |
| `IsTimerRunning` | — | `value (b)` | Check whether the selected timer is running. |
| `GetTimerIdle` | — | `value (i)` | Elapsed idle time in seconds. |
| `GetTimerElapsed` | — | `value (i)` | Elapsed timer time in seconds. |
| `GetTimerRemaining` | — | `value (i)` | Seconds until the limit, floored at zero, or `-1` for a disabled limit. |
| `GetTimerOverdue` | — | `value (i)` | Total overdue time in seconds. |
| `PostponeBreak` | — | — | Postpone the selected break. |
| `SkipBreak` | — | — | Skip the selected break. |
| `GetBreakState` | — | `state (s)` | Read the break stage using the same strings as the original core. |

| Signal | Payload | Meaning |
| --- | --- | --- |
| `BreakStateChanged` | `state (s)` | The break stage changed to `none`, `prelude`, or `break`. |
| `BreakEvent` | `event (s)` | A break lifecycle event occurred. |

`BreakEvent` values are `show_prelude`, `show_break`, `show_break_forced`,
`break_start`, `break_idle`, `break_stop`, `break_ignored`,
`break_postponed`, `break_skipped`, and `break_taken`.

## DebugInterface

| Method | In | Out | Behavior |
| --- | --- | --- | --- |
| `Quit` | — | — | Stub in builds with tests enabled. Use `org.workrave.ControlInterface.Quit` to exit. |

## Desktop integrations

The Workrave GNOME Shell extension for GNOME 45 and later exports
`org.workrave.Preludes` at `/org/workrave/Workrave/Preludes` under the
session-bus name `org.workrave.GnomeShellApplet`. The GTK client uses it to
render break warnings. Every method on this interface has an empty reply.
[Extension interface](../ui/applets/gnome-shell-45/src/prelude_manager.js)

| Method | In | Behavior |
| --- | --- | --- |
| `Init` | `prelude_icon (s), prelude_sad_icon (s), warn_color (s), alert_color (s)` | Initialize warning windows with the supplied icons and colors. |
| `Terminate` | — | Remove the warning windows and clear initialization state. |
| `Start` | `text (s)` | Show the warning with the supplied text. |
| `Stop` | — | Hide the warning. |
| `Refresh` | — | Refresh the displayed warning. |
| `SetProgress` | `value (i), max_value (i)` | Update the progress bar. |
| `SetStage` | `stage (s)` | Update the warning stage. |
| `SetProgressText` | `text (s)` | Update the progress label. |

The optional GTK indicator menu at `/org/workrave/Workrave/Menu` uses the
`com.canonical.dbusmenu` protocol from libdbusmenu. AppIndicator builds also
let the indicator library publish its own menu. Introspect the active desktop
endpoint for the library-provided methods and signals.
[Indicator menu](../ui/app/toolkits/gtkmm/platforms/unix/DbusMenu.cc) ·
[AppIndicator integration](../ui/app/toolkits/gtkmm/platforms/unix/AppIndicatorMenu.cc)

The Workrave service bindings are generated from the
[original core](../libs/core/src/workrave-service.xml),
[CoreNext](../libs/corenext/src/workrave-service.xml), and
[GUI](../ui/app/workrave-gui.xml) interface definitions.
