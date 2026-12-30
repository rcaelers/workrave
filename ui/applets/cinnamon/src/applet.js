const Applet = imports.ui.applet;
const St = imports.gi.St;
const Mainloop = imports.mainloop;
const Lang = imports.lang;
const PopupMenu = imports.ui.popupMenu;
const Gettext = imports.gettext;
const GLib = imports.gi.GLib;
const Gio = imports.gi.Gio;

const _ = Gettext.gettext;
const WORKRAVE_NAME = 'org.workrave.Workrave';

let Workrave = null;

try {
  imports.gi.versions.Workrave = "1.0";
  Workrave = imports.gi.Workrave;
} catch (error) {
  imports.gi.versions.Workrave = "2.0";
  Workrave = imports.gi.Workrave;
}

let start = GLib.get_monotonic_time();
global.log('workrave-applet: start @ ' + start);

const IndicatorIface = '<node>\
    <interface name="org.workrave.AppletInterface"> \
    <method name="Embed"> \
        <arg type="b" name="enabled" direction="in" /> \
        <arg type="s" name="sender" direction="in" /> \
    </method> \
    <method name="Command"> \
        <arg type="i" name="command" direction="in" /> \
    </method> \
    <method name="GetMenu"> \
        <arg type="a(sssuyy)" name="menuitems" direction="out" /> \
    </method> \
    <method name="GetTrayIconEnabled"> \
        <arg type="b" name="enabled" direction="out" /> \
    </method> \
    <signal name="TimersUpdated"> \
        <arg type="(siuuuuuu)" /> \
        <arg type="(siuuuuuu)" /> \
        <arg type="(siuuuuuu)" /> \
    </signal> \
    <signal name="MenuUpdated"> \
        <arg type="a(sssuyy)" /> \
    </signal> \
    <signal name="MenuItemUpdated"> \
        <arg type="(sssuyy)" /> \
    </signal> \
    <signal name="TrayIconUpdated"> \
        <arg type="b" /> \
    </signal> \
    </interface> \
</node>';

let IndicatorProxy = Gio.DBusProxy.makeProxyWrapper(IndicatorIface);

const CoreIface = '<node>\
  <interface name="org.workrave.CoreInterface"> \
    <method name="SetOperationMode"> \
      <arg type="s" name="mode" direction="in"> \
      </arg> \
    </method> \
    <method name="GetOperationMode"> \
      <arg type="s" name="mode" direction="out"> \
      </arg> \
    </method> \
    <method name="SetUsageMode"> \
      <arg type="s" name="mode" direction="in"> \
      </arg> \
    </method> \
    <method name="GetUsageMode"> \
      <arg type="s" name="mode" direction="out"> \
      </arg> \
    </method> \
    <method name="ReportActivity"> \
      <arg type="s" name="who" direction="in"> \
      </arg> \
      <arg type="b" name="act" direction="in"> \
      </arg> \
    </method> \
    <method name="IsTimerRunning"> \
      <arg type="s" name="timer_id" direction="in"> \
      </arg> \
      <arg type="b" name="value" direction="out"> \
      </arg> \
    </method> \
    <method name="GetTimerIdle"> \
      <arg type="s" name="timer_id" direction="in"> \
      </arg> \
      <arg type="i" name="value" direction="out"> \
      </arg> \
    </method> \
    <method name="GetTimerElapsed"> \
      <arg type="s" name="timer_id" direction="in"> \
      </arg> \
      <arg type="i" name="value" direction="out"> \
      </arg> \
    </method> \
    <method name="GetTimerRemaining"> \
      <arg type="s" name="timer_id" direction="in"> \
      </arg> \
      <arg type="i" name="value" direction="out"> \
      </arg> \
    </method> \
    <method name="GetTimerOverdue"> \
      <arg type="s" name="timer_id" direction="in"> \
      </arg> \
      <arg type="i" name="value" direction="out"> \
      </arg> \
    </method> \
    <method name="GetTime"> \
      <arg type="i" name="value" direction="out"> \
      </arg> \
    </method> \
    <method name="GetBreakState"> \
      <arg type="s" name="timer_id" direction="in"> \
      </arg> \
      <arg type="s" name="stage" direction="out"> \
      </arg> \
    </method> \
    <method name="IsActive"> \
      <arg type="b" name="value" direction="out"> \
      </arg> \
    </method> \
    <method name="PostponeBreak"> \
      <arg type="s" name="timer_id" direction="in"> \
      </arg> \
    </method> \
    <method name="SkipBreak"> \
      <arg type="s" name="timer_id" direction="in"> \
      </arg> \
    </method> \
    <signal name="MicrobreakChanged"> \
      <arg type="s" name="progress"> \
      </arg> \
    </signal> \
    <signal name="RestbreakChanged"> \
      <arg type="s" name="progress"> \
      </arg> \
    </signal> \
    <signal name="DailylimitChanged"> \
      <arg type="s" name="progress"> \
      </arg> \
    </signal> \
    <signal name="OperationModeChanged"> \
      <arg type="s" name="mode"> \
      </arg> \
    </signal> \
    <signal name="UsageModeChanged"> \
      <arg type="s" name="mode"> \
      </arg> \
    </signal> \
    <signal name="BreakPostponed"> \
      <arg type="s" name="timer_id"> \
      </arg> \
    </signal> \
    <signal name="BreakSkipped"> \
      <arg type="s" name="timer_id"> \
      </arg> \
    </signal> \
  </interface> \
</node>';

