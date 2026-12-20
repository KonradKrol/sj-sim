import QtQuick 2.15
import QtQuick.Controls 2.15

// Button lying on the picture: its colours do not depend on the light or dark theme.
SButton {
    id: button
    property bool plain: false
    property bool toggled: false // shown now, without competing with the main action
    focusPolicy: Qt.TabFocus // a click leaves the keyboard to the picture
    dense: true
    font.pointSize: Theme.body
    foreground: primary ? Theme.stadium : checked ? Theme.stadium : Theme.snow
    leftPadding: Theme.dp(12); rightPadding: Theme.dp(12)
    implicitHeight: Math.max(Theme.dp(36),Theme.bodyMetrics.height+Theme.dp(12))
    implicitWidth: Math.max(Theme.dp(36),Math.ceil(contentItem.implicitWidth)+leftPadding+rightPadding)
    contentItem: Text {
        text: button.text; font: button.font; color: button.foreground
        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        wrapMode: Text.NoWrap; opacity: button.enabled ? 1 : .55
    }
    background: Rectangle {
        radius: Theme.controlRadius
        color: button.primary || button.checked ? (button.down ? Qt.darker(Theme.signal,1.15) : Theme.signal)
            : Qt.rgba(Theme.snow.r,Theme.snow.g,Theme.snow.b,button.down ? .26 : button.hovered ? .18 : button.plain ? 0 : .10)
        border.width: button.visualFocus ? Theme.focusBorder : 0
        border.color: button.primary || button.checked ? Theme.snow : Theme.signal
        Rectangle { visible: button.toggled; anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Theme.dp(3); leftMargin: Theme.dp(10); rightMargin: Theme.dp(10) } height: Theme.dp(2); radius: height/2; color: Theme.signal }
        opacity: button.enabled ? 1 : .5
        Behavior on color { ColorAnimation { duration: Theme.motion } }
    }
}
