import QtQuick 2.15

Item {
    id: bib
    property string shade: ""
    visible: shade.length > 0
    anchors.verticalCenter: parent.verticalCenter
    width: visible ? Theme.dp(16) : 0
    height: width
    Accessible.ignored: true
    Repeater {
        model: bib.visible ? 2 : 0
        Rectangle {
            x: bib.width * (index ? .62 : .1)
            width: bib.width * .28; height: bib.height * .44
            radius: width * .25
            color: bib.shade || "transparent"
        }
    }
    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width; height: parent.height * .72
        radius: width * .13
        color: bib.shade || "transparent"
        border.width: 1; border.color: Qt.rgba(1,1,1,.42)
        Rectangle {
            anchors.centerIn: parent
            width: parent.width * .55; height: parent.height * .22
            color: parent.color.hslLightness > .55 ? "#60202a38" : "#afffffff"
        }
    }
}
