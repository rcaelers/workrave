import QtQuick
import QtQuick.Controls.Basic

// PrefsShell — two-column preferences frame.
// Sidebar (200px) has two-level nav; content area loads page QML via Loader.
// Connect to navigateTo(section, page) to handle nav clicks.
Item {
    id: root

    property string currentSection: "timers"
    property string currentPage:    "microbreak"

    signal navigateTo(string section, string page)
    signal closeRequested()

    readonly property bool hasGrpc: typeof remoteControlPrefBridge !== "undefined" && remoteControlPrefBridge.hasGrpc
    readonly property bool hasBuiltinApplet: typeof prefHasBuiltinApplet !== "undefined"
                                            ? prefHasBuiltinApplet : Qt.platform.os === "linux"

    readonly property var staticNavModel: {
        var sections = [
          { id: "timers", title: qsTr("Timers"), children: [
            { id: "microbreak",  title: qsTr("Micro-break")    },
            { id: "restbreak",   title: qsTr("Rest break")    },
            { id: "daily",       title: qsTr("Daily limit")   },
            { id: "monitoring",  title: qsTr("Monitoring")    },
        ]},
        { id: "ui", title: qsTr("User interface"), children: [
            { id: "general",     title: qsTr("General")         },
            { id: "sounds",      title: qsTr("Sounds")          },
            { id: "status",      title: qsTr("Status window")   },
          ]},
        ]
        if (root.hasBuiltinApplet) {
            sections[1].children.push({ id: "applet", title: qsTr("Applet") })
        }
        if (root.hasGrpc) {
            sections.push({ id: "remote-control", title: qsTr("Remote control"), children: [
                { id: "grpc", title: "gRPC" },
            ]})
        }
        return sections
    }

    // Plugin pages injected by C++ via prefPluginNavEntries context property.
    // Each entry: { id: string, title: string, section: string }
    readonly property var pluginEntries: (typeof prefPluginNavEntries !== "undefined") ? prefPluginNavEntries : []

    readonly property var navModel: {
        if (pluginEntries.length === 0)
            return staticNavModel;
        var sections = staticNavModel.map(function(section) {
            return { id: section.id, title: section.title, children: section.children.slice() };
        });
        var plugins = [];
        for (var i = 0; i < pluginEntries.length; i++) {
            var entry = pluginEntries[i];
            var target = sections.find(function(section) { return section.id === (entry.section || "plugin"); });
            var child = { id: entry.id, title: entry.title };
            if (target)
                target.children.push(child);
            else
                plugins.push(child);
        }
        if (plugins.length > 0)
            sections.push({ id: "plugin", title: "Plugins", children: plugins });
        return sections;
    }

    PrefTokens { id: tok }

    function pageMetaForRoute(sec, pg) {
        if (sec === "timers") {
            if (pg === "microbreak") return {
                title: qsTr("Micro-break"),
                lede:  qsTr("A short pause to look away, stretch, and reset. Workrave reminds you several times an hour."),
                url:   "MicrobreakPrefPage.qml"
            }
            if (pg === "restbreak") return {
                title: qsTr("Rest break"),
                lede:  qsTr("A longer break with guided exercises. Workrave suggests one every 30–60 minutes of activity."),
                url:   "RestBreakPrefPage.qml"
            }
            if (pg === "daily") return {
                title: qsTr("Daily limit"),
                lede:  qsTr("A cap on how long you'll work at the computer in a day. Workrave nudges you to stop when you reach it."),
                url:   "DailyLimitPrefPage.qml"
            }
            if (pg === "monitoring") return {
                title: qsTr("Monitoring"),
                lede:  qsTr("How Workrave detects your activity — keyboard, mouse, and system idle state."),
                url:   "MonitoringPrefPage.qml"
            }
        }
        if (sec === "ui") {
            if (pg === "general") return {
                title: qsTr("General"),
                lede:  qsTr("How Workrave behaves on your system, and how forcefully it interrupts."),
                url:   "GeneralPrefPage.qml"
            }
            if (pg === "sounds") return {
                title: qsTr("Sounds"),
                lede:  qsTr("Choose which sounds Workrave plays at break events, and adjust the volume."),
                url:   "SoundsPrefPage.qml"
            }
            if (pg === "status") return {
                title: qsTr("Status window"),
                lede:  qsTr("The little always-visible window with your three timers."),
                url:   "StatusWindowPrefPage.qml"
            }
            if (pg === "applet" && root.hasBuiltinApplet) return {
                title: qsTr("Applet"),
                lede:  qsTr("The system-tray or panel applet showing your three timers."),
                url:   "AppletPrefPage.qml"
            }
        }
        if (sec === "remote-control" && pg === "grpc") return {
            title: "gRPC",
            lede: qsTr("Allow local applications to inspect and control Workrave."),
            url: "RemoteControlPrefPage.qml"
        }
        for (var i = 0; i < root.pluginEntries.length; i++) {
            var entry = root.pluginEntries[i];
            if ((entry.section || "plugin") === sec && entry.id === pg)
                return { title: entry.title, lede: "", url: "PluginPrefPage.qml" };
        }
        if (sec === "plugin") {
            var lbl = "";
            for (var i = 0; i < root.pluginEntries.length; i++) {
                if (root.pluginEntries[i].id === pg) { lbl = root.pluginEntries[i].title; break; }
            }
            return { title: lbl, lede: "", url: "PluginPrefPage.qml" }
        }
        return { title: "", lede: "", url: "" }
    }

    readonly property var pageMeta: pageMetaForRoute(currentSection, currentPage)

    // ── Background ───────────────────────────────────────────────────────────
    Rectangle { anchors.fill: parent; color: tok.bg }

    Column {
        anchors.fill: parent
        enabled: !restoreDialog.visible

        // ── Body: sidebar + content ──────────────────────────────────────────
        // No custom title bar here — the native window title bar (set via
        // QQuickView::setTitle) already shows "Workrave — Preferences" and
        // provides the close button; drawing our own duplicated both.
        Item {
            id: body
            width: parent.width
            height: parent.height - 52

            // ── Sidebar ──────────────────────────────────────────────────────
            Rectangle {
                id: sidebar
                width: 200; height: parent.height
                color: tok.panel2
                clip: true

                Rectangle {
                    anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
                    width: 1; color: tok.edge
                }

                Flickable {
                    id: sidebarFlick
                    anchors { fill: parent; topMargin: 14; bottomMargin: 14 }
                    contentWidth: width
                    contentHeight: navCol.implicitHeight
                    clip: true
                    flickableDirection: Flickable.VerticalFlick

                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    Column {
                        id: navCol
                        width: 184    // sidebar - 8px pad each side
                        x: 8
                        spacing: 0

                        Repeater {
                            model: root.navModel

                            Column {
                                required property var modelData
                                property string secId: modelData.id
                                width: parent.width
                                spacing: 0

                                Text {
                                    width: parent.width
                                    leftPadding: 12; topPadding: 10; bottomPadding: 4
                                    text: modelData.title.toUpperCase()
                                    font.pixelSize: 11
                                    font.weight: Font.DemiBold
                                    font.letterSpacing: 10.5 * 0.16
                                    color: tok.mute
                                }

                                Repeater {
                                    model: modelData.children

                                    delegate: Item {
                                        required property var modelData
                                        required property int index
                                        property string mySection: parent.secId

                                        width: parent.width; height: 32

                                        readonly property bool active:
                                            root.currentSection === mySection
                                            && root.currentPage === modelData.id

                                        Rectangle {
                                            anchors.fill: parent
                                            radius: 6
                                            color: parent.active ? tok.sageSoft : "transparent"
                                        }

                                        Text {
                                            anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter }
                                            text: modelData.title
                                            font.pixelSize: 13
                                            font.weight: parent.active ? Font.DemiBold : Font.Normal
                                            color: parent.active ? tok.sageDeep : tok.ink2
                                        }

                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: root.navigateTo(mySection, modelData.id)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ── Content area ─────────────────────────────────────────────────
            Item {
                id: contentArea
                anchors {
                    left: sidebar.right; right: parent.right
                    top: parent.top;     bottom: parent.bottom
                }
                clip: true

                Flickable {
                    id: contentFlick
                    anchors.fill: parent
                    contentWidth: width
                    contentHeight: contentCol.implicitHeight + 48
                    clip: true
                    flickableDirection: Flickable.VerticalFlick

                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    Column {
                        id: contentCol
                        width: contentFlick.width - 64
                        x: 32; y: 24
                        spacing: 0

                        Text {
                            width: parent.width
                            text: root.pageMeta.title
                            font.pixelSize: 30
                            font.family: "Georgia"
                            color: tok.ink
                            lineHeight: 1.1
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            visible: root.pageMeta.lede !== ""
                            width: parent.width
                            topPadding: 4
                            text: root.pageMeta.lede
                            font.pixelSize: 13
                            color: tok.mute
                            wrapMode: Text.WordWrap
                            lineHeight: 1.45
                        }

                        Item {
                            width: parent.width
                            visible: topExtensions.visible
                            height: visible ? topExtensions.implicitHeight + 24 : 0

                            PrefPluginGroups {
                                id: topExtensions
                                width: parent.width
                                bridge: typeof pageTopExtensionBridge !== "undefined" ? pageTopExtensionBridge : null
                            }
                        }

                        Item {
                            width: parent.width
                            height: (pageLoader.item ? pageLoader.item.implicitHeight : 0) + 4

                            Loader {
                                id: pageLoader
                                anchors { left: parent.left; right: parent.right; top: parent.top; topMargin: 4 }
                                source: root.pageMeta.url !== ""
                                        ? Qt.resolvedUrl(root.pageMeta.url)
                                        : ""
                            }
                        }

                        // Every built-in tab can host prefwidgets extensions.
                        Item {
                            width: parent.width
                            visible: extensions.visible
                            height: visible ? extensions.implicitHeight + 24 : 0

                            PrefPluginGroups {
                                id: extensions
                                y: 24
                                width: parent.width
                                bridge: typeof pageExtensionBridge !== "undefined" ? pageExtensionBridge : null
                            }
                        }
                    }
                }
            }
        }

        // ── Footer ───────────────────────────────────────────────────────────
        Rectangle {
            width: parent.width
            height: 52
            color: tok.panel

            Rectangle {
                anchors { left: parent.left; right: parent.right; top: parent.top }
                height: 1; color: tok.edge
            }

            Button {
                id: restoreButton
                anchors { left: parent.left; leftMargin: 16; verticalCenter: parent.verticalCenter }
                visible: root.currentSection === "timers" && pageLoader.item
                         && typeof pageLoader.item.bridge?.restoreDefaults === "function"
                text: qsTr("Restore defaults")
                horizontalPadding: 14
                height: 32
                background: Rectangle {
                    radius: tok.actionRadius
                    color: restoreButton.hovered ? tok.sageSoft : tok.actionBg
                    border.color: tok.actionEdge
                }
                contentItem: Text {
                    text: restoreButton.text
                    color: tok.ink
                    font.pixelSize: 13
                    font.weight: Font.Medium
                    verticalAlignment: Text.AlignVCenter
                }
                onClicked: restoreDialog.ask(root.currentPage, text,
                    qsTr("Restore default settings for “%1”?").arg(root.pageMeta.title))
            }

            Item {
                id: footerCloseBtn
                anchors { right: parent.right; rightMargin: 16; verticalCenter: parent.verticalCenter }
                width: 88; height: 32

                property bool hovered: false

                Rectangle {
                    anchors.fill: parent
                    radius: 7
                    color:  footerCloseBtn.hovered ? tok.sage : tok.sageSoft
                    border.color: tok.sage
                    border.width: 1
                }

                Text {
                    anchors.centerIn: parent
                    text: qsTr("Close")
                    font.pixelSize: 13
                    font.weight: Font.Medium
                    color: footerCloseBtn.hovered ? tok.panel : tok.sageDeep
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    hoverEnabled: true
                    onEntered: footerCloseBtn.hovered = true
                    onExited:  footerCloseBtn.hovered = false
                    onClicked: root.closeRequested()
                }
            }
        }
    }

    ConfirmDialog {
        id: restoreDialog
        anchors.fill: parent
        z: 200
        onConfirmed: (page) => {
            if (page === root.currentPage && restoreButton.visible)
                pageLoader.item.bridge.restoreDefaults()
        }
    }
}
