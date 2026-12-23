import QtQuick 2.15
import QtQuick.Controls 2.15

// One choice of the 3D window: shows what is chosen, the list explains every possibility.
Jump3DButton {
    id: chooser
    property var tabs: []
    property int tab: 0
    property int initialTab: 0
    property string caption
    property var choices: []         // {name, note, key}
    property int current: 0
    property bool onAir: false       // this camera shows the picture now
    property string listName
    readonly property bool open: list.visible
    signal chosen(int index)
    plain: true
    text: choices[current] ? choices[current].name : ""
    Accessible.name: caption+": "+text
    implicitHeight: Theme.captionMetrics.height+Theme.dp(14)
    onClicked: {if(list.visible)list.close();else {tab=initialTab;list.open()}}
    implicitWidth: Math.ceil(answer.implicitWidth)+leftPadding+rightPadding
    contentItem: Item {
      implicitWidth: answer.implicitWidth; implicitHeight: answer.implicitHeight
      Row {
        id: answer
        anchors.centerIn: parent; spacing: Theme.dp(6)
        Rectangle { anchors.verticalCenter: parent.verticalCenter; width: Theme.dp(7); height: width; radius: width/2; color: chooser.onAir ? Theme.signal : "transparent"; border.width: 1; border.color: chooser.onAir ? Theme.signal : Theme.headerMuted }
        Text { anchors.verticalCenter: parent.verticalCenter; text: chooser.caption; color: Theme.headerMuted; font.family: Theme.bodyFamily; font.pointSize: Theme.caption }
        Text { anchors.verticalCenter: parent.verticalCenter; text: chooser.text; color: Theme.snow; font.family: Theme.bodyFamily; font.pointSize: Theme.caption; font.weight: Font.DemiBold }
        Text { anchors.verticalCenter: parent.verticalCenter; text: "▾"; color: Theme.headerMuted; font.pointSize: Theme.caption }
      }
    }
    Popup {
        id: list
        objectName: chooser.listName
        y: chooser.height+Theme.dp(6)
        width: Math.min(Theme.dp(350),Overlay.overlay ? Overlay.overlay.width-Theme.dp(24) : Theme.dp(350))
        height: Math.min(implicitHeight,Overlay.overlay ? Overlay.overlay.height-chooser.mapToItem(Overlay.overlay,0,0).y-chooser.height-Theme.dp(24) : implicitHeight)
        margins: Theme.dp(8); padding: Theme.dp(6)
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
        enter: PopupFade {}
        exit: PopupFade { leaving: true }
        background: Rectangle { color: Qt.rgba(Theme.stadium.r*.55,Theme.stadium.g*.55,Theme.stadium.b*.55,.95); radius: Theme.controlRadius+Theme.dp(2); border.width: 1; border.color: Qt.rgba(Theme.snow.r,Theme.snow.g,Theme.snow.b,.2) }
        onOpened: {const row=rows.itemAt(chooser.current);if(row)row.forceActiveFocus()}
        topPadding: chooser.tabs.length ? tabRow.height+Theme.dp(12) : padding
        Row {
            id: tabRow
            parent: list.background
            x: Theme.dp(6); y: Theme.dp(6)
            spacing: Theme.dp(2)
            Repeater {
                model: chooser.tabs
                Jump3DButton {
                    width: (list.width-Theme.dp(12)-(chooser.tabs.length-1)*tabRow.spacing)/chooser.tabs.length
                    text: modelData; checked: chooser.tab===index
                    font.pointSize: Theme.caption
                    onClicked: {chooser.tab=index;scroll.contentY=0}
                }
            }
        }
        contentItem: Flickable {
            id: scroll
            implicitHeight: column.implicitHeight; contentHeight: column.implicitHeight; clip: true
            boundsBehavior: Flickable.StopAtBounds
            Column {
                id: column
                width: parent.width; spacing: Theme.dp(2)
                Repeater {
                    id: rows
                    model: chooser.choices
                    Button {
                        id: row
                        required property var modelData
                        required property int index
                        readonly property bool selected: index===chooser.current
                        objectName: chooser.listName+index
                        width: column.width; hoverEnabled: true
                        leftPadding: Theme.dp(10); rightPadding: Theme.dp(10); topPadding: Theme.dp(6); bottomPadding: Theme.dp(6)
                        Accessible.role: Accessible.RadioButton; Accessible.name: modelData.name; Accessible.description: modelData.note || ""; Accessible.checked: selected
                        KeyNavigation.up: rows.itemAt(index-1); KeyNavigation.down: rows.itemAt(index+1)
                        Keys.onReturnPressed: clicked()
                        Keys.onEnterPressed: clicked()
                        onClicked: {chooser.chosen(index);list.close()}
                        contentItem: Item {
                            implicitHeight: texts.implicitHeight
                            Column {
                                id: texts
                                width: parent.width-key.width-Theme.dp(10)
                                Text { width: parent.width; text: row.modelData.name; color: row.selected ? Theme.stadium : Theme.snow; font.family: Theme.bodyFamily; font.pointSize: Theme.body; font.weight: Font.DemiBold; elide: Text.ElideRight }
                                Text { width: parent.width; visible: text.length>0; text: row.modelData.note || ""; color: row.selected ? Theme.stadium : Theme.headerMuted; font.family: Theme.bodyFamily; font.pointSize: Theme.caption; wrapMode: Text.WordWrap }
                            }
                            Text { id: key; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; text: row.modelData.key || ""; color: row.selected ? Theme.stadium : Theme.headerMuted; font.family: Theme.mono; font.pointSize: Theme.caption }
                        }
                        background: Rectangle {
                            radius: Theme.controlRadius
                            color: row.selected ? Theme.signal : Qt.rgba(Theme.snow.r,Theme.snow.g,Theme.snow.b,row.down ? .22 : row.hovered ? .12 : 0)
                            border.width: row.visualFocus ? Theme.focusBorder : 0; border.color: row.selected ? Theme.snow : Theme.signal
                        }
                    }
                }
            }
        }
    }
}
