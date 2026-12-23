# Windows taskbar applet implementation

For setup and usage, see the [user guide](../../../../docs/windows-taskbar-applet.md).

Both the Qt and GTK Windows frontends use the same native Win32 implementation.
The plugin stores taskbar position and manual offset alongside the existing
`gui/applet` settings. The defaults are enabled, with all timers cycling in one
slot at the rightmost available position.

## Hosting and placement

`WindowsTaskbarApplet` is a compiled-in `Plugin<WindowsTaskbarApplet>` with ID
`workrave.WindowsTaskbarApplet`. Its implementation is private to
`ui/app/platforms/windows`; neither toolkit nor the application instantiates or
references it. Static registration makes `PluginRegistry::build()` create it
using `IPluginContext`, and `PluginRegistry::deinit()` destroys it before toolkit
shutdown. The plugin registers and removes the entire Windows Applet preference
panel through `IPreferencesRegistry`, using `PanelDef("ui", "applet", "Applet")`.
Its prefwidgets provide taskbar enablement, position, offset, timer grouping, cycle time and
per-timer visibility, bound to the existing applet settings. The built-in Applet
panel remains unconditional on Linux. On Windows, the registered panel supplies
the tab, without legacy applet, status-icon or toolkit-specific style controls.
The definitions include [generic presentation hints](../../../libs/prefwidgets/Presentation.md)
for illustrated timer grouping, segmented visibility choices and the cycle-time
editor. The application supplies named timer grouping previews and colors; the
prefwidget library contains no timer-specific presentation. Its Qt Quick backend renders the hints,
while GTK currently retains the original controls and labels.

See [PreferencesRegistry](../../PreferencesRegistry.md) for panel contributions,
named insertion sections, error handling and shared-panel ordering.

It implements `ITimerBoxView` and uses `TimerBoxControl`.
Its child window belongs to Workrave and is reparented into `Shell_TrayWnd`
using `SetParent`. Creation uses Explorer's window DPI awareness context;
Workrave's thread DPI context is restored before toolkit calls.
The applet is an opaque layered child window so its GDI drawing has its own
composited surface alongside the Windows 11 taskbar's DirectComposition content.

`TaskbarLayout` queries UI Automation on a windowless COM MTA worker. Each scan
caches control bounds, visibility, control types and automation IDs. The UI
receives geometry, and COM objects stay on the worker. Application buttons
are identified by their automation ID on Windows 11 and by the native task
list on Windows 10. The applet protects the application group, buttons, search
controls, classic taskbar bands and the notification area.

The placement algorithm chooses a fitting position according to the saved
preference. Application-relative modes only consider the selected side of
the app group. Manual mode picks the fitting position closest to the saved
percentage. If discovery fails, geometry is stale, or no gap fits, the applet
hides and retries.

The applet's **Move** menu command previews a manual position while the pointer
moves along the taskbar. The menu observer briefly takes input over the taskbar
so a placement click leaves Explorer's controls alone. A left-click saves the
offset and selects Manual. Escape, a right-click, lost activation or a taskbar
geometry change cancels the preview.
It polls once per second and recreates its child after Explorer restarts. It
does not fall back to a floating or topmost window.

## Native errors and resource ownership

`WindowsImaging.hh` and `WindowsAutomation.hh` provide owning C++ wrappers for
WIC images and cached UI Automation elements. Application code loads images,
reads sizes/bounds and copies pixels using ordinary methods with returned values.
HRESULT checks remain inside these wrappers at the native API boundary;
`std::system_error` preserves the failed operation and original HRESULT.
`WindowsResources.hh` supplies owning factories such as `create_compatible_dc`,
`create_compatible_bitmap`, `create_font` and `create_popup_menu`. These free
functions return RAII handles and throw on failure. `create_dib_section` returns
both the owned bitmap and its pixel buffer. `append_submenu` takes an owned menu,
transfers it to the parent on success and destroys it on failure. The underlying
error checks remain at this API boundary.
`ComApartment` balances successful initialization, including
`S_FALSE`. Icon loading may borrow an existing apartment in another mode without
uninitializing it; the UI Automation worker requires MTA initialization.

