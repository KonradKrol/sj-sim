import QtQuick 2.15

// Dark translucent plate that keeps text readable over the moving picture.
Rectangle {
    color: Qt.rgba(Theme.stadium.r*.55,Theme.stadium.g*.55,Theme.stadium.b*.55,.80)
    radius: Theme.controlRadius+Theme.dp(2)
    border.width: 1
    border.color: Qt.rgba(Theme.snow.r,Theme.snow.g,Theme.snow.b,.14)
    Accessible.ignored: true
}
