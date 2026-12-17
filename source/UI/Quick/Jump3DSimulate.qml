import QtQuick 2.15
import QtQuick.Controls 2.15

// Jumps that nobody wants to watch: a few, the rest of the group or round, or everything to the end.
Jump3DButton {
    id: simulate
    property bool team: false
    property int remaining: 1       // jumps left in this round (in a team competition: in this group)
    property bool lastRound: false
    property string roundName
    property int amount: 5
    readonly property bool open: menu.visible
    readonly property int chosen: Math.max(1,Math.min(amount,team ? 200 : remaining))
    signal requested(string part,int count)
    function show() {if(enabled)menu.open()}
    function ask(part,count) {menu.close();requested(part,count)}
    function jumps(count) {const ten=count%100,one=count%10;return count===1 ? qsTr("1 skok") : one>=2 && one<=4 && !(ten>=12 && ten<=14) ? qsTr("%1 skoki").arg(count) : qsTr("%1 skoków").arg(count)}
    text: qsTr("Symuluj ▾"); toggled: open
    Accessible.name: qsTr("Symuluj skoki bez oglądania")
    hint: open ? "" : qsTr("Rozegraj skoki bez oglądania: kilka, całą serię albo wszystko do końca (klawisz N)")
    onClicked: menu.visible ? menu.close() : menu.open()
    component Choice: Button {
        id: choice
        property string note
        width: parent.width; hoverEnabled: true
        leftPadding: Theme.dp(12); rightPadding: Theme.dp(12); topPadding: Theme.dp(8); bottomPadding: Theme.dp(8)
        Accessible.name: text+". "+note
        contentItem: Column {
            Label { width: parent.width; text: choice.text; color: Theme.snow; font.family: Theme.bodyFamily; font.pointSize: Theme.body; font.weight: Font.DemiBold; wrapMode: Text.WordWrap }
            Label { width: parent.width; visible: text.length>0; text: choice.note; color: Theme.headerMuted; font.family: Theme.bodyFamily; font.pointSize: Theme.caption; wrapMode: Text.WordWrap }
        }
        background: Rectangle { radius: Theme.controlRadius; color: Qt.rgba(1,1,1,choice.down ? .22 : choice.hovered || choice.visualFocus ? .14 : 0); border.width: choice.visualFocus ? Theme.focusBorder : 0; border.color: Theme.signal }
    }
    Popup {
        id: menu
        objectName: "jump3DSimulateMenu"
        y: -height-Theme.dp(12); x: simulate.width-width
        width: Math.min(Theme.dp(320),Overlay.overlay ? Overlay.overlay.width-Theme.dp(24) : Theme.dp(320))
        margins: Theme.dp(8); padding: Theme.dp(8)
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
        enter: PopupFade {}
        exit: PopupFade { leaving: true }
        property bool sure: false
        onOpened: {sure=false;few.forceActiveFocus()}
        background: Rectangle { color: Qt.rgba(Theme.stadium.r*.55,Theme.stadium.g*.55,Theme.stadium.b*.55,.96); radius: Theme.controlRadius+Theme.dp(2); border.width: 1; border.color: Qt.rgba(1,1,1,.16) }
        contentItem: Column {
            spacing: Theme.dp(2)
            Item {
                width: parent.width; height: few.height+Theme.dp(12)
                Row {
                    anchors { left: parent.left; leftMargin: Theme.dp(6); verticalCenter: parent.verticalCenter } spacing: Theme.dp(2)
                    Jump3DButton { objectName: "jump3DSimulateLess"; text: "−"; plain: true; autoRepeat: true; enabled: simulate.chosen>1; Accessible.name: qsTr("Mniej skoków"); onClicked: simulate.amount=simulate.chosen-1 }
                    Label { width: Theme.dp(38); height: few.height; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; text: simulate.chosen; color: Theme.snow; font.family: Theme.mono; font.pointSize: Theme.section; font.weight: Font.DemiBold }
                    Jump3DButton { objectName: "jump3DSimulateMore"; text: "+"; plain: true; autoRepeat: true; enabled: simulate.chosen<(simulate.team ? 200 : simulate.remaining); Accessible.name: qsTr("Więcej skoków"); onClicked: simulate.amount=simulate.chosen+1 }
                }
                Jump3DButton {
                    id: few
                    objectName: "jump3DSimulateJumps"
                    anchors { right: parent.right; rightMargin: Theme.dp(6); verticalCenter: parent.verticalCenter }
                    primary: true; text: qsTr("Symuluj %1").arg(simulate.jumps(simulate.chosen)); onClicked: simulate.ask("jumps",simulate.chosen)
                }
            }
            Rectangle { width: parent.width; height: 1; color: Qt.rgba(1,1,1,.14) }
            Choice { objectName: "jump3DSimulateGroup"; visible: simulate.team; text: qsTr("Do końca grupy"); onClicked: simulate.ask("group",0) }
            Choice { objectName: "jump3DSimulateRound"; text: simulate.lastRound ? qsTr("Do końca zawodów") : qsTr("Do końca serii"); note: simulate.team ? "" : qsTr("Zostało: %1.").arg(simulate.jumps(simulate.remaining)); onClicked: simulate.ask("round",0) }
            Choice {
                objectName: "jump3DSimulateAll"; visible: !simulate.lastRound
                text: menu.sure ? qsTr("Na pewno? Kliknij jeszcze raz") : qsTr("Do końca zawodów")
                note: qsTr("Wszystkie pozostałe serie. Tego nie da się cofnąć.")
                onClicked: if(menu.sure)simulate.ask("competition",0);else menu.sure=true
            }
        }
    }
}