COM interfaces use `ComPtr`. Bitmaps, brushes, fonts, icons, drawing contexts and
popup menus have scoped owners. GDI selections are restored before their owned
objects are freed, and `PaintScope` balances `BeginPaint`/`EndPaint` during
unwinding. Parent menus take ownership of submenus only after insertion succeeds.

Icon failures are caught per image and logged; a failed reload retains the
previous usable icon, and other timers still load. A timer without an icon uses
its letter fallback. Scan failures are caught in the worker and publish an
unavailable snapshot; setup errors stop the worker safely. Native event handlers
catch drawing/menu errors after temporary resources have been released.

`windows-resources-test` deliberately throws after allocating native bitmaps and
icons and verifies their release, submenu ownership transfer, GDI selection
restoration and balanced nested COM initialization, including borrowed/different-mode
apartments. The imaging checks decode an actual PNG through the wrappers, exercise a failed pixel copy, and verify that the image
remains usable after failure.

## Current scope

This implementation targets the primary horizontal Windows 10/11 taskbar.
Secondary taskbars, vertical taskbars and private XAML space
reservation are not implemented. The applet uses its own compact text/bar view;
the Qt status window's rings, focus and other styles do not apply. The native
view follows the classic main window's icon-and-bar layout and default palette;
custom GTK CSS colours are not read by the taskbar applet.
The palette follows the Windows system appearance, read from
`SystemUsesLightTheme`, independently of Workrave's appearance and Windows app
mode. Light mode uses beige and black; dark mode uses a dark background and light
text, keeping black text over coloured progress fills. Native theme notifications
invalidate the applet immediately. Windows high contrast mode uses the system
colours.

Taskbar hosting is dependent on Explorer's implementation. UI Automation can
miss custom-drawn controls from other taskbar modifications. Occupancy can change
between scans, so an overlap can persist until the next geometry update. No
Windows build is considered supported solely because compilation succeeds.

## Verification

`taskbar-placement-test` is registered with CTest when `WITH_TESTS=ON`. It checks
known layouts and compares 20,000 deterministic randomized layouts against an
independent pixel-by-pixel placement oracle. It is portable and can run under
sanitizers without Windows.

Before shipping, test on a real Windows desktop:

1. Enable/disable through **User interface > Applet > Taskbar**, restart Workrave,
   and verify persistence. Check that the menu no longer has an applet toggle.
2. Check all three timers, overdue values, idle-reset progress, grouping,
   cycling, hidden/disabled breaks, quiet mode and suspended mode.
3. Exercise left/middle/right clicks, hover, menu dismissal and Quit.
4. Check each placement mode with left-aligned and centered icons. Use
   **Move** to preview a position, cancel with Escape or a right-click, then
   place the applet and restart Workrave to check persistence. Switch
   light/dark themes, high contrast and taskbar sizes.
5. Open enough applications to crowd the bar; check hiding and recovery without
   covering taskbar controls. On Windows 10, check with visible notification
   icons and classic toolbars. Also test the Widgets button and taskbar auto-hide.
6. Restart Explorer and verify recovery without restarting Workrave.
7. Change primary monitor, resolution and DPI (100%, 150%, 200%), including
   monitors with negative coordinates. Confirm the main and break windows keep
   their original DPI behaviour.
8. Quit with the applet both enabled and disabled, including during a provider
   timeout. Check that no worker, tooltip or child window remains.

The Qt host registers preview assets in `PreferencePresentations.qml`. Grouping
geometry lives in `TimerGroupingPreview.qml`; display-style geometry lives in
`TimerStylePreview.qml`. Both built-in pages and prefwidget cards resolve these
assets through the library's generic `PreviewRegistry`. For example, a choice
can reference `workrave.timer-style.rings` to reuse the status-window preview.
This does not add support for that style to the native taskbar renderer.

The entire grouping control is registered as `workrave.timer-grouping` and
implemented by `TimerPlacementPicker.qml`. The status-window page instantiates
that component directly; the applet's `ChoicePresentation::name` loads the same
component through the generic library registry. The C++ definition contains only
the native choice labels, preference binding and registered presentation name.
