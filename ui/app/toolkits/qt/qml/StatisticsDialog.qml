// StatisticsDialog.qml — Statistics history browser.
// Loaded by QmlStatisticsDialog via QQuickView.
// All data comes from the C++ "statsBridge" context property (StatisticsBridge).

import QtQuick
import QtQuick.Controls.Basic

Item {
    id: root

    signal closeRequested()

    PrefTokens { id: tok }

    // ── Confirm overlay (z:100) ───────────────────────────────────────────────
    ConfirmDialog {
        id: confirmDlg
        anchors.fill: parent
        z: 100
        onConfirmed: (action) => {
            if (action === "delete") {
                statsBridge.deleteAllHistory()
            }
        }
    }

    // ── Root background ───────────────────────────────────────────────────────
    Rectangle {
        anchors.fill: parent
        color: tok.bg

        // ── Layout: sidebar | vertical separator | main content ───────────────
        Row {
            id: bodyRow
            anchors { top: parent.top; left: parent.left; right: parent.right; bottom: bottomBar.top }

            // ── Left sidebar ──────────────────────────────────────────────────
            Rectangle {
                id: sidebar
                width: 256
                height: parent.height
                color: tok.panel

                Column {
                    anchors { fill: parent; margins: 8 }
                    spacing: 0

                    // ── Month navigation header ───────────────────────────────
                    Item {
                        width: parent.width
                        height: 36

                        NavButton {
                            id: prevMonthBtn
                            anchors { left: parent.left; verticalCenter: parent.verticalCenter }
                            label: "◀"
                            onClicked: statsBridge.prevMonth()
                        }

                        Text {
                            anchors.centerIn: parent
                            text: statsBridge != null ? statsBridge.calendarMonthYearText : ""
                            font.pixelSize: 13
                            font.weight: Font.Medium
                            color: tok.ink
                        }

                        NavButton {
                            id: nextMonthBtn
                            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                            label: "▶"
                            onClicked: statsBridge.nextMonth()
                        }
                    }

                    // ── Day-of-week header row ────────────────────────────────
                    Item {
                        width: parent.width
                        height: 24

                        Row {
                            anchors.horizontalCenter: parent.horizontalCenter
                            spacing: 0

                            Repeater {
                                model: [ "M", "T", "W", "T", "F", "S", "S" ]
                                delegate: Text {
                                    required property string modelData
                                    width: Math.floor((sidebar.width - 16) / 7)
                                    height: 24
                                    text: modelData
                                    font.pixelSize: 11
                                    font.weight: Font.DemiBold
                                    color: tok.mute
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }
                        }
                    }

                    // ── Calendar grid ─────────────────────────────────────────
                    Grid {
                        id: calGrid
                        width: parent.width
                        columns: 7

                        property int cellW: Math.floor((sidebar.width - 16) / 7)
                        property int cellH: 30

                        Repeater {
                            model: statsBridge != null ? statsBridge.calendarCells : []

                            delegate: Item {
                                required property var modelData
                                width: calGrid.cellW
                                height: calGrid.cellH

                                // Skip empty cells
                                visible: modelData.day > 0

                                Rectangle {
                                    anchors.centerIn: parent
                                    width: calGrid.cellW - 2
                                    height: calGrid.cellH - 2
                                    radius: 4
                                    color: modelData.isSelected ? tok.sageSoft : "transparent"

                                    // Data indicator dot
                                    Rectangle {
                                        visible: modelData.hasData && !modelData.isSelected
                                        anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter; bottomMargin: 2 }
                                        width: 3; height: 3; radius: 2
                                        color: tok.sage
                                    }

                                    Text {
                                        anchors.centerIn: parent
                                        text: modelData.day > 0 ? modelData.day : ""
                                        font.pixelSize: 12
                                        font.weight: modelData.isSelected ? Font.DemiBold : Font.Normal
                                        color: modelData.isSelected ? tok.sageDeep : (modelData.hasData ? tok.ink : tok.mute)
                                    }
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: modelData.hasData ? Qt.PointingHandCursor : Qt.ArrowCursor
                                    enabled: modelData.day > 0
                                    onClicked: {
                                        if (statsBridge != null) {
                                            statsBridge.selectDate(
                                                statsBridge.calendarYear,
                                                statsBridge.calendarMonth,
                                                modelData.day)
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // ── Separator ─────────────────────────────────────────────
                    Item {
                        width: parent.width
                        height: 9
                        Rectangle {
                            anchors.centerIn: parent
                            width: parent.width
                            height: 1
                            color: tok.edge
                        }
                    }

                    Item { width: 1; height: 8 }

                    // ── History navigation buttons ────────────────────────────
                    Row {
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: 6

                        NavButton {
                            label: "⏮"
                            enabled: statsBridge != null && statsBridge.canGoFirst
                            onClicked: if (statsBridge != null) statsBridge.goFirst()
                        }
                        NavButton {
                            label: "◀"
                            enabled: statsBridge != null && statsBridge.canGoBack
                            onClicked: if (statsBridge != null) statsBridge.goBack()
                        }
                        NavButton {
                            label: "▶"
                            enabled: statsBridge != null && statsBridge.canGoForward
                            onClicked: if (statsBridge != null) statsBridge.goForward()
                        }
                        NavButton {
                            label: "⏭"
                            enabled: statsBridge != null && statsBridge.canGoLast
                            onClicked: if (statsBridge != null) statsBridge.goLast()
                        }
                    }

                    Item { width: 1; height: 8 }

                    // ── Separator ─────────────────────────────────────────────
                    Rectangle {
                        width: parent.width
                        height: 1
                        color: tok.edge
                    }

                    Item { width: 1; height: 8 }

                    // ── Delete history button ─────────────────────────────────
                    Rectangle {
                        id: deleteBtn
                        anchors.horizontalCenter: parent.horizontalCenter
                        height: 30
                        width: Math.max(deleteLbl.implicitWidth + 24, parent.width - 16)
                        radius: tok.actionRadius
                        color: deleteBtnArea.containsMouse ? tok.dangerSoft : tok.actionBg
                        border.color: tok.danger
                        border.width: 1

                        Text {
                            id: deleteLbl
                            anchors.centerIn: parent
                            text: qsTr("Delete history")
                            font.pixelSize: 12
                            color: tok.danger
                        }

                        MouseArea {
                            id: deleteBtnArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                confirmDlg.ask("delete",
                                               qsTr("Delete history"),
                                               qsTr("You have chosen to delete your statistics history. Continue?"))
                            }
                        }
                    }
                }

                // Right border of sidebar
                Rectangle {
                    anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
                    width: 1
                    color: tok.edge
                }
            }

            // ── Main content area ─────────────────────────────────────────────
            Item {
                id: mainContent
                width: parent.width - sidebar.width
                height: parent.height

                Column {
                    anchors { fill: parent; margins: 16 }
                    spacing: 8

                    // ── Title + Tab Switcher ─────────────────────────────────
                    Item {
                        width: parent.width
                        height: 30

                        Text {
                            anchors { left: parent.left; verticalCenter: parent.verticalCenter }
                            text: qsTr("Statistics")
                            font.pixelSize: 18
                            font.bold: true
                            color: tok.ink
                        }

                        Rectangle {
                            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                            height: 28
                            width: tabRow.implicitWidth + 6
                            radius: tok.actionRadius
                            color: tok.panel2
                            border.color: tok.edge
                            border.width: 1

                            Row {
                                id: tabRow
                                anchors.centerIn: parent
                                spacing: 2

                                Repeater {
                                    model: [ qsTr("Breaks"), qsTr("Usage") ]
                                    delegate: Rectangle {
                                        required property string modelData
                                        required property int index
                                        readonly property bool active: statsBridge != null
                                                                       ? (statsBridge.activeTab === index)
                                                                       : (index === 0)

                                        height: 22
                                        width: Math.max(tabLbl.implicitWidth + 20, 68)
                                        radius: tok.actionRadius - 2
                                        color: active ? tok.sageSoft : "transparent"

                                        Text {
                                            id: tabLbl
                                            anchors.centerIn: parent
                                            text: modelData
                                            font.pixelSize: 12
                                            font.weight: parent.active ? Font.DemiBold : Font.Normal
                                            color: parent.active ? tok.sageDeep : tok.ink2
                                        }

                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: if (statsBridge != null) statsBridge.activeTab = index
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Text {
                        id: dateText
                        width: parent.width
                        text: (statsBridge != null && statsBridge.selectedDateText !== "")
                              ? statsBridge.selectedDateText
                              : "—"
                        font.pixelSize: 12
                        color: tok.ink2
                        elide: Text.ElideRight
                    }

                    // ── Separator ─────────────────────────────────────────────
                    Rectangle {
                        width: parent.width
                        height: 1
                        color: tok.edge
                    }

                    // ── Tab content ───────────────────────────────────────────
                    Item {
                        id: tabContent
                        width: parent.width
                        height: parent.height - y

                        // ── Tab 0: Breaks ─────────────────────────────────────
                        Item {
                            id: breaksPage
                            anchors.fill: parent
                            visible: statsBridge == null || statsBridge.activeTab === 0

                            Column {
                                anchors.fill: parent
                                spacing: 0

                                // Header row: labels + break type icons
                                Row {
                                    id: breaksHeader
                                    spacing: 0
                                    width: parent.width

                                    Item { width: 180; height: 28 } // label column spacer

                                    Repeater {
                                        model: [
                                            "qrc:/sanctuary/micro-break.png",
                                            "qrc:/sanctuary/rest-break.png",
                                            "qrc:/sanctuary/daily-limit.png"
                                        ]
                                        delegate: Item {
                                            required property string modelData
                                            width: 80; height: 28
                                            Image {
                                                anchors.centerIn: parent
                                                source: modelData
                                                width: 20; height: 20
                                                fillMode: Image.PreserveAspectFit
                                                smooth: true
                                            }
                                        }
                                    }
                                }

                                // Data rows
                                Repeater {
                                    model: statsBridge != null ? statsBridge.breakStats : []

                                    delegate: Rectangle {
                                        required property var modelData
                                        required property int index
                                        width: tabContent.width
                                        height: 26
                                        color: (index % 2 === 1)
                                               ? Qt.rgba(tok.edge.r, tok.edge.g, tok.edge.b, 0.30)
                                               : "transparent"

                                        Row {
                                            anchors { fill: parent; leftMargin: 0 }
                                            spacing: 0

                                            // Label + tooltip
                                            Item {
                                                width: 180; height: parent.height

                                                Text {
                                                    id: rowLabel
                                                    anchors { left: parent.left; verticalCenter: parent.verticalCenter; leftMargin: 4 }
                                                    text: modelData.label
                                                    font.pixelSize: 12
                                                    color: tok.ink2
                                                    elide: Text.ElideRight
                                                }

                                                MouseArea {
                                                    id: labelHover
                                                    anchors.fill: parent
                                                    hoverEnabled: true
                                                }

                                                ToolTip.visible: labelHover.containsMouse
                                                ToolTip.text: modelData.tooltip
                                                ToolTip.delay: 500
                                            }

                                            // micro
                                            Text {
                                                width: 80; height: parent.height
                                                text: modelData.micro
                                                font.pixelSize: 12
                                                color: tok.ink
                                                horizontalAlignment: Text.AlignRight
                                                verticalAlignment: Text.AlignVCenter
                                                rightPadding: 8
                                            }

                                            // rest
                                            Text {
                                                width: 80; height: parent.height
                                                text: modelData.rest
                                                font.pixelSize: 12
                                                color: tok.ink
                                                horizontalAlignment: Text.AlignRight
                                                verticalAlignment: Text.AlignVCenter
                                                rightPadding: 8
                                            }

                                            // daily
                                            Text {
                                                width: 80; height: parent.height
                                                text: modelData.daily
                                                font.pixelSize: 12
                                                color: tok.ink
                                                horizontalAlignment: Text.AlignRight
                                                verticalAlignment: Text.AlignVCenter
                                                rightPadding: 8
                                            }
                                        }
                                    }
                                }

                                // Separator
                                Rectangle {
                                    width: parent.width
                                    height: 1
                                    color: tok.edge
                                }

                                Item { width: 1; height: 6 }

                                // Usage header
                                Row {
                                    spacing: 0
                                    width: parent.width
                                    height: 24

                                    Text {
                                        width: 180; height: parent.height
                                        text: qsTr("Usage")
                                        font.pixelSize: 12
                                        font.bold: true
                                        color: tok.ink
                                        verticalAlignment: Text.AlignVCenter
                                        leftPadding: 4
                                    }

                                    Repeater {
                                        model: [ qsTr("Daily"), qsTr("Weekly"), qsTr("Monthly") ]
                                        delegate: Text {
                                            required property string modelData
                                            width: 80; height: parent.height
                                            text: modelData
                                            font.pixelSize: 12
                                            font.bold: true
                                            color: tok.ink
                                            horizontalAlignment: Text.AlignRight
                                            verticalAlignment: Text.AlignVCenter
                                            rightPadding: 8
                                        }
                                    }
                                }

                                // Usage data row
                                Row {
                                    spacing: 0
                                    width: parent.width
                                    height: 26

                                    Item { width: 180; height: parent.height }

                                    Text {
                                        width: 80; height: parent.height
                                        text: statsBridge != null ? statsBridge.dailyUsage : ""
                                        font.pixelSize: 12
                                        color: tok.ink
                                        horizontalAlignment: Text.AlignRight
                                        verticalAlignment: Text.AlignVCenter
                                        rightPadding: 8
                                    }
                                    Text {
                                        width: 80; height: parent.height
                                        text: statsBridge != null ? statsBridge.weeklyUsage : ""
                                        font.pixelSize: 12
                                        color: tok.ink
                                        horizontalAlignment: Text.AlignRight
                                        verticalAlignment: Text.AlignVCenter
                                        rightPadding: 8
                                    }
                                    Text {
                                        width: 80; height: parent.height
                                        text: statsBridge != null ? statsBridge.monthlyUsage : ""
                                        font.pixelSize: 12
                                        color: tok.ink
                                        horizontalAlignment: Text.AlignRight
                                        verticalAlignment: Text.AlignVCenter
                                        rightPadding: 8
                                    }
                                }
                            }
                        }

                        // ── Tab 1: Usage (bar chart)
                        Item {
                            id: usagePage
                            anchors.fill: parent
                            visible: statsBridge != null && statsBridge.activeTab === 1

                            function intensityColor(intensity) {
                                if (intensity >= 0.75) return tok.danger
                                if (intensity >= 0.45) return tok.warn
                                if (intensity >= 0.20) return tok.rest
                                return tok.sage
                            }

                            Column {
                                anchors.fill: parent
                                spacing: 8

                                // View type selector & period range
                                Item {
                                    width: parent.width
                                    height: 30

                                    Row {
                                        anchors { left: parent.left; verticalCenter: parent.verticalCenter }
                                        spacing: 8

                                        Text {
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: qsTr("View type:")
                                            font.pixelSize: 12
                                            color: tok.ink2
                                        }

                                        ComboBox {
                                            id: periodCombo
                                            width: 128
                                            height: 28
                                            model: [ qsTr("Daily"), qsTr("Weekly"), qsTr("Monthly"), qsTr("Yearly") ]
                                            currentIndex: statsBridge != null ? statsBridge.usagePeriod : 0
                                            onActivated: (idx) => {
                                                if (statsBridge != null) {
                                                    statsBridge.usagePeriod = idx
                                                }
                                            }

                                            contentItem: Text {
                                                leftPadding: 10
                                                rightPadding: 24
                                                text: periodCombo.displayText
                                                font.pixelSize: 12
                                                color: tok.ink
                                                verticalAlignment: Text.AlignVCenter
                                                elide: Text.ElideRight
                                            }

                                            background: Rectangle {
                                                radius: tok.actionRadius - 2
                                                color: tok.actionBg
                                                border.color: periodCombo.pressed || periodCombo.activeFocus ? tok.sage : tok.actionEdge
                                                border.width: 1
                                            }
                                        }
                                    }

                                    Text {
                                        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                                        text: statsBridge != null ? statsBridge.usageRangeText : ""
                                        font.pixelSize: 12
                                        font.weight: Font.Medium
                                        color: tok.ink2
                                    }
                                }

                                // Summary strip
                                Row {
                                    width: parent.width
                                    spacing: 16

                                    Text {
                                        text: qsTr("Total: %1").arg(statsBridge != null ? statsBridge.usageTotalText : "0:00")
                                        font.pixelSize: 12
                                        font.weight: Font.DemiBold
                                        color: tok.ink
                                    }
                                    Text {
                                        text: qsTr("Average: %1").arg(statsBridge != null ? statsBridge.usageAverageText : "0:00")
                                        font.pixelSize: 12
                                        color: tok.ink2
                                    }
                                    Text {
                                        text: qsTr("Peak: %1").arg(statsBridge != null ? statsBridge.usagePeakText : "0:00")
                                        font.pixelSize: 12
                                        color: tok.ink2
                                    }
                                }

                                // Vertical bar chart
                                Rectangle {
                                    id: chartCard
                                    width: parent.width
                                    height: Math.max(170, parent.height - y)
                                    radius: 6
                                    color: tok.panel2
                                    border.color: tok.edge
                                    border.width: 1

                                    property int hoveredIndex: -1

                                    TextMetrics {
                                        id: axisLabelMetrics
                                        font.pixelSize: 10
                                        text: {
                                            var ticks = statsBridge != null ? statsBridge.usageYAxisTicks : []
                                            var longest = "0:00"
                                            for (var i = 0; i < ticks.length; ++i) {
                                                var lbl = ticks[i].label || ""
                                                if (lbl.length > longest.length) {
                                                    longest = lbl
                                                }
                                            }
                                            return longest
                                        }
                                    }

                                    readonly property int leftAxisW: Math.max(54, Math.ceil(axisLabelMetrics.advanceWidth) + 16)
                                    readonly property int padTop: 12
                                    readonly property int padRight: 12
                                    readonly property int padBottom: 24
                                    readonly property real plotW: Math.max(1, width - leftAxisW - padRight)
                                    readonly property real plotH: Math.max(1, height - padTop - padBottom)

                                    function shouldShowTick(idx, count) {
                                        if (count <= 0) return false
                                        var slotW = plotW / count
                                        var minPx = (statsBridge && statsBridge.usagePeriod === 3) ? 44 : 30
                                        var stride = Math.max(1, Math.ceil(minPx / Math.max(slotW, 1)))
                                        if (statsBridge && statsBridge.usagePeriod === 0 && stride > 1) {
                                            stride = Math.max(stride, 5)
                                        }
                                        return (idx % stride) === 0
                                    }

                                    // Gridlines & Y-axis labels
                                    Repeater {
                                        model: statsBridge != null ? statsBridge.usageYAxisTicks : []
                                        delegate: Item {
                                            required property var modelData
                                            readonly property real lineY: chartCard.padTop + chartCard.plotH * (1.0 - modelData.ratio)

                                            x: 0
                                            y: lineY - 8
                                            width: chartCard.width
                                            height: 16

                                            Text {
                                                x: 8
                                                width: chartCard.leftAxisW - 14
                                                height: 16
                                                text: modelData.label
                                                font.pixelSize: 10
                                                color: tok.mute
                                                horizontalAlignment: Text.AlignRight
                                                verticalAlignment: Text.AlignVCenter
                                            }

                                            Rectangle {
                                                x: chartCard.leftAxisW
                                                y: 8
                                                width: chartCard.plotW
                                                height: 1
                                                color: tok.edge
                                            }
                                        }
                                    }

                                    // Bars
                                    Row {
                                        id: barsRow
                                        x: chartCard.leftAxisW
                                        y: chartCard.padTop
                                        width: chartCard.plotW
                                        height: chartCard.plotH
                                        spacing: 0

                                        Repeater {
                                            model: statsBridge != null ? statsBridge.usageBuckets : []
                                            delegate: Item {
                                                required property var modelData
                                                required property int index
                                                readonly property int totalCount: statsBridge != null ? statsBridge.usageBuckets.length : 1
                                                readonly property bool isHovered: chartCard.hoveredIndex === index

                                                width: barsRow.width / Math.max(totalCount, 1)
                                                height: barsRow.height

                                                Rectangle {
                                                    anchors.fill: parent
                                                    color: isHovered
                                                           ? Qt.rgba(tok.ink.r, tok.ink.g, tok.ink.b, 0.05)
                                                           : "transparent"
                                                }

                                                Rectangle {
                                                    id: barRect
                                                    anchors.bottom: parent.bottom
                                                    anchors.horizontalCenter: parent.horizontalCenter
                                                    width: Math.max(2, parent.width * 0.64)
                                                    height: modelData.seconds > 0
                                                            ? Math.max(2, modelData.ratio * parent.height)
                                                            : 0
                                                    radius: 2
                                                    color: usagePage.intensityColor(modelData.intensity)
                                                    opacity: modelData.isSelected || isHovered ? 1.0 : 0.85
                                                    border.color: modelData.isSelected ? tok.ink : "transparent"
                                                    border.width: modelData.isSelected ? 1.5 : 0
                                                }

                                                Rectangle {
                                                    visible: modelData.isSelected && modelData.seconds === 0
                                                    anchors.bottom: parent.bottom
                                                    anchors.horizontalCenter: parent.horizontalCenter
                                                    width: Math.max(4, parent.width * 0.64)
                                                    height: 2
                                                    color: tok.sageDeep
                                                }

                                                Text {
                                                    visible: chartCard.shouldShowTick(index, totalCount)
                                                    anchors.top: parent.bottom
                                                    anchors.topMargin: 4
                                                    anchors.horizontalCenter: parent.horizontalCenter
                                                    text: modelData.shortLabel
                                                    font.pixelSize: 10
                                                    font.weight: modelData.isSelected ? Font.DemiBold : Font.Normal
                                                    color: modelData.isSelected ? tok.ink : tok.mute
                                                }

                                            }
                                        }
                                    }

                                    MouseArea {
                                        id: barsMouseArea
                                        anchors.fill: barsRow
                                        hoverEnabled: true
                                        cursorShape: chartCard.hoveredIndex >= 0 ? Qt.PointingHandCursor : Qt.ArrowCursor

                                        property real hoverX: 0
                                        property real hoverY: 0

                                        function indexAtX(mx) {
                                            var count = statsBridge != null ? statsBridge.usageBuckets.length : 0
                                            if (count <= 0 || width <= 0) {
                                                return -1
                                            }
                                            var idx = Math.floor(mx / (width / count))
                                            return Math.max(0, Math.min(count - 1, idx))
                                        }

                                        onEntered: {
                                            hoverX = mouseX
                                            hoverY = mouseY
                                            chartCard.hoveredIndex = indexAtX(mouseX)
                                        }
                                        onPositionChanged: (mouse) => {
                                            hoverX = mouse.x
                                            hoverY = mouse.y
                                            chartCard.hoveredIndex = indexAtX(mouse.x)
                                        }
                                        onExited: chartCard.hoveredIndex = -1
                                        onClicked: (mouse) => {
                                            var idx = indexAtX(mouse.x)
                                            if (statsBridge != null && idx >= 0 && idx < statsBridge.usageBuckets.length) {
                                                var b = statsBridge.usageBuckets[idx]
                                                statsBridge.selectBucket(
                                                    b.year, b.month, b.day,
                                                    b.endYear, b.endMonth, b.endDay)
                                            }
                                        }

                                        ToolTip {
                                            id: barToolTip
                                            parent: barsMouseArea
                                            x: Math.min(Math.max(0, barsMouseArea.hoverX + 12),
                                                        Math.max(0, barsMouseArea.width - width))
                                            y: (barsMouseArea.hoverY - height - 8 >= 0)
                                               ? (barsMouseArea.hoverY - height - 8)
                                               : (barsMouseArea.hoverY + 16)
                                            visible: barsMouseArea.containsMouse && chartCard.hoveredIndex >= 0
                                                     && statsBridge != null
                                                     && chartCard.hoveredIndex < statsBridge.usageBuckets.length
                                            text: {
                                                if (statsBridge == null || chartCard.hoveredIndex < 0
                                                        || chartCard.hoveredIndex >= statsBridge.usageBuckets.length) {
                                                    return ""
                                                }
                                                var b = statsBridge.usageBuckets[chartCard.hoveredIndex]
                                                return b.label + "\n" + b.timeText
                                            }
                                        }
                                    }

                                    Text {
                                        visible: statsBridge == null || statsBridge.usagePeakText === "0:00"
                                        anchors.centerIn: barsRow
                                        text: qsTr("No usage data for this period")
                                        font.pixelSize: 12
                                        color: tok.mute
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        // ── Bottom bar ────────────────────────────────────────────────────────
        Rectangle {
            id: bottomBar
            anchors { bottom: parent.bottom; left: parent.left; right: parent.right }
            height: 48
            color: tok.panel

            Rectangle {
                anchors { top: parent.top; left: parent.left; right: parent.right }
                height: 1
                color: tok.edge
            }

            ActionButton {
                anchors { right: parent.right; rightMargin: 16; verticalCenter: parent.verticalCenter }
                label: qsTr("Close")
                onClicked: root.closeRequested()
            }
        }
    }

    // ── ActionButton component ────────────────────────────────────────────────
    component ActionButton: Rectangle {
        property string label: ""
        property bool highlighted: false
        property bool hovered: false
        signal clicked()

        height: 30
        width: Math.max(lbl.implicitWidth + 24, 100)
        radius: tok.actionRadius
        color: !enabled ? tok.track
               : hovered ? (highlighted ? tok.sageDeep : tok.sageSoft)
               : (highlighted ? tok.sage : tok.actionBg)
        border.color: highlighted ? tok.sage : tok.actionEdge
        border.width: 1

        Text {
            id: lbl
            anchors.centerIn: parent
            text: parent.label
            font.pixelSize: 12
            color: parent.enabled ? (parent.highlighted ? tok.bg : tok.ink) : tok.mute
        }

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            enabled: parent.enabled
            cursorShape: Qt.PointingHandCursor
            onEntered: parent.hovered = true
            onExited:  parent.hovered = false
            onClicked: parent.clicked()
        }
    }

    // ── NavButton component ───────────────────────────────────────────────────
    component NavButton: Rectangle {
        property string label: ""
        property bool hovered: false
        signal clicked()

        width: 30; height: 30
        radius: tok.actionRadius
        color: !enabled ? "transparent"
               : hovered ? tok.sageSoft
               : tok.actionBg
        border.color: enabled ? tok.actionEdge : "transparent"
        border.width: 1

        Text {
            anchors.centerIn: parent
            text: parent.label
            font.pixelSize: 13
            color: parent.enabled ? tok.ink : tok.mute
        }

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            enabled: parent.enabled
            cursorShape: parent.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
            onEntered: parent.hovered = true
            onExited:  parent.hovered = false
            onClicked: parent.clicked()
        }
    }
}
