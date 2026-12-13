import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import SjSim 1.0

// Modal 3D preview. In a competition it performs the real jumps one after another;
// opened from the main menu it offers trial jumps only.
Popup {
    id: popup
    objectName: "jump3DWindow"
    property bool competition: true
    property bool panelOpen: !competition
    property bool trialShown: !competition
    readonly property bool small: width<Theme.dp(760) || height<Theme.dp(520)
    readonly property bool jumping: competition && Number(ui.context.liveStage || 0)>0 && Number(ui.context.liveStage)<5
    readonly property bool roundPause: competition && (!!ui.context.roundComplete || !!nextControl && nextControl.values.available===true)
    readonly property bool complete: competition && !!ui.context.complete
    readonly property var jumpControl: competition ? ui.find("pushButton_jump") : null
    readonly property var nextControl: competition ? ui.find("pushButton_goToNext") : null
    readonly property var nameNode: competition ? ui.find("label_nameAndSurname") : null
    readonly property bool settled: !jumping && !trial.busy && (scene.finished || !scene.called || !scene.playing)
    readonly property bool canJump: competition && settled && !complete && !roundPause && !!jumpControl && jumpControl.values.enabled
    parent: Overlay.overlay
    modal: true; focus: true
    readonly property real gap: parent && parent.width>Theme.dp(900) ? Math.round(Theme.dp(14)) : 0 // whole pixels keep the picture sharp
    width: parent ? parent.width-2*gap : 800
    height: parent ? parent.height-2*gap : 600
    x: gap; y: gap
    padding: 0
    closePolicy: Popup.NoAutoClose
    enter: PopupFade {}
    exit: PopupFade { leaving: true }
    function nextJump() {
        if(!canJump)return
        trialShown=false;trial.clear();ui.jumpIn3D()
    }
    function trialJump() {
        if(jumping || scene.playing)return
        trialShown=true;trial.jump(scene)
        if(small)panelOpen=false
    }
    onOpened: {
        if(competition) {
            ui.openJump3D(scene)
            if(canJump)nextJump()
        } else trial.showHill(scene)
        stage.forceActiveFocus()
    }
    onAboutToHide: if(competition){ui.setLiveConfigurationOpen(false);ui.closeJump3D()}
    // Choosing settings must not be interrupted by an automatic jump.
    onPanelOpenChanged: if(competition && opened)ui.setLiveConfigurationOpen(panelOpen)
    onJumpingChanged: if(jumping)trialShown=false
    Overlay.modal: Rectangle { color: "#a0000810" }
    background: Rectangle { color: "#070d16" }
    contentItem: FocusScope {
        id: stage
        clip: true
        Keys.onPressed: function(event) {
            event.accepted=true
            if(event.key===Qt.Key_Escape)popup.close()
            else if(event.key>=Qt.Key_1 && event.key<=Qt.Key_4)scene.camera=event.key-Qt.Key_1
            else if(event.key===Qt.Key_R && scene.hasJump && popup.settled)scene.replay()
            else event.accepted=false
        }
        Jump3DView {
            id: scene
            objectName: "jump3DScene"
            anchors.fill: parent
            reducedMotion: Theme.motion===0
            Accessible.role: Accessible.Graphic
            Accessible.name: qsTr("Animacja skoku w 3D")
            opacity: ready ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.motion*3 } }
        }
        Jump3DTrial { id: trial }
        Column {
            anchors.centerIn: parent; width: Math.min(Theme.dp(460),parent.width-Theme.dp(40)); spacing: Theme.dp(10)
            visible: !scene.ready || scene.error.length>0
            Label { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.heading; font.weight: Theme.displayWeight; text: scene.error.length ? qsTr("Podgląd 3D nie działa na tym komputerze") : qsTr("Przygotowuję skocznię…") }
            Label { visible: scene.error.length>0; width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; color: Theme.headerMuted; font.pointSize: Theme.body; text: qsTr("Karta graficzna lub jej sterownik nie obsługuje OpenGL 3.3. Wyniki skoków zapisują się normalnie.") }
        }

        Item {
            id: hud
            anchors { left: parent.left; top: parent.top; bottom: parent.bottom; margins: Theme.dp(popup.small ? 8 : 14) }
            width: parent.width-2*anchors.margins-(popup.small ? 0 : side.width*side.openness)

            // What is on the screen.
            Item {
                id: titleBar
                width: Math.min(titleRow.implicitWidth+Theme.dp(24),parent.width-closeButton.width-settingsButton.width-Theme.dp(24)); height: closeButton.height
                Jump3DGlass { anchors.fill: parent }
                RowLayout {
                    id: titleRow
                    anchors.fill: parent; anchors.leftMargin: Theme.dp(12); anchors.rightMargin: Theme.dp(12); spacing: Theme.dp(10)
                    Label { text: popup.competition ? (ui.context.hillName || "")+(ui.context.hillSize ? " HS"+Math.round(ui.context.hillSize) : "") : trial.hills[trial.values.hill] || ""; color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight; elide: Text.ElideRight; Layout.fillWidth: true; Layout.minimumWidth: 0 }
                    Rectangle {
                        visible: !popup.small
                        implicitWidth: tag.implicitWidth+Theme.dp(12); implicitHeight: tag.implicitHeight+Theme.dp(4); radius: Theme.dp(3); color: "transparent"; border.width: 1; border.color: Theme.signal
                        Label { id: tag; anchors.centerIn: parent; text: qsTr("Eksperyment"); color: Theme.signal; font.pointSize: Theme.caption-1; font.weight: Font.DemiBold }
                    }
                }
            }
            Jump3DButton { id: settingsButton; objectName: "jump3DSettings"; visible: !popup.panelOpen; anchors.right: closeButton.left; anchors.rightMargin: Theme.dp(8); text: qsTr("Ustawienia"); hint: qsTr("Jakość obrazu, pora dnia, wiatr i skok próbny"); background: GlassBack { control: settingsButton } onClicked: popup.panelOpen=true }
            Jump3DButton { id: closeButton; objectName: "jump3DClose"; anchors.right: parent.right; text: qsTr("Zamknij"); hint: popup.jumping ? qsTr("Wróć do konkursu. Wynik skoku jest już zapisany.") : ""; background: GlassBack { control: closeButton } onClicked: popup.close() }

            // Cameras: below the title on narrow screens, in the middle otherwise.
            Item {
                id: cameras
                objectName: "jump3DCameras"
                readonly property bool fits: parent.width-titleBar.width-closeButton.width-(settingsButton.visible ? settingsButton.width : 0)-Theme.dp(40)>=width
                width: cameraRow.implicitWidth+Theme.dp(8); height: cameraRow.implicitHeight+Theme.dp(8)
                x: fits ? Math.max(titleBar.width+Theme.dp(12),Math.min((parent.width-width)/2,parent.width-closeButton.width-(settingsButton.visible ? settingsButton.width+Theme.dp(8) : 0)-width-Theme.dp(12))) : 0
                y: fits ? (closeButton.height-height)/2 : closeButton.height+Theme.dp(8)
                Jump3DGlass { anchors.fill: parent }
                Row {
                    id: cameraRow
                    anchors.centerIn: parent; spacing: Theme.dp(2)
                    Repeater {
                        model: [qsTr("Transmisja"),qsTr("Zbliżenia"),qsTr("Za skoczkiem"),qsTr("Oczami skoczka")]
                        Jump3DButton {
                            required property string modelData
                            required property int index
                            objectName: "jump3DCamera"+index
                            plain: true; text: modelData; checked: scene.camera===index; font.pointSize: Theme.caption
                            hint: qsTr("Kamera: %1 (klawisz %2)").arg(modelData).arg(index+1)
                            implicitHeight: Theme.captionMetrics.height+Theme.dp(12)
                            Accessible.role: Accessible.RadioButton
                            onClicked: scene.camera=index
                        }
                    }
                }
            }

            // Measurements while the athlete is moving.
            Item {
                id: telemetry
                objectName: "jump3DTelemetry"
                readonly property bool shown: scene.playing && scene.hasJump && scene.phase>0 && scene.phase<4
                opacity: shown ? 1 : 0
                visible: opacity>0
                Behavior on opacity { NumberAnimation { duration: Theme.motion*2 } }
                anchors { right: parent.right; bottom: actions.top; bottomMargin: Theme.dp(10) }
                width: telemetryRow.implicitWidth+Theme.dp(28); height: telemetryRow.implicitHeight+Theme.dp(14)
                Jump3DGlass { anchors.fill: parent }
                Row {
                    id: telemetryRow
                    anchors.centerIn: parent; spacing: Theme.dp(18)
                    Jump3DReading { caption: qsTr("Prędkość"); widest: "888,8"; unit: "km/h"; value: scene.speed; decimals: 1 }
                    Jump3DReading { visible: scene.phase===2; caption: qsTr("Nad śniegiem"); widest: "88,8"; unit: "m"; value: scene.height; decimals: 1 }
                    Row {
                        spacing: Theme.dp(8)
                        Jump3DReading { caption: scene.headWind>=0 ? qsTr("Wiatr pod narty") : qsTr("Wiatr w plecy"); widest: "8,8"; captionWidest: qsTr("Wiatr pod narty"); unit: "m/s"; value: Math.abs(scene.headWind); decimals: 1; valueColor: scene.headWind>=0 ? "#d3f07e" : "#ff9a88" }
                    }
                }
            }

            Jump3DCard {
                id: card
                anchors { left: parent.left; bottom: parent.bottom; bottomMargin: popup.small ? actions.height+Theme.dp(8) : 0 }
                width: Math.min(Theme.dp(400),parent.width)
                trial: popup.trialShown
                summary: popup.trialShown ? trial.summary : ui.jumpSummary
                readonly property bool shown: scene.called && !!summary.name
                opacity: shown ? 1 : 0
                visible: opacity>0
                Behavior on opacity { NumberAnimation { duration: Theme.motion*2 } }
            }

            // Decisions after the jump.
            Item {
                id: actions
                objectName: "jump3DActions"
                anchors { right: parent.right; bottom: parent.bottom }
                width: actionRow.implicitWidth+Theme.dp(20); height: actionRow.implicitHeight+Theme.dp(20)
                Jump3DGlass { anchors.fill: parent }
                Row {
                    id: actionRow
                    anchors.centerIn: parent; spacing: Theme.dp(8)
                    Column {
                        visible: popup.competition && popup.canJump && scene.called
                        anchors.verticalCenter: parent.verticalCenter
                        rightPadding: Theme.dp(6); leftPadding: Theme.dp(4)
                        Label { text: qsTr("Na belce"); color: Theme.headerMuted; font.pointSize: Theme.caption-1 }
                        Label { objectName: "jump3DNext"; text: popup.nameNode ? popup.nameNode.values.text : ""; color: Theme.snow; font.pointSize: Theme.body; font.weight: Font.DemiBold; elide: Text.ElideRight; width: Math.min(implicitWidth,Theme.dp(popup.small ? 120 : 220)) }
                    }
                    Label { visible: popup.complete && !scene.playing; anchors.verticalCenter: parent.verticalCenter; leftPadding: Theme.dp(6); rightPadding: Theme.dp(6); text: qsTr("Koniec konkursu"); color: Theme.snow; font.pointSize: Theme.body }
                    Jump3DButton { objectName: "jump3DSkip"; visible: scene.playing; text: qsTr("Przejdź do wyniku"); hint: qsTr("Pomiń resztę animacji"); onClicked: scene.skipToResult() }
                    Jump3DButton { visible: !scene.playing; objectName: "jump3DReplay"; text: qsTr("Powtórka"); hint: qsTr("Obejrzyj skok jeszcze raz (klawisz R)"); enabled: scene.hasJump && popup.settled; onClicked: scene.replay() }
                    Jump3DButton {
                        objectName: "jump3DPrimary"
                        visible: !scene.playing && !popup.complete && (popup.competition || !popup.panelOpen) // the panel has its own button
                        readonly property bool round: popup.roundPause
                        text: !popup.competition ? (trial.summary.name ? qsTr("Kolejny skok próbny") : qsTr("Oddaj skok próbny")) : round && popup.nextControl ? popup.nextControl.values.text : qsTr("Następny skok")
                        primary: true
                        enabled: !popup.competition ? popup.settled : round ? popup.settled && !!popup.nextControl && popup.nextControl.values.enabled : popup.canJump
                        onClicked: if(!popup.competition)popup.trialJump();else if(round)ui.activate(popup.nextControl.values.id);else popup.nextJump()
                    }
                }
            }
        }

        Item {
            id: side
            readonly property real openness: slide
            property real slide: popup.panelOpen ? 1 : 0
            Behavior on slide { NumberAnimation { duration: Theme.motion*1.5; easing.type: Easing.OutCubic } }
            anchors { top: parent.top; bottom: parent.bottom }
            width: popup.small ? Math.min(Theme.dp(360),parent.width) : Theme.dp(330)
            x: parent.width-width*slide
            visible: slide>0
            MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onWheel: wheel.accepted=true }
            Jump3DPanel {
                anchors.fill: parent
                scene: scene; trial: trial; competition: popup.competition
                jumpAllowed: popup.settled && !popup.jumping
                onCloseRequested: {popup.panelOpen=false;stage.forceActiveFocus()}
                onJumpRequested: popup.trialJump()
            }
        }
    }
    component GlassBack: Item {
        property var control
        Jump3DGlass { anchors.fill: parent }
        Rectangle { anchors.fill: parent; radius: Theme.controlRadius+Theme.dp(2); color: Theme.snow; opacity: parent.control.down ? .22 : parent.control.hovered ? .12 : 0 }
        Rectangle { anchors.fill: parent; radius: Theme.controlRadius+Theme.dp(2); color: "transparent"; border.width: parent.control.visualFocus ? Theme.focusBorder : 0; border.color: Theme.signal }
    }
}