const MENU_ITEM_TYPE_SUBMENU_BEGIN = 1;
const MENU_ITEM_TYPE_SUBMENU_END = 2;
const MENU_ITEM_TYPE_RADIOGROUP_BEGIN = 3;
const MENU_ITEM_TYPE_RADIOGROUP_END = 4;
const MENU_ITEM_TYPE_ACTION = 5;
const MENU_ITEM_TYPE_CHECK = 6;
const MENU_ITEM_TYPE_RADIO = 7;
const MENU_ITEM_TYPE_SEPARATOR = 8;

const MENU_ITEM_FLAG_ACTIVE = 1;
const MENU_ITEM_FLAG_VISIBLE = 2;

let CoreProxy = Gio.DBusProxy.makeProxyWrapper(CoreIface);

function MyApplet(metadata, orientation, panel_height, instanceId) {
    this._init(metadata, orientation, panel_height, instanceId);
}

MyApplet.prototype = {
    __proto__: Applet.Applet.prototype,

    _init: function(metadata, orientation, panel_height) {
        Applet.Applet.prototype._init.call(this, orientation, panel_height);

        this.menuManager = new PopupMenu.PopupMenuManager(this);
        this.menu = new Applet.AppletPopupMenu(this, orientation);
        this.menuManager.addMenu(this.menu);

        this._timerbox = new Workrave.Timerbox();
        this._force_icon = false;
        this._width = 24;
        this._height = this.panel_height;
        this._padding = 0;
        this._menu_entries = {};

        this._alive = false;
        this._update_count = 0;
        this._timeoutId = 0;
        this._bus_name = 'org.workrave.CinnamonApplet';
        this._bus_id = 0;
        this._watch_id = 0;
        this._ui_proxy = null;
        this._core_proxy = null;
        this._timers_updated_id = 0;
        this._menu_updated_id = 0;
        this._menu_item_updated_id = 0;
        this._trayicon_updated_id = 0;
        this._operation_mode_changed_id = 0;

        this._area = new St.DrawingArea();
        this._area.set_width(this._width);
        this._area.set_height(this._height);
        this._area.connect('repaint', Lang.bind(this, this._draw));

        this.actor.add_actor(this._area);
        this.actor.show();
        this.actor.connect('destroy', Lang.bind(this, this._onDestroy));

        this._updateMenu(null);

        // Ask the bus to activate Workrave asynchronously without blocking the panel.
        this._watch_id = Gio.DBus.session.watch_name(WORKRAVE_NAME,
                                                     Gio.BusNameWatcherFlags.AUTO_START,
                                                     Lang.bind(this, this._onWorkraveAppeared),
                                                     Lang.bind(this, this._onWorkraveVanished));
    },

    on_applet_removed_from_panel: function() {
        this._onDestroy();
    },

    on_applet_clicked: function(event) {
        this.menu.toggle();
    },

    _onDestroy: function()
    {
        if (!this._watch_id)
        {
            return;
        }
        Gio.DBus.session.unwatch_name(this._watch_id);
        this._watch_id = 0;
        if (this._alive)
        {
            this._ui_proxy.EmbedRemote(false, this._bus_name);
        }
        this._stop_dbus();
    },

    _stop_dbus: function() {
        if (this._alive)
        {
            Mainloop.source_remove(this._timeoutId);
            Gio.DBus.session.unown_name(this._bus_id);
            this._alive = false;
        }
        if (this._ui_proxy != null)
        {
            this._ui_proxy.disconnectSignal(this._timers_updated_id);
            this._ui_proxy.disconnectSignal(this._menu_updated_id);
            this._ui_proxy.disconnectSignal(this._menu_item_updated_id);
            this._ui_proxy.disconnectSignal(this._trayicon_updated_id);
            this._ui_proxy = null;
        }
        if (this._core_proxy != null)
        {
            this._core_proxy.disconnectSignal(this._operation_mode_changed_id);
            this._core_proxy = null;
        }
    },

    _onWorkraveAppeared: function(connection, name, owner) {
        // A unique owner and no properties avoid synchronous name and GetAll
        // requests, even if Workrave is still initializing its interfaces.
        const flags = Gio.DBusProxyFlags.DO_NOT_LOAD_PROPERTIES;
        this._ui_proxy = new IndicatorProxy(connection, owner, '/org/workrave/Workrave/UI', null, null, flags);
        this._core_proxy = new CoreProxy(connection, owner, '/org/workrave/Workrave/Core', null, null, flags);
        this._timers_updated_id = this._ui_proxy.connectSignal("TimersUpdated", Lang.bind(this, this._onTimersUpdated));
        this._menu_updated_id = this._ui_proxy.connectSignal("MenuUpdated", Lang.bind(this, this._onMenuUpdated));
        this._menu_item_updated_id = this._ui_proxy.connectSignal("MenuItemUpdated", Lang.bind(this, this._onMenuItemUpdated));
        this._trayicon_updated_id = this._ui_proxy.connectSignal("TrayIconUpdated", Lang.bind(this, this._onTrayIconUpdated));
        this._operation_mode_changed_id = this._core_proxy.connectSignal("OperationModeChanged", Lang.bind(this, this._onOperationModeChanged));

        this._bus_id = connection.own_name(this._bus_name, Gio.BusNameOwnerFlags.NONE, null, null);
        this._alive = true;
        this._update_count = 0;
        this._timeoutId = Mainloop.timeout_add(5000, Lang.bind(this, this._onTimer));
        this._requestMenu();
        const ui = this._ui_proxy;
        const core = this._core_proxy;
        ui.GetTrayIconEnabledRemote(([enabled], error) => {
            if (!error && ui === this._ui_proxy)
                this._updateTrayIcon(enabled);
        });
        ui.EmbedRemote(true, this._bus_name);
        core.GetOperationModeRemote(([mode], error) => {
            if (!error && core === this._core_proxy)
                this._timerbox.set_operation_mode(mode);
        });
    },

    _onWorkraveVanished: function() {
        if (this._alive)
        {
            this._stop_dbus();
            this._timerbox.set_enabled(false);
            this._timerbox.set_force_icon(false);
            this._updateMenu(null);
            this._area.queue_repaint();
            this._area.set_width(this._width=24);
         }
     },

     _draw: function(area) {
         let [width, height] = area.get_surface_size();
         let cr = area.get_context();

         let bar_height = this._timerbox.get_height();
         let padding = Math.floor((height + this._padding - bar_height) / 2);

         this.actor.style = "padding-top: " + padding + "px;";
         this._padding = padding;

         this._timerbox.draw(cr);
    },

    _onTimer: function() {
        if (! this._alive)
        {
            return false;
        }

        if (this._update_count == 0)
        {
            this._timerbox.set_enabled(false);
            this._timerbox.set_force_icon(false);
            this._area.queue_repaint();
        }
        this._update_count = 0;

        return this._alive;
    },

    _onTimersUpdated : function(emitter, senderName, [microbreak, restbreak, daily]) {
        if (! this._alive)
        {
            return;
        }

        this._update_count++;

        this._timerbox.set_slot(0, microbreak[1]);
        this._timerbox.set_slot(1, restbreak[1]);
        this._timerbox.set_slot(2, daily[1]);

        var timebar = this._timerbox.get_time_bar(0);
        if (timebar != null)
        {
            this._timerbox.set_enabled(true);
            timebar.set_progress(microbreak[6], microbreak[7], microbreak[5]);
            timebar.set_secondary_progress(microbreak[3], microbreak[4], microbreak[2]);
            timebar.set_text(microbreak[0]);
        }

        timebar = this._timerbox.get_time_bar(1);
        if (timebar != null)
        {
            this._timerbox.set_enabled(true);
            timebar.set_progress(restbreak[6], restbreak[7], restbreak[5]);
            timebar.set_secondary_progress(restbreak[3], restbreak[4], restbreak[2]);
            timebar.set_text(restbreak[0]);
        }

        timebar = this._timerbox.get_time_bar(2);
        if (timebar != null)
        {
            this._timerbox.set_enabled(true);
            timebar.set_progress(daily[6], daily[7], daily[5]);
            timebar.set_secondary_progress(daily[3], daily[4], daily[2]);
            timebar.set_text(daily[0]);
        }

        let width = this._timerbox.get_width();
        this._area.set_width(this._width=width);
        this._area.queue_repaint();
    },

    _requestMenu: function() {
        const ui = this._ui_proxy;
        ui.GetMenuRemote(([menuitems], error) => {
            if (!error && ui === this._ui_proxy)
                this._updateMenu(menuitems);
        });
    },

    _onMenuUpdated : function(emitter, senderName, [menuitems]) {
        this._updateMenu(menuitems);
    },

    _onMenuItemUpdated : function(emitter, senderName, [menuitem]) {
        this._updateItemMenu(menuitem);
    },

    _onTrayIconUpdated : function(emitter, senderName, [enabled]) {
        this._updateTrayIcon(enabled);
    },

    _onOperationModeChanged : function(emitter, senderName, [mode]) {
        this._timerbox.set_operation_mode(mode);
    },

    _onCommandReply : function(menuitems) {
    },

    _onMenuCommand : function(item, event, dummy, command) {
        if (this._ui_proxy)
            this._ui_proxy.CommandRemote(command, Lang.bind(this, this._onCommandReply));
    },

    _onMenuOpenCommand: function(item, event) {
        if (this._ui_proxy)
        {
            this._requestMenu();
            return;
        }
        Gio.DBus.session.call('org.freedesktop.DBus', '/org/freedesktop/DBus',
                              'org.freedesktop.DBus', 'StartServiceByName',
                              new GLib.Variant('(su)', [WORKRAVE_NAME, 0]),
                              null, Gio.DBusCallFlags.NONE, -1, null, null);
    },

    _updateTrayIcon : function(enabled) {
        this._force_icon = enabled;
        this._timerbox.set_force_icon(this._force_icon);
    },

    _updateMenu : function(menuitems) {
        this.menu.removeAll();
        this._menu_entries = {}

        let current_menu = this.menu;
        let indent = "";

        if (menuitems == null || menuitems.length == 0)
        {
            let popup = new PopupMenu.PopupMenuItem(_("Open Workrave"));
            popup.connect('activate', Lang.bind(this, this._onMenuOpenCommand));
            current_menu.addMenuItem(popup);
        }
        else
        {
            for (var item in menuitems)
            {
                let text = indent + menuitems[item][0];
                let dynamic_text = indent + menuitems[item][1];
                let action = indent + menuitems[item][2];
                let id = menuitems[item][3];
                let type = menuitems[item][4];
                let flags = menuitems[item][5];

                let active = ((flags & MENU_ITEM_FLAG_ACTIVE) != 0);
                let visible = ((flags & MENU_ITEM_FLAG_VISIBLE) != 0);
                let popup;

                dynamic_text = dynamic_text.replace("_", "");

                if (type == MENU_ITEM_TYPE_SUBMENU_BEGIN)
                {
                    let popup = new PopupMenu.PopupSubMenuMenuItem(dynamic_text);
                    this.menu.addMenuItem(popup);
                    current_menu = popup.menu;
                    indent = "   "; // Look at CSS??
                }
                else if (type == MENU_ITEM_TYPE_SUBMENU_END)
                {
                    current_menu = this.menu;
                    indent = "";
                }
                else if (type == MENU_ITEM_TYPE_SEPARATOR)
                {
                    popup = new PopupMenu.PopupSeparatorMenuItem(dynamic_text);
                }
                else if (type == MENU_ITEM_TYPE_CHECK)
                {
                    popup = new PopupMenu.PopupSwitchMenuItem(dynamic_text);
                    popup.setToggleState(active);
                }
                else if (type == MENU_ITEM_TYPE_RADIO)
                {
                    popup = new PopupMenu.PopupMenuItem(dynamic_text);

                    // Gnome 3.6 & 3.8
                    if (typeof popup.setShowDot === "function")
                    {
                        popup.setShowDot(active);
                    }

                    // Gnome 3.10 & newer
                    else if (typeof popup.setOrnament === "function")
                    {
                        popup.setOrnament(active ? PopupMenu.Ornament.DOT : PopupMenu.Ornament.NONE);
                    }
                }
                else if (type == MENU_ITEM_TYPE_ACTION)
                {
                    popup = new PopupMenu.PopupMenuItem(dynamic_text);
                }

                if (popup)
                {
                    popup.setSensitive(visible);
                    popup.connect('activate', Lang.bind(this, this._onMenuCommand, id));
                    current_menu.addMenuItem(popup);
                    this._menu_entries[id] = popup;
                }
            }
        }
    },

    _updateItemMenu : function(menuitem) {
        let id = menuitem[3];
        let type = menuitem[4];
        let flags = menuitem[5];

        let active = ((flags & MENU_ITEM_FLAG_ACTIVE) != 0);
        let visible = ((flags & MENU_ITEM_FLAG_VISIBLE) != 0);
        let popup = this._menu_entries[id];
        if (!popup) // The initial menu may still be loading.
            return;

        popup.setSensitive(visible);

        if (type == MENU_ITEM_TYPE_CHECK)
        {
            popup.setToggleState(active);
        }
        else if (type == MENU_ITEM_TYPE_RADIO)
        {
            // Gnome 3.6 & 3.8
            if (typeof popup.setShowDot === "function")
            {
                popup.setShowDot(active);
            }

            // Gnome 3.10 & newer
            else if (typeof popup.setOrnament === "function")
            {
                popup.setOrnament(active ? PopupMenu.Ornament.DOT : PopupMenu.Ornament.NONE);
            }
        }
    }
};

function main(metadata, orientation, panel_height, instanceId) {
    let myApplet = new MyApplet(metadata, orientation, panel_height, instanceId);
    return myApplet;
}
