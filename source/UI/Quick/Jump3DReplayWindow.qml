import QtQuick 2.15
import QtQuick.Controls 2.15
import SjSim 1.0

// The last jump once more, for whoever follows the competition in the tables. It changes nothing in the event.
Popup {
    id: popup
    objectName: "jump3DReplayWindow"
    property string title
    parent: Overlay.overlay
    modal: true; focus: true
    readonly property real gap: parent && parent.width>Theme.dp(900) ? Math.round(Theme.dp(60)) : 0
    width: parent ? parent.width-2*gap : 800
    height: parent ? parent.height-gap : 600
    x: gap; y: Math.round(gap/2)
    padding: 0
    closePolicy: Popup.NoAutoClose
    enter: PopupFade {}
    exit: PopupFade { leaving: true }
    Overlay.modal: Rectangle { color: "#a0000810" }
    background: Rectangle { color: "#070d16" }
    function again() {scene.replay();scene.forceActiveFocus()}
    onOpened: {
        ui.setLiveConfigurationOpen(true) // no automatic jump behind the replay
        if(ui.replayJump3D(scene))scene.replay();else missing=true
        scene.forceActiveFocus()
    }
    onAboutToHide: ui.setLiveConfigurationOpen(false)
    property bool missing: false
    contentItem: FocusScope {
        clip: true
        Keys.onPressed: function(event) {
            event.accepted=true
            if(event.key===Qt.Key_Escape)popup.close()
            else if(event.key===Qt.Key_R || event.key===Qt.Key_P){if(!event.isAutoRepeat)popup.again()}
            else if(event.key===Qt.Key_Space){if(!event.isAutoRepeat){if(scene.playing)scene.paused=!scene.paused;else popup.again()}}
            else event.accepted=false
        }
        Jump3DView {
            id: scene
            objectName: "jump3DReplayScene"
            focus: true
            anchors.fill: parent
            reducedMotion: Theme.motion===0
            Accessible.role: Accessible.Graphic
            Accessible.name: qsTr("Powtórka skoku w 3D")
            opacity: ready ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.motion*3 } }
        }
        Label {
            anchors.centerIn: parent; width: Math.min(Theme.dp(460),parent.width-Theme.dp(40))
            visible: !scene.ready || popup.missing || scene.error.length>0
            horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.heading; font.weight: Theme.displayWeight
            text: scene.error.length ? qsTr("Podgląd 3D nie działa na tym komputerze") : popup.missing ? qsTr("Nie ma jeszcze skoku do powtórzenia") : qsTr("Przygotowuję skocznię…")
        }
        Item {
            anchors { left: parent.left; top: parent.top; margins: Theme.dp(14) }
            width: name.implicitWidth+Theme.dp(24); height: closeButton.height
            Jump3DGlass { anchors.fill: parent }
            Label { id: name; anchors.centerIn: parent; text: qsTr("Powtórka")+(popup.title.length ? " · "+popup.title : ""); color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight }
        }
        Jump3DButton { id: closeButton; objectName: "jump3DReplayClose"; anchors { right: parent.right; top: parent.top; margins: Theme.dp(14) } text: qsTr("Zamknij"); onClicked: popup.close() }
        Item {
            anchors { right: parent.right; bottom: parent.bottom; margins: Theme.dp(14) }
            width: row.implicitWidth+Theme.dp(20); height: row.implicitHeight+Theme.dp(20)
            Jump3DGlass { anchors.fill: parent }
            Row {
                id: row
                anchors.centerIn: parent; spacing: Theme.dp(8)
                SChoice {
                    objectName: "jump3DReplayStyle"
                    width: Theme.dp(250)
                    model: [qsTr("Klasyczna telewizyjna"),qsTr("Zbliżenia w zwolnionym tempie"),qsTr("Długi obiektyw z wieży"),qsTr("Zwykłe kamery")]
                    currentIndex: scene.replayStyle
                    Accessible.name: qsTr("Sposób pokazania powtórki")
                    onActivated: function(index){scene.replayStyle=index;popup.again()}
                }
                Jump3DButton { objectName: "jump3DReplayPause"; visible: scene.playing; text: scene.paused ? qsTr("Wznów") : qsTr("Pauza"); onClicked: {scene.paused=!scene.paused;scene.forceActiveFocus()} }
                Jump3DButton { objectName: "jump3DReplayAgain"; primary: true; enabled: scene.hasJump; text: qsTr("Jeszcze raz"); onClicked: popup.again() }
            }
        }
    }
}
