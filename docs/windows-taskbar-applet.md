# Windows taskbar applet

The taskbar applet shows Workrave timers in unused space on the primary Windows
taskbar.

## Enable and configure

Open **Preferences > User interface > Applet > Taskbar** and enable
**Show timers in taskbar**.

The **Applet** tab also lets you choose how timers are grouped, how often grouped
timers cycle, and which timers are shown. Existing applet settings are retained.

Use **Taskbar position** to choose where the applet appears.

- **Rightmost available space** is the default and usually puts the timers near
  the notification area.
- **Leftmost available space** can keep the timers at the left edge when
  Windows 11 centers application icons.
- **Before application icons** and **After application icons** place the timers
  as close to that side of the icon group as available space allows. The applet
  hides when that side has no room or the group cannot be located.
- **Manual** lets you set an **Offset from left (%)** or move the applet
  directly on the taskbar.

To move it, right-click the applet and choose **Move**. Move the pointer along
the taskbar and left-click to place it. You can also drag and release. The
applet snaps to available space and saves the position in **Manual** mode.
Press **Esc** or right-click to cancel.

## Display and interaction

- Timers are stacked vertically, with the same break icons as the main window.
- The display follows the Windows taskbar’s light or dark appearance.
  Progress bars use blue for active time, green for idle time and orange for
  overdue time.
- Suspended and quiet modes have markers beside the times and labels in the tooltip.
- Left-click opens the status window.
- Middle-click cycles grouped timers.
- Right-click opens Workrave's menu.
- Hover over the applet to see timer names and the current mode.

Light mode uses black text on a beige background. Dark mode uses a dark
background with light text; text over coloured progress bars stays black.
Workrave’s own appearance setting does not affect the applet. Windows theme
changes take effect without restarting Workrave. Windows high contrast mode
uses the system colours.

## Limitations

The applet supports the primary horizontal Windows 10/11 taskbar.

If there is not enough free space, the applet hides and reappears when space
becomes available. It also reconnects after Windows Explorer restarts.

Custom GTK CSS colours and Qt status-window styles do not apply to the taskbar
applet.
