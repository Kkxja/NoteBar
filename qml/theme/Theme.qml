pragma Singleton

import QtQuick

QtObject {
    readonly property color window: "#0097b2"
    readonly property color surface: "#fff3c2"
    readonly property color card: "#fff9eb"

    readonly property color accent: "#0097b2"
    readonly property color accentLight: "#d7eef0"

    readonly property color text: "#3d2500"
    readonly property color muted: "#a6a6a6"

    readonly property color border: "#3d2500"
    readonly property color divider: "#c1baa2"
    readonly property color inactive: "#e1d9bb"

    readonly property int windowRadius: 11
    readonly property int surfaceRadius: 11
    readonly property int tabRadius: 13
    readonly property int filterRadius: 48

    readonly property int panelWidth: 383

    readonly property int headerHeight: 56
    readonly property int tabHeight: 56
    readonly property int filterHeight: 40
    readonly property int searchHeight: 30
    readonly property int addButtonSize: 32

    readonly property int contentHorizontalMargin: 10
    readonly property int contentVerticalMargin: 8

    readonly property int sidebarWidth: 32
    readonly property int sidebarSpacing: 8
    readonly property int scrollBarWidth: 6
}