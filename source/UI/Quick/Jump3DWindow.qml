import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import SjSim 1.0

// Modal 3D view. In a competition it is the whole event: the athlete on the beam, the real jump,
// the result, the standings and the next athlete. Opened from the main menu it offers trial jumps only.
Popup {
    id: popup
    objectName: "jump3DWindow"
    property bool competition: true
    property bool panelOpen: !competition
    property bool trialShown: !competition
    // The inrun cameras in the order of the list and of the keys.
    readonly property var inrunOrder: [Jump3DView.InrunGate,Jump3DView.InrunTable,Jump3DView.InrunRail,Jump3DView.InrunFree,Jump3DView.InrunStand,Jump3DView.InrunHalf,Jump3DView.InrunSame]
    readonly property bool small: width<Theme.dp(760) || height<Theme.dp(520)
    readonly property bool wholeOnAir: scene.wholeCamera!==Jump3DView.WholeNone
    readonly property bool jumping: competition && Number(ui.context.liveStage || 0)>0 && Number(ui.context.liveStage)<5
    readonly property bool roundPause: competition && (!!ui.context.roundComplete || !!nextControl && nextControl.values.available===true)
    readonly property bool complete: competition && !!ui.context.complete
    readonly property var jumpControl: competition ? ui.find("pushButton_jump") : null
    readonly property var nextControl: competition ? ui.find("pushButton_goToNext") : null
    readonly property var nameNode: competition ? ui.find("label_nameAndSurname") : null
    readonly property bool settled: !jumping && !trial.busy && (scene.finished || !scene.called || !scene.playing)
    // During a jump the controls leave the picture until the pointer moves.
    readonly property bool controlsShown: !scene.playing && !scene.celebrating || scene.paused || !scene.pointerResting || panelOpen || inrunChooser.open || flightChooser.open || wholeChooser.open || zoomChooser.open || simulateButton.open
    // Between two jumps: the result first, then the next athlete on the beam.
    readonly property bool atBeam: competition && scene.waiting
    // The result stays with the number of its athlete, although the next one is already called.
    property int jumped: 0
    readonly property int athleteShown: scene.called && !atBeam && jumped>0 ? jumped : Number(ui.context.athlete || 1)
    onAtBeamChanged: if(!atBeam)jumped=Number(ui.context.athlete || 1)
    // Every round begins with a look at the hill and its title.
    readonly property bool opening: canJump && opened && !scene.called && !scene.waiting
    property bool starting: false
    property bool standingsClosed: false // the final table was put away by the viewer
    // Television: cards before the event, between the rounds and after the end.
    readonly property bool presenting: broadcast.active
    property bool previewed: false     // the preview has ended, the first athlete comes at once
    property int breakShown: 0         // the last round with its break on the screen
    property bool endingShown: false
    readonly property bool endingAwaited: competition && !endingShown && appearance.broadcastResults
    // Jumps that followed by themselves go on after the break, with the next round.
    property bool automaticRound: false
    function customize() {if(programmeSettings.active)return;programmeSettings.heldBefore=broadcast.held;broadcast.held=true;programmeSettings.active=true}
    function present(part) {return competition && (part==="before" ? appearance.broadcastPreview : appearance.broadcastResults) && broadcast.start(part,scene.programme(part,ui.broadcast(part)))}
    // The break belongs to the button of the next round: it shows the cards first, then the round begins.
    function nextRound() {
        if(!roundPause || complete || !nextControl || !nextControl.values.enabled)return
        const round=Number(ui.context.round || 1)
        if(ui.context.roundComplete && breakShown!==round){breakShown=round;if(present("between"))return}
        ui.activate(nextControl.values.id)
    }
    // Jumps that nobody watches.
    property bool simulating: false
    function simulate(part,count) {
        if(!canJump || starting || simulating)return
        simulating=true;previewed=true;skipped=true;autoReplay.stop();notices.clear();ui.simulateIn3D(part,count)
    }
    function simulated() {
        simulating=false
        if(!opened)return
        if(complete || roundPause)ui.openJump3D(scene) // the whole hill; the results and the break follow
        else showNext(true)
        scene.forceActiveFocus()
    }
    function presented(part) {
        scene.forceActiveFocus()
        scene.stopPresenting()
        if(part==="before"){previewed=true;followByItself()}
        else if(part==="between"){if(roundPause && nextControl && nextControl.values.enabled)ui.activate(nextControl.values.id)}
        else if(part==="ending" && canCelebrate)celebrate()
    }
    // The best three on the podium, once by itself and then whenever the viewer asks for it.
    readonly property bool canCelebrate: complete && !!ui.context.ceremony && settled && scene.ready && !scene.playing
    readonly property bool canShowEnding: complete && settled && scene.ready && !scene.playing && !scene.celebrating
                                          && (appearance.broadcastResults || canCelebrate)
    readonly property bool tableTime: roundPause || complete
    readonly property bool standingsShown: competition && (tableTime && settled && !scene.playing ? !standingsClosed : scene.standingsShown)
    readonly property string phaseName: !competition ? "" : ui.context.qualifications && Number(ui.context.roundCount || 1)===1 ? qsTr("Kwalifikacje") : qsTr("Seria %1 z %2").arg(Math.min(ui.context.round || 1,ui.context.roundCount || 1)).arg(ui.context.roundCount || 1)
    readonly property bool blocked: competition && opened && !jumping && !starting && (panelOpen || scene.replaying || autoReplay.running || presenting || breakSoon.running || programmeSettings.active || simulating || simulateButton.open)
    readonly property string nextKey: competition ? [ui.context.athlete,ui.context.round,ui.context.group,gateNode ? gateNode.values.value : 0,ui.context.windPreviewTime,ui.context.windValue,nameNode ? nameNode.values.text : "",
        beatNode ? beatNode.values.text : "",advanceNode ? advanceNode.values.text : ""].join("|") : ""
    // The lines on the snow follow the same values as the panel with the conditions.
    readonly property var beatNode: competition ? ui.find("label_toBeatDistance") : null
    readonly property var advanceNode: competition ? ui.find("label_toAdvancementDistance") : null
    readonly property var gateNode: competition ? ui.find("spinBox_actualGate") : null
    readonly property bool canJump: competition && !presenting && !simulating && settled && !complete && !roundPause && !!jumpControl && jumpControl.values.enabled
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
        if(!canJump || starting)return
        trialShown=false;starting=true;ui.jumpIn3D()
    }
    // The next athlete takes a seat on the beam; a short dark moment separates the two pictures.
    function showNext(cut) {
        if(!canJump || scene.playing)return
        if(cut || Theme.motion===0 || scene.waiting)seat()
        else if(!curtain.running)curtain.start()
    }
    function beginRound() {
        const first=Number(ui.context.athlete || 1)===1 && !(Number(ui.context.group || 1)>1)
        if(first && scene.called)ui.openJump3D(scene) // back to the view of the whole hill
        if(!first)showNext(true)
        if(automaticRound && !complete && !roundPause)ui.setAutomaticPlayback(true)
        followByItself()
    }
    // A curtain that began before the last result must not open the ceremony: the cards of the end come first.
    function seat() {notices.clear();if(!canCelebrate)ui.awaitJump3D();else if(!endingAwaited && !presenting)ui.celebrateJump3D()}
    function showEnding() {
        if(!canShowEnding || presenting)return
        if(curtain.running){curtain.stop();dark.opacity=0}
        autoReplay.stop()
        endingShown=true
        if(appearance.broadcastResults)present("ending")
        else celebrate()
    }
    function celebrate() {
        if(!canCelebrate || scene.celebrating)return
        if(Theme.motion===0)seat()
        else curtain.restart()
    }
    // Who watches: the usual cameras, a fan on the stands or one of the judges. For fans and judges the
    // jumps follow by themselves; afterwards the competition goes on as it did before.
    readonly property int role: competition ? scene.role : Jump3DView.Viewer
    property bool automaticBefore: false
    function setRole(role) {
        if(role===scene.role)return
        if(scene.role===Jump3DView.Viewer)automaticBefore=!!ui.context.automaticPlayback
        if(role===Jump3DView.Judge)scene.booth=Math.floor(Math.random()*5)
        scene.role=role
        ui.setJudgeSeat(role===Jump3DView.Judge ? scene.booth : -1)
        if(role===Jump3DView.Viewer)ui.setAutomaticPlayback(automaticBefore);else followByItself()
    }
    function followByItself() {if(role!==Jump3DView.Viewer && scene.roleAutomatic && !complete && !roundPause)ui.setAutomaticPlayback(true)}
    property bool helpShown: false
    // The picture as it is now, into the pictures folder.
    function savePicture() {
        const path=scene.picturePath()
        scene.grabToImage(function(result){toast.show(result.saveToFile(path) ? qsTr("Zapisano obraz: %1").arg(path) : qsTr("Nie udało się zapisać obrazu."))})
    }
    // The standings of the season take the same place; the choice is shared with the ordinary view of the competition.
    readonly property bool seasonAvailable: competition && !!ui.context.seasonStandings
    readonly property bool seasonShown: seasonAvailable && appearance.virtualStandings && !startListShown
    function toggleSeason() {
        if(!seasonAvailable)return
        const shown=seasonShown
        startListShown=false;appearance.virtualStandings=!shown
    }
    function toggleStandings() {
        if(seasonShown){appearance.virtualStandings=false;if(standingsShown)return}
        if(startListShown){startListShown=false;if(standingsShown)return} // K brings the standings back in place of the start list
        if(tableTime && settled && !scene.playing)standingsClosed=!standingsClosed
        else scene.standingsShown=!scene.standingsShown
    }
    // The start list takes the place of the standings, never both at once.
    property bool startListShown: false
    function toggleStartList() {startListShown=!startListShown}
    function trialJump() {
        if(jumping || scene.playing)return
        trialShown=true;skipped=false;autoReplay.stop();trial.jump(scene)
        if(small)panelOpen=false
    }
    onOpened: {
        previewed=false;breakShown=0;endingShown=false;automaticRound=false
        if(competition) {
            ui.openJump3D(scene)
            const untouched=!complete && !roundPause && Number(ui.context.round || 1)===1 && Number(ui.context.athlete || 1)===1 && !(Number(ui.context.group || 1)>1)
            if(!(untouched && present("before")))beginRound()
        } else trial.showHill(scene)
        scene.forceActiveFocus()
    }
    onAboutToHide: if(competition){broadcast.close();scene.stopPresenting();if(role!==Jump3DView.Viewer)ui.setAutomaticPlayback(automaticBefore);ui.setJudgeSeat(-1);ui.setLiveConfigurationOpen(false);ui.closeJump3D()}
    // Neither settings nor a replay may be interrupted by an automatic jump.
    onBlockedChanged: ui.setLiveConfigurationOpen(blocked)
    onJumpingChanged: if(jumping){automaticRound=!!ui.context.automaticPlayback;starting=false;notices.clear();skipped=false}
    // After a jump that was watched to its end, its television replay follows by itself, if wished.
    property bool skipped: false
    Timer { id: autoReplay; interval: 900; onTriggered: if(popup.opened && scene.hasJump && popup.settled && !scene.playing)scene.replay() }
    Connections {
        target: scene
        function onCueReached(cue,replay) {if(cue===Jump3DView.Stopped && !replay && scene.autoReplay && !popup.skipped && !scene.celebrating)autoReplay.restart()}
    }
    onNextKeyChanged: if(atBeam)seatAgain.restart()
    onRoundPauseChanged: {standingsClosed=false;if(!roundPause && opened)Qt.callLater(popup.beginRound)}
    ListModel { id: notices }
    Connections {
        target: ui
        function onRaceNotice(title,text) {notices.append({title:title,text:text})}
        function onSimulatedIn3D() {popup.simulated()}
    }
    Timer { id: seatAgain; interval: 60; onTriggered: if(popup.atBeam)popup.showNext(true) }
    Timer { interval: 1500; running: popup.starting; onTriggered: popup.starting=false }
    // The result stays on the picture for a moment, longer when there is something to celebrate.
    Timer {
        readonly property bool automatic: !!ui.context.automaticPlayback
        interval: popup.opening ? (popup.previewed ? 300 : 3600) : (automatic ? Math.max(900,Number(ui.context.liveWaitSeconds || 5)*550) : 4500)+(notices.count>0 && !automatic ? 2000 : 0)+(scene.pairMeeting ? 2600 : 0) // a pair greets each other
        running: popup.opened && popup.canJump && !popup.starting && !scene.waiting && !scene.playing && scene.ready && !autoReplay.running
        onTriggered: popup.showNext(false)
    }
    // The last result is seen first, then the cards of the end; the break comes by itself only between automatic jumps.
    Timer {
        id: breakSoon
        interval: 3600+(notices.count>0 ? 1600 : 0)+(scene.pairMeeting ? 2600 : 0)
        running: popup.competition && popup.opened && popup.roundPause && !!ui.context.roundComplete && !popup.complete && popup.breakShown!==Number(ui.context.round || 1) && appearance.broadcastResults
            && popup.automaticRound && scene.called && scene.ready && popup.settled && !scene.playing && !autoReplay.running && !popup.panelOpen && !popup.presenting
        onTriggered: {popup.breakShown=Number(ui.context.round || 1);popup.present("between")}
    }
    Timer {
        interval: !scene.called ? 900 : 4200+(notices.count>0 ? 2000 : 0)
        running: popup.opened && popup.canShowEnding && !popup.endingShown
                 && !autoReplay.running && !popup.panelOpen && !popup.presenting
        onTriggered: popup.showEnding()
    }
    SequentialAnimation {
        id: curtain
        NumberAnimation { target: dark; property: "opacity"; to: 1; duration: Theme.motion*1.2; easing.type: Easing.InQuad }
        ScriptAction { script: popup.seat() }
        PauseAnimation { duration: 70 }
        NumberAnimation { target: dark; property: "opacity"; to: 0; duration: Theme.motion*2; easing.type: Easing.OutQuad }
    }
    Overlay.modal: Rectangle { color: "#a0000810" }
    background: Rectangle { color: "#070d16" }
    contentItem: FocusScope {
        id: stage
        clip: true
        Keys.onReleased: function(event) {if(!event.isAutoRepeat && fan.key(event,false))event.accepted=true;else if(scene.flying && !event.isAutoRepeat && scene.flyKey(event.key,false,event.modifiers & Qt.ShiftModifier))event.accepted=true}
        onActiveFocusChanged: if(!activeFocus)scene.fanRest() // a held key is not released into another window
        Keys.onPressed: function(event) {
            event.accepted=true
            scene.wake()
            const control=event.modifiers & Qt.ControlModifier,shift=event.modifiers & Qt.ShiftModifier
            const digit=event.key>=Qt.Key_1 && event.key<=Qt.Key_9 ? event.key-Qt.Key_1 : event.key===Qt.Key_0 ? 9 : -1
            // Shift with a digit gives the sign printed above it.
            const inrun=shift ? (digit>=0 ? digit : [Qt.Key_Exclam,Qt.Key_At,Qt.Key_NumberSign,Qt.Key_Dollar,Qt.Key_Percent,Qt.Key_AsciiCircum,Qt.Key_Ampersand,Qt.Key_Asterisk].indexOf(event.key)) : -1
            if(broadcast.key(event))return
            if(desk.key(event) || fan.key(event,true))return
            // The free camera takes its keys first, at any moment, also during the ceremony.
            if(scene.flying && !control && scene.flyKey(event.key,true,shift))return
            if(event.key===Qt.Key_Escape){if(popup.helpShown)popup.helpShown=false;else if(scene.flying)scene.flying=false;else popup.close()}
            else if(!control && event.key===Qt.Key_F && scene.usualCameras){if(!event.isAutoRepeat)scene.flying=!scene.flying}
            else if(!control && event.key===Qt.Key_M){if(!event.isAutoRepeat)scene.toggleSound()}
            else if(scene.celebrating && event.key!==Qt.Key_P && event.key!==Qt.Key_R && event.key!==Qt.Key_K)event.accepted=false // the ceremony has its own camera
            else if(!control && event.key===Qt.Key_BracketLeft)scene.camera=Jump3DView.Lillehammer
            else if(!control && event.key===Qt.Key_BracketRight)scene.camera=Jump3DView.FromTable
            else if(control && event.key===Qt.Key_S)scene.saveView()
            else if(control && digit>=0)scene.wholeCamera=digit===9 || scene.wholeCamera===digit+1 ? Jump3DView.WholeNone : digit+1 // the same keys again switch it off
            else if(control)event.accepted=false
            else if(inrun>=0 && inrun<popup.inrunOrder.length)scene.inrunCamera=popup.inrunOrder[inrun]
            else if(digit>=0 && !shift)scene.camera=digit
            else if(popup.competition && event.key===Qt.Key_K){if(!event.isAutoRepeat)popup.toggleStandings()}
            else if(popup.competition && event.key===Qt.Key_L){if(!event.isAutoRepeat)popup.toggleStartList()}
            else if(popup.competition && !control && event.key===Qt.Key_N && simulateButton.visible){if(!event.isAutoRepeat)simulateButton.show()}
            else if(popup.seasonAvailable && event.key===Qt.Key_V){if(!event.isAutoRepeat)popup.toggleSeason()}
            else if(!control && event.key===Qt.Key_G){if(!event.isAutoRepeat){scene.flightGraphics=!scene.flightGraphics;toast.show(scene.flightGraphics ? qsTr("Dane lotu: włączone") : qsTr("Dane lotu: wyłączone"))}}
            else if(event.key===Qt.Key_Space && scene.playing){if(!event.isAutoRepeat)scene.paused=!scene.paused}
            else if((event.key===Qt.Key_Space || event.key===Qt.Key_Return || event.key===Qt.Key_Enter) && popup.canJump){if(!event.isAutoRepeat){if(popup.atBeam)popup.nextJump();else popup.showNext(false)}}
            else if((event.key===Qt.Key_Space || event.key===Qt.Key_Return || event.key===Qt.Key_Enter) && popup.canShowEnding){if(!event.isAutoRepeat)popup.showEnding()}
            else if(event.key===Qt.Key_Plus || event.key===Qt.Key_Equal)scene.zoomBy(1)
            else if(event.key===Qt.Key_Minus)scene.zoomBy(-1)
            else if(event.key===Qt.Key_S)scene.mirrored=!scene.mirrored
            else if(event.key===Qt.Key_D)scene.resetView()
            else if((shift || scene.station || scene.freedom!==Jump3DView.Fixed) && [Qt.Key_Left,Qt.Key_Right,Qt.Key_Up,Qt.Key_Down].indexOf(event.key)>=0) {
                const across=event.key===Qt.Key_Right ? 1 : event.key===Qt.Key_Left ? -1 : 0,up=event.key===Qt.Key_Up ? 1 : event.key===Qt.Key_Down ? -1 : 0
                if(shift)scene.turnBy(across*5,up*4);else scene.moveBy(across*.05,up*.05)
            }
            else if(!(event.modifiers & Qt.AltModifier) && (scene.station || scene.freedom===Jump3DView.Turns) && (event.key===Qt.Key_PageUp || event.key===Qt.Key_PageDown))scene.moveBy(0,0,event.key===Qt.Key_PageUp ? -1 : 1)
            else if((event.key===Qt.Key_PageUp || event.key===Qt.Key_PageDown) && (startListBoard.visible || seasonBoard.visible || board.visible))(startListBoard.visible ? startListBoard : seasonBoard.visible ? seasonBoard : board).turn(event.key===Qt.Key_PageUp ? -1 : 1)
            else if(event.key===Qt.Key_H || event.key===Qt.Key_Question){if(!event.isAutoRepeat)popup.helpShown=!popup.helpShown}
            else if(event.key===Qt.Key_C){if(!event.isAutoRepeat)popup.savePicture()}
            else if((event.key===Qt.Key_Comma || event.key===Qt.Key_Period) && scene.paused)scene.stepBy(event.key===Qt.Key_Comma ? -1/30 : 1/30)
            else if((event.key===Qt.Key_P || event.key===Qt.Key_R) && scene.hasJump && popup.settled){if(!event.isAutoRepeat){autoReplay.stop();scene.replay()}}
            else event.accepted=false
        }
        Jump3DView {
            id: scene
            objectName: "jump3DScene"
            focus: true // not a button: every shortcut works on the picture
            anchors.fill: parent
            reducedMotion: Theme.motion===0
            outfit: popup.competition ? ({}) : trial.outfit
            Accessible.role: Accessible.Graphic
            Accessible.name: qsTr("Animacja skoku w 3D")
            opacity: ready ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.motion*3 } }
        }
        Rectangle { id: dark; anchors.fill: parent; color: "#060b12"; opacity: 0; visible: opacity>0 }
        Jump3DTrial { id: trial }
        // The wheel changes the distance of every camera, dragging with Ctrl and the right button its
        // direction. The free ones also turn without Ctrl and can be moved.
        MouseArea {
            id: lens
            objectName: "jump3DLens"
            anchors.fill: parent
            enabled: !scene.celebrating || scene.flying
            hoverEnabled: true
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            property point last
            property string mode: "" // "turn" or "move" while the mouse drags the camera
            readonly property bool turns: scene.station || scene.freedom!==Jump3DView.Fixed
            property bool used: false
            cursorShape: !popup.controlsShown ? Qt.BlankCursor : mode==="move" ? Qt.SizeAllCursor : mode==="turn" || mode==="fly" || mode==="look" ? Qt.ClosedHandCursor : scene.flying || fan.active ? Qt.OpenHandCursor : Qt.ArrowCursor
            // Free cameras: the right button changes the direction, Ctrl with the left one the position.
            onPressed: function(mouse) {
                last=Qt.point(mouse.x,mouse.y);scene.forceActiveFocus()
                const control=mouse.modifiers & Qt.ControlModifier
                mode=scene.flying ? "fly" : fan.active ? "look" : !scene.usualCameras && popup.role!==Jump3DView.Judge ? "" : mouse.button===Qt.RightButton ? "turn" : turns && control ? "move" : ""
            }
            onPositionChanged: function(mouse) {
                const x=mouse.x-last.x,y=mouse.y-last.y
                last=Qt.point(mouse.x,mouse.y)
                if(mode==="" || !pressed)return
                if(mode==="fly")scene.flyLook(x*.14,-y*.14) // the view turns the way the mouse goes, as in games
                else if(mode==="look")scene.fanLook(x*.14,-y*.14)
                else if(mode==="move")scene.moveBy(-x/Math.max(1,height),-y/Math.max(1,height))
                else scene.turnBy(-x*180/Math.max(1,width),y*110/Math.max(1,height))
                used=true
            }
            onReleased: mode=""
            onCanceled: mode=""
            onWheel: function(wheel) {
                const delta=wheel.angleDelta.y,steps=Math.max(-3,Math.min(3,delta!==0 ? delta/120 : wheel.pixelDelta.y/40))
                if(steps!==0 && (scene.station || scene.freedom===Jump3DView.Turns) && wheel.modifiers & Qt.ControlModifier)scene.moveBy(0,0,-steps)
                else if(steps!==0)scene.zoomBy(steps)
                wheel.accepted=true
            }
        }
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
            opacity: popup.presenting ? 0 : 1; visible: opacity>0; enabled: !popup.presenting
            Behavior on opacity { NumberAnimation { duration: Theme.motion*2 } }

            // What is on the screen.
            Item {
                id: titleBar
                opacity: cameras.opacity; visible: opacity>0
                width: Math.min(titleRow.implicitWidth+Theme.dp(24),parent.width-closeButton.width-settingsButton.width-Theme.dp(24)); height: closeButton.height
                Jump3DGlass { anchors.fill: parent }
                RowLayout {
                    id: titleRow
                    anchors.fill: parent; anchors.leftMargin: Theme.dp(12); anchors.rightMargin: Theme.dp(12); spacing: Theme.dp(10)
                    Label { text: popup.competition ? (ui.context.hillName || "")+(ui.context.hillSize ? " HS"+Math.round(ui.context.hillSize) : "") : trial.hills[trial.values.hill] || ""; color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight; elide: Text.ElideRight; Layout.fillWidth: true; Layout.minimumWidth: Math.min(implicitWidth,titleBar.parent.width*.4) } // the name of the hill is cut last
                    Rectangle {
                        visible: !popup.small && !popup.competition
                        implicitWidth: tag.implicitWidth+Theme.dp(12); implicitHeight: tag.implicitHeight+Theme.dp(4); radius: Theme.dp(3); color: "transparent"; border.width: 1; border.color: Theme.signal
                        Label { id: tag; anchors.centerIn: parent; text: qsTr("Eksperyment"); color: Theme.signal; font.pointSize: Theme.caption-1; font.weight: Font.DemiBold }
                    }
                    Label {
                        objectName: "jump3DProgress"
                        visible: popup.competition
                        text: popup.phaseName+(popup.complete ? " · "+qsTr("koniec") : popup.small ? "" : (ui.context.group ? " · "+qsTr("Grupa %1").arg(ui.context.group) : "")+" · "+qsTr("%1 z %2").arg(popup.athleteShown).arg(ui.context.athleteCount || 1))
                        color: Theme.headerMuted; font.pointSize: Theme.caption; font.weight: Font.Medium
                        elide: Text.ElideRight; Layout.minimumWidth: 0; Layout.preferredWidth: implicitWidth; Layout.fillWidth: true
                    }
                }
            }
            Jump3DButton { id: settingsButton; objectName: "jump3DSettings"; opacity: cameras.opacity; visible: !popup.panelOpen && opacity>0; anchors.right: closeButton.left; anchors.rightMargin: Theme.dp(8); text: qsTr("Ustawienia"); hint: popup.competition ? qsTr("Automatyczne skoki, pogoda, pora dnia i jakość obrazu") : qsTr("Jakość obrazu, pora dnia, wiatr i skok próbny"); background: GlassBack { control: settingsButton } onClicked: popup.panelOpen=true }
            Jump3DButton { id: closeButton; objectName: "jump3DClose"; opacity: cameras.opacity; visible: opacity>0; anchors.right: parent.right; text: qsTr("Zamknij"); hint: popup.jumping ? qsTr("Wróć do konkursu. Wynik skoku jest już zapisany.") : ""; background: GlassBack { control: closeButton } onClicked: popup.close() }

            // One camera for the inrun, one for the rest of the jump: below the title on narrow
            // screens, in the middle otherwise.
            Item {
                id: cameras
                objectName: "jump3DCameras"
                readonly property bool fits: parent.width-titleBar.width-closeButton.width-(popup.panelOpen ? 0 : settingsButton.width)-Theme.dp(40)>=width
                width: cameraRow.implicitWidth+Theme.dp(8); height: cameraRow.implicitHeight+Theme.dp(8)
                x: fits ? Math.max(titleBar.width+Theme.dp(12),Math.min((parent.width-width)/2,parent.width-closeButton.width-(popup.panelOpen ? 0 : settingsButton.width+Theme.dp(8))-width-Theme.dp(12))) : 0
                y: fits ? (closeButton.height-height)/2 : closeButton.height+Theme.dp(8)
                opacity: popup.controlsShown ? 1 : 0; visible: opacity>0 && !scene.celebrating
                Behavior on opacity { NumberAnimation { duration: Theme.motion*2 } }
                Jump3DGlass { anchors.fill: parent }
                Row {
                    id: cameraRow
                    anchors.centerIn: parent; spacing: Theme.dp(2)
                    // First who watches; a fan and a judge see with their own eyes and need no cameras.
                    Jump3DChooser {
                        objectName: "jump3DRole"; listName: "jump3DRoles"
                        visible: popup.competition
                        caption: qsTr("Oglądasz jako"); current: scene.role; onAir: scene.role!==Jump3DView.Viewer && !scene.replaying
                        hint: open ? "" : qsTr("Zwykły widz, kibic na trybunie albo sędzia. Konkurs trwa dalej.")
                        choices: [
                            {name:qsTr("Widz"),note:qsTr("Kamery telewizyjne, które wybierasz obok")},
                            {name:qsTr("Kibic"),note:qsTr("Stoisz wśród ludzi na trybunie: chodzisz, trąbisz, bębnisz i krzyczysz")},
                            {name:qsTr("Sędzia"),note:(ui.context.judge || {}).marked===false ? qsTr("W tym konkursie nie ma not za styl, więc tylko patrzysz z wieży") : qsTr("Siedzisz w wieży i po każdym skoku dajesz notę za styl. Wynik na nią czeka.")}]
                        onChosen: function(index){popup.setRole(index);scene.forceActiveFocus()}
                    }
                    Jump3DChooser {
                        objectName: "jump3DStand"; listName: "jump3DStands"
                        visible: popup.role===Jump3DView.Fan && !scene.replaying && fan.stands.length>1
                        caption: qsTr("Trybuna"); current: scene.fanPlace; onAir: true
                        hint: open ? "" : qsTr("Miejsce, z którego oglądasz. Klawisz T przenosi na następną trybunę.")
                        choices: fan.stands
                        onChosen: function(index){scene.fanGo(index);scene.forceActiveFocus()}
                    }
                    Jump3DChooser {
                        objectName: "jump3DJudgeCamera"; listName: "jump3DJudgeCameras"
                        visible: popup.role===Jump3DView.Judge && !scene.replaying
                        caption: qsTr("Kamera"); current: scene.judgeCamera; onAir: !scene.usualCameras
                        hint: open ? "" : qsTr("Skąd oglądasz skoki. Notę dajesz zawsze jako ten sam sędzia.")
                        choices: [
                            {name:qsTr("Twoje okno"),note:qsTr("Wychylasz się z okna swojej budki")},
                            {name:qsTr("W głębi budki"),note:qsTr("Ze środka twojej budki: widać ramę okna i dach")},
                            {name:qsTr("Budka najbliżej progu"),note:qsTr("Najwyższa budka wieży: lepiej widać wybicie")},
                            {name:qsTr("Budka najniżej"),note:qsTr("Najniższa budka wieży: lepiej widać lądowanie")},
                            {name:qsTr("Kamery telewizyjne"),note:qsTr("Te same kamery, które ma zwykły widz. Wybierasz je obok.")}]
                        onChosen: function(index){scene.judgeCamera=index;scene.forceActiveFocus()}
                    }
                    Jump3DButton {
                        objectName: "jump3DRoleAutomatic"
                        visible: popup.competition && !scene.replaying
                        enabled: !popup.complete && !popup.roundPause
                        readonly property bool viewer: popup.role===Jump3DView.Viewer
                        plain: true; toggled: viewer ? !!ui.context.automaticPlayback : scene.roleAutomatic
                        implicitHeight: inrunChooser.implicitHeight; font.pointSize: Theme.caption; font.weight: Font.DemiBold
                        text: toggled ? qsTr("Auto · %1 s").arg(ui.context.liveWaitSeconds || 5) : qsTr("Auto-skoki")
                        hint: qsTr("Następny zawodnik siada na belce i po tylu sekundach skacze sam. Czas zmienisz w Ustawieniach.")
                        Accessible.role: Accessible.CheckBox; Accessible.checked: toggled
                        onClicked: {
                            const active = !toggled
                            if (!viewer) scene.roleAutomatic = active
                            ui.setAutomaticPlayback(active)
                            scene.forceActiveFocus()
                        }
                    }
                    // During a replay its way of showing is chosen here; the cameras matter only for the ordinary one.
                    Jump3DChooser {
                        id: replayChooser
                        objectName: "jump3DReplayChooser"; listName: "jump3DReplayStyles"
                        visible: scene.replaying
                        caption: qsTr("Powtórka"); current: scene.replayStyle; onAir: true
                        hint: open ? "" : qsTr("Sposób pokazania powtórki. Po zmianie powtórka zaczyna się od nowa.")
                        choices: [
                            {name:qsTr("Klasyczna telewizyjna"),note:qsTr("Odbicie z belki, rozbieg, wybicie z boku w zwolnionym tempie, lot i lądowanie")},
                            {name:qsTr("Zbliżenia w zwolnionym tempie"),note:qsTr("Twarz na belce, bardzo wolne wybicie i lądowanie z bliska")},
                            {name:qsTr("Długi obiektyw z wieży"),note:qsTr("Jedno ujęcie z daleka od wybicia do zatrzymania")},
                            {name:qsTr("Zwykłe kamery"),note:qsTr("Kamery wybrane obok, w normalnym tempie")}]
                        onChosen: function(index){scene.replayStyle=index;scene.replay();scene.forceActiveFocus()}
                    }
                    Jump3DChooser {
                        id: inrunChooser
                        objectName: "jump3DInrunCamera"; listName: "jump3DInrunCameras"
                        visible: !scene.replaying ? scene.usualCameras : scene.replayStyle===3
                        caption: qsTr("Na rozbiegu"); current: popup.inrunOrder.indexOf(scene.inrunCamera); onAir: scene.inrunOnAir
                        opacity: popup.wholeOnAir ? .5 : 1
                        hint: open ? "" : popup.wholeOnAir ? qsTr("Teraz pokazuje kamera całego skoku") : qsTr("Kamera od belki do wyjścia z progu (Shift i cyfra)")
                        choices: [
                            {name:qsTr("Rozbieg 1"),note:qsTr("Spod belki, od połowy tuż przy progu"),key:"Shift 1"},
                            {name:qsTr("Rozbieg 2"),note:qsTr("Zza progu: z daleka, coraz bliżej"),key:"Shift 2"},
                            {name:qsTr("Rozbieg 3"),note:qsTr("Jedzie obok skoczka"),key:"Shift 3"},
                            {name:qsTr("Wolna (zmienia pozycję)"),note:qsTr("Jedzie ze skoczkiem. Obracasz ją i przesuwasz myszą."),key:"Shift 4"},
                            {name:qsTr("Wolna (zmienia kąt)"),note:qsTr("Stoi w wybranym miejscu i obraca się za skoczkiem. Miejsce ustawiasz myszą."),key:"Shift 5"},
                            {name:qsTr("Wolna (pół na pół)"),note:qsTr("Trochę jedzie za skoczkiem, trochę się obraca. Ustawiasz ją myszą."),key:"Shift 6"},
                            {name:qsTr("Bez zmian"),note:qsTr("Kamera lotu także na rozbiegu"),key:"Shift 7"}]
                        onChosen: function(index){scene.inrunCamera=popup.inrunOrder[index];scene.forceActiveFocus()}
                    }
                    Jump3DChooser {
                        id: flightChooser
                        objectName: "jump3DFlightCamera"; listName: "jump3DFlightCameras"
                        visible: !scene.replaying ? scene.usualCameras : scene.replayStyle===3
                        caption: qsTr("W locie"); current: scene.camera; onAir: !scene.inrunOnAir && !popup.wholeOnAir
                        opacity: popup.wholeOnAir ? .5 : 1
                        hint: open ? "" : popup.wholeOnAir ? qsTr("Teraz pokazuje kamera całego skoku") : qsTr("Kamera lotu, lądowania i wybiegu (cyfry 1–9 i 0)")
                        choices: [
                            {name:qsTr("TV 1"),note:qsTr("Z okolic wieży sędziowskiej"),key:"1"},
                            {name:qsTr("TV 2"),note:qsTr("Z boku zeskoku, obraca się za skoczkiem"),key:"2"},
                            {name:qsTr("TV 3"),note:qsTr("Od strony wybiegu, przodem do skoczka"),key:"3"},
                            {name:qsTr("Lina"),note:qsTr("Płynny przejazd wzdłuż zeskoku"),key:"4"},
                            {name:qsTr("Za skoczkiem"),note:qsTr("Leci tuż za plecami"),key:"5"},
                            {name:qsTr("Oczami skoczka"),note:qsTr("To, co widzi skoczek"),key:"6"},
                            {name:qsTr("Wolna (zmienia pozycję)"),note:qsTr("Leci ze skoczkiem. Obracasz ją i przesuwasz myszą."),key:"7"},
                            {name:qsTr("Wolna (zmienia kąt)"),note:qsTr("Stoi w wybranym miejscu i obraca się za skoczkiem. Miejsce ustawiasz myszą."),key:"8"},
                            {name:qsTr("Wolna (pół na pół)"),note:qsTr("Trochę leci za skoczkiem, trochę się obraca. Ustawiasz ją myszą."),key:"9"},
                            {name:qsTr("Dron"),note:qsTr("Trzy ujęcia zza pleców z różnych odległości"),key:"0"},
                            {name:qsTr("Lillehammer"),note:qsTr("Jedno ujęcie z wieży. Kamera śledzi lot i poszerza kadr przed lądowaniem."),key:"["},
                            {name:qsTr("Znad progu"),note:qsTr("Widać tor lotu i linie odległości"),key:"]"}]
                        onChosen: function(index){scene.camera=index;scene.forceActiveFocus()}
                    }
                    // Over both others: one place from the beam to the stop.
                    Jump3DChooser {
                        id: wholeChooser
                        objectName: "jump3DWholeCamera"; listName: "jump3DWholeCameras"
                        visible: !scene.replaying ? scene.usualCameras : scene.replayStyle===3
                        caption: qsTr("Cały skok"); current: scene.wholeCamera; onAir: popup.wholeOnAir
                        hint: open ? "" : qsTr("Jedna kamera od belki do zatrzymania. Zastępuje dwie pozostałe, dopóki jej nie wyłączysz (Ctrl i cyfra, Ctrl 0 wyłącza).")
                        choices: [
                            {name:qsTr("Wyłączona"),note:qsTr("Rozbieg i lot pokazują kamery wybrane obok"),key:"Ctrl 0"},
                            {name:qsTr("Skocznia z dołu"),note:qsTr("Cała skocznia z wybiegu, po lądowaniu patrzy za skoczkiem"),key:"Ctrl 1"},
                            {name:qsTr("Oczami sędziego"),note:qsTr("Z okna środkowej budki na wieży sędziowskiej"),key:"Ctrl 2"},
                            {name:qsTr("Trybuna z lewej"),note:qsTr("Wśród kibiców po lewej stronie wybiegu. Tłum słychać z bliska."),key:"Ctrl 3"},
                            {name:qsTr("Trybuna na końcu"),note:qsTr("Wśród kibiców za końcem wybiegu, na wprost skoczni. Tłum słychać z bliska."),key:"Ctrl 4"},
                            {name:qsTr("Trybuna z prawej"),note:qsTr("Wśród kibiców po prawej stronie wybiegu. Tłum słychać z bliska."),key:"Ctrl 5"},
                            {name:qsTr("Oczami trenera"),note:qsTr("Z podestu trenerów obok progu"),key:"Ctrl 6"},
                            {name:qsTr("Kamera na linie"),note:qsTr("Jedzie nad zeskokiem przed skoczkiem"),key:"Ctrl 7"},
                            {name:qsTr("Na narcie"),note:qsTr("Na czubku narty, patrzy na skoczka"),key:"Ctrl 8"},
                            {name:qsTr("Przed twarzą"),note:qsTr("Na wysięgniku przed kaskiem: twarz i tułów z bliska"),key:"Ctrl 9"},
                            {name:qsTr("Następny skoczek"),note:qsTr("Z boku toru, kilka metrów nad belką")},
                            {name:qsTr("W śniegu"),note:qsTr("Zakopana obok punktu K, tuż nad śniegiem")}]
                        onChosen: function(index){scene.wholeCamera=index;scene.forceActiveFocus()}
                    }
                    Jump3DButton {
                        objectName: "jump3DFly"
                        visible: scene.usualCameras
                        plain: true; toggled: scene.flying
                        implicitHeight: inrunChooser.implicitHeight
                        font.pointSize: Theme.caption; font.weight: Font.DemiBold
                        text: qsTr("Wolna kamera")
                        hint: qsTr("Kamera całkiem wolna, w każdej chwili: W, S, A, D lub strzałki lecą tam, gdzie patrzysz, Q i E w dół i w górę, mysz z wciśniętym przyciskiem rozgląda się, Shift przyspiesza (klawisz F)")
                        onClicked: {scene.flying=!scene.flying;scene.forceActiveFocus()}
                    }
                }
            }
            // Buttons of the free camera, held like the keys: for a touchpad or a screen.
            Item {
                id: flyPad
                objectName: "jump3DFlyPad"
                opacity: scene.flying && popup.controlsShown ? 1 : 0; visible: opacity>0
                Behavior on opacity { NumberAnimation { duration: Theme.motion*2 } }
                anchors { left: parent.left; verticalCenter: parent.verticalCenter }
                width: padColumn.implicitWidth+Theme.dp(20); height: padColumn.implicitHeight+Theme.dp(20)
                Jump3DGlass { anchors.fill: parent }
                component PadKey: Jump3DButton {
                    property int key
                    implicitWidth: Theme.dp(40); implicitHeight: Theme.dp(36)
                    font.family: Theme.mono; font.pointSize: Theme.caption
                    onPressedChanged: scene.flyKey(key,pressed,false)
                }
                Column {
                    id: padColumn
                    anchors.centerIn: parent; spacing: Theme.dp(6)
                    Label { text: qsTr("Wolna kamera"); color: Theme.snow; font.pointSize: Theme.caption; font.weight: Font.DemiBold }
                    Grid {
                        columns: 3; spacing: Theme.dp(4)
                        PadKey { text: "Q ↓"; key: Qt.Key_Q; Accessible.name: qsTr("W dół") }
                        PadKey { text: "W"; key: Qt.Key_W; Accessible.name: qsTr("Naprzód") }
                        PadKey { text: "E ↑"; key: Qt.Key_E; Accessible.name: qsTr("W górę") }
                        PadKey { text: "A"; key: Qt.Key_A; Accessible.name: qsTr("W lewo") }
                        PadKey { text: "S"; key: Qt.Key_S; Accessible.name: qsTr("Do tyłu") }
                        PadKey { text: "D"; key: Qt.Key_D; Accessible.name: qsTr("W prawo") }
                    }
                    Label { width: Theme.dp(132); wrapMode: Text.WordWrap; text: qsTr("Przeciągnij myszą, żeby się rozejrzeć. F albo Esc kończy."); color: Theme.headerMuted; font.pointSize: Theme.caption-1 }
                }
            }

            Jump3DFan {
                id: fan
                scene: scene
                anchors { left: parent.left; verticalCenter: parent.verticalCenter }
                width: implicitWidth; height: implicitHeight
                opacity: active && !scene.replaying && popup.controlsShown && popup.role===Jump3DView.Fan ? 1 : 0; visible: opacity>0
                Behavior on opacity { NumberAnimation { duration: Theme.motion*2 } }
            }
            Jump3DJudge {
                id: desk
                z: 4
                readonly property var state_: ui.context.judge || ({})
                waiting: popup.role===Jump3DView.Judge && !!state_.waiting
                seat: scene.booth
                summary: ui.jumpSummary; fallen: ui.jumpSummary.landingType===3
                anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: Theme.dp(popup.small ? 60 : 110) }
                width: implicitWidth; height: implicitHeight
                scale: Math.min(1,(parent.width-Theme.dp(12))/implicitWidth)
            }

            // How the chosen camera looks: distance, side of the hill and a way back.
            Item {
                id: viewBar
                objectName: "jump3DViewBar"
                width: viewRow.implicitWidth+Theme.dp(8); height: viewRow.implicitHeight+Theme.dp(8)
                x: cameras.fits ? Math.max(0,Math.min(parent.width-width,cameras.x+(cameras.width-width)/2)) : 0
                y: cameras.y+cameras.height+Theme.dp(6)
                opacity: cameras.opacity; visible: opacity>0 && !scene.celebrating && popup.role!==Jump3DView.Fan
                Jump3DGlass { anchors.fill: parent }
                Row {
                    id: viewRow
                    anchors.centerIn: parent; spacing: Theme.dp(2)
                    ViewButton { objectName: "jump3DCloser"; text: "+"; label: qsTr("Przybliż"); hint: qsTr("Przybliż (kółko myszy)"); onClicked: scene.zoomBy(1) }
                    ViewButton { objectName: "jump3DFurther"; text: "−"; label: qsTr("Oddal"); hint: qsTr("Oddal (kółko myszy)"); onClicked: scene.zoomBy(-1) }
                    Jump3DChooser {
                        id: zoomChooser
                        objectName: "jump3DFlightZoom"; listName: "jump3DFlightZooms"
                        visible: flightChooser.visible && !popup.wholeOnAir && scene.camera!==Jump3DView.FirstPerson
                        caption: qsTr("Zoom lotu"); current: scene.flightZoom
                        onAir: !scene.inrunOnAir && current!==0
                        hint: open ? "" : qsTr("Automatyczne kadrowanie podczas lotu")
                        choices: [
                            {name:qsTr("Domyślny"),note:qsTr("Każda kamera korzysta z własnego kadrowania.")},
                            {name:qsTr("Równy"),note:qsTr("Skoczek zachowuje stałą skalę w kadrze.")},
                            {name:qsTr("Transmisja"),note:qsTr("Zbliżenie w locie i szerszy kadr przed lądowaniem.")},
                            {name:qsTr("Z bliska"),note:qsTr("Ciasny kadr aż do lądowania.")},
                            {name:qsTr("Panorama"),note:qsTr("Więcej zeskoku i trybun przez cały lot.")},
                            {name:qsTr("Późny odjazd"),note:qsTr("Szybkie oddalenie tuż przed kontaktem ze śniegiem.")},
                            {name:qsTr("Stopniowy odjazd"),note:qsTr("Kadr rozszerza się już od pierwszej części lotu.")}]
                        onChosen: function(index){scene.flightZoom=index;scene.forceActiveFocus()}
                    }
                    ViewButton { objectName: "jump3DSide"; visible: scene.mirrorable; text: qsTr("Z drugiej strony"); checked: scene.mirrored; hint: qsTr("Pokaż skok z przeciwnej strony skoczni (klawisz S)"); Accessible.role: Accessible.CheckBox; onClicked: scene.mirrored=!scene.mirrored }
                    ViewButton { objectName: "jump3DResetView"; visible: scene.viewChanged; text: qsTr("Domyślny widok"); hint: qsTr("Przywróć odległość i kierunek tej kamery (klawisz D)"); onClicked: scene.resetView() }
                    ViewButton { objectName: "jump3DSaveView"; visible: scene.viewUnsaved; primary: true; text: qsTr("Zapisz widok"); hint: qsTr("Bez zapisania następny skok wróci do poprzedniego widoku (Ctrl+S)."); onClicked: {scene.saveView();scene.forceActiveFocus()} }
                    ViewButton { text: popup.small ? qsTr("Sterowanie") : qsTr("Sterowanie kamerą"); hint: qsTr("Klawisze i mysz (H)"); onClicked: {popup.helpShown=!popup.helpShown;scene.forceActiveFocus()} }
                }
            }

            // Wind on the hill and the distance needed for the lead: of the jump on the screen,
            // or of the next one while its athlete waits for the decision.
            Jump3DConditions {
                id: conditions
                objectName: "jump3DConditions"
                readonly property bool ahead: popup.atBeam
                readonly property var known: scene.conditions
                function metres(value) {return value>0 ? Number(value).toLocaleString(Qt.locale(Theme.localeName),'f',1)+" m" : ""}
                title: ahead ? qsTr("Wiatr na skoczni") : qsTr("Wiatr przed skokiem")
                sections: ahead ? ui.context.windPreview || [] : known.sections || []
                forecast: Number((ahead ? ui.context.windValue : known.forecast) || 0)
                toBeat: ahead ? (popup.beatNode ? popup.beatNode.values.text || "" : "") : metres(known.toBeat)
                toAdvance: ahead ? (popup.advanceNode ? popup.advanceNode.values.text || "" : "") : metres(known.toAdvance)
                plastic: !!scene.environment.plastic
                travelled: !ahead && scene.playing && scene.phase===2 ? scene.distance : -1
                width: Math.min(Theme.dp(popup.small ? 230 : 290),parent.width)
                y: (cameras.fits ? titleBar.height : viewBar.y+viewBar.height)+Theme.dp(8)
                readonly property real floor: nextCard.shown ? nextCard.y : card.shown ? plates.y : actions.y
                visible: !(popup.tableTime && popup.settled && !scene.playing) && scene.conditionsShown && scene.ready && scene.called && y+height+Theme.dp(8)<=floor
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
                    Jump3DReading { visible: scene.phase===2 && !popup.competition; caption: qsTr("Nad śniegiem"); widest: "88,8"; unit: "m"; value: scene.flightHeight; decimals: 1 }
                    Row {
                        spacing: Theme.dp(8)
                        Jump3DReading { caption: scene.headWind>=0 ? qsTr("Wiatr pod narty") : qsTr("Wiatr w plecy"); widest: "8,8"; captionWidest: qsTr("Wiatr pod narty"); unit: "m/s"; value: Math.abs(scene.headWind); decimals: 1; valueColor: scene.headWind>=0 ? "#d3f07e" : "#ff9a88" }
                    }
                }
            }

            Jump3DFlightData {
                id: flightData
                scene: scene
                anchors { right: parent.right; bottom: telemetry.visible ? telemetry.top : actions.top; bottomMargin: Theme.dp(10) }
            }

            // Every key of the picture in one place.
            Item {
                id: help
                objectName: "jump3DHelp"
                z: 5
                property real progress: popup.helpShown ? 1 : 0
                Behavior on progress { NumberAnimation { duration: Theme.motion*2; easing.type: Easing.OutCubic } }
                opacity: progress; visible: progress>0
                anchors.centerIn: parent
                width: Math.min(parent.width-Theme.dp(24),Theme.dp(620))
                height: Math.min(parent.height-Theme.dp(24),helpColumn.implicitHeight+Theme.dp(36))
                Jump3DGlass { anchors.fill: parent }
                MouseArea { anchors.fill: parent; onClicked: popup.helpShown=false }
                Flickable {
                    id: helpScroll
                    anchors.fill: parent; anchors.margins: Theme.dp(16)
                    clip: true; contentWidth: width; contentHeight: helpColumn.implicitHeight
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: ScrollBar {}
                    onVisibleChanged: if(visible)contentY=0
                    Column {
                        id: helpColumn
                        width: helpScroll.width-Theme.dp(12)
                        spacing: Theme.dp(6)
                        Repeater {
                            model: [
                                ["",qsTr("Sterowanie kamerą")],
                                [qsTr("↑ ↓"),qsTr("Wysokość stanowiska • Ctrl + przeciągnij lewym w pionie")],
                                [qsTr("← →"),qsTr("Przesuń wzdłuż skoczni • Ctrl + przeciągnij lewym w poziomie")],
                                ["PgUp / PgDn",qsTr("Bliżej osi skoczni / dalej • Ctrl + kółko")],
                                [qsTr("Shift + strzałki"),qsTr("Obróć kamerę • przeciągnij prawym przyciskiem")],
                                ["+ / −",qsTr("Przybliż / oddal • kółko myszy")],
                                ["S / D",qsTr("Zmień stronę / przywróć domyślny widok")],
                                ["Ctrl + S",qsTr("Zapisz pozycję, kąt i stronę na tej skoczni")],
                                ["",qsTr("Wybór kamery")],
                                ["1–9 / 0",qsTr("Lot • 4 – lina, 0 – dron")],
                                ["[ / ]",qsTr("Lillehammer / znad progu")],
                                ["Shift + 1–7",qsTr("Rozbieg")],
                                ["Ctrl + 1–9 / 0",qsTr("Cały skok / powrót do dwóch kamer")],
                                ["F",qsTr("Swobodny lot • WASD, Q/E – wysokość, Shift – szybciej")],
                                ["",qsTr("Konkurs")],
                                [qsTr("Spacja"),qsTr("Skok, pauza lub wznowienie")],
                                [", / .",qsTr("Klatka wstecz / naprzód podczas pauzy")],
                                ["R / P",qsTr("Powtórka")],
                                ["K / L / V",qsTr("Wyniki / lista startowa / klasyfikacja sezonu")],
                                ["Alt + PgUp / PgDn",qsTr("Przewijaj listę • kółko nad listą")],
                                ["N / G",qsTr("Symulacja / dane lotu")],
                                ["1–4 / T",qsTr("Kibicowanie / zmiana trybuny")],
                                ["C / M",qsTr("Zapisz obraz / wycisz dźwięk")],
                                ["H / Esc",qsTr("Pomoc / zamknij")]
                            ]
                            delegate: RowLayout {
                                width: helpColumn.width
                                spacing: Theme.dp(12)
                                Label { visible: !!modelData[0]; text: modelData[0]; color: Theme.signal; font.family: Theme.mono; font.pointSize: Theme.caption; Layout.preferredWidth: Theme.dp(160) }
                                Label { text: modelData[1]; color: Theme.snow; font.pointSize: modelData[0] ? Theme.caption : Theme.section; font.bold: !modelData[0]; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                            }
                        }
                        Label { width: parent.width; wrapMode: Text.WordWrap; color: Theme.headerMuted; font.pointSize: Theme.caption; text: qsTr("Wybór kamery i zoom zapisują się automatycznie dla każdej skoczni. Położenie stanowiska zmienisz w kamerach TV, na linie, znad progu i w kamerach rozbiegu. W kamerach wolnych zakres zależy od trybu.") }
                    }
                }
                ViewButton { anchors.right: parent.right; anchors.top: parent.top; anchors.margins: Theme.dp(6); text: "×"; hint: qsTr("Zamknij"); onClicked: popup.helpShown=false }
            }

            // A short message at the bottom of the picture, for example where a picture was saved.
            Item {
                id: toast
                objectName: "jump3DToast"
                z: 5
                function show(text){toastText.text=text;toastTime.restart()}
                opacity: toastTime.running ? 1 : 0; visible: opacity>0
                Behavior on opacity { NumberAnimation { duration: Theme.motion*2 } }
                anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: actions.height+Theme.dp(24) }
                width: Math.min(parent.width-Theme.dp(32),toastText.implicitWidth+Theme.dp(32)); height: toastText.implicitHeight+Theme.dp(16)
                Accessible.role: Accessible.AlertMessage; Accessible.name: toastText.text
                Jump3DGlass { anchors.fill: parent }
                Label { id: toastText; anchors.centerIn: parent; width: parent.width-Theme.dp(32); horizontalAlignment: Text.AlignHCenter; elide: Text.ElideMiddle; color: Theme.snow; font.pointSize: Theme.caption }
                Timer { id: toastTime; interval: 3200 }
            }

            // A replay as on television: a band sweeps over the cut into it, a mark stays in the corner.
            Item {
                id: replayMark
                objectName: "jump3DReplayMark"
                readonly property bool shown: scene.replaying
                opacity: shown ? 1 : 0; visible: opacity>0
                Behavior on opacity { NumberAnimation { duration: Theme.motion*2 } }
                // Beside the table on the right, never over it.
                anchors { right: parent.right; rightMargin: seasonBoard.visible ? seasonBoard.width+Theme.dp(10) : board.visible || startListBoard.visible ? board.width+Theme.dp(10) : Theme.dp(popup.small ? 4 : 18) }
                y: closeButton.height+Theme.dp(12)
                width: replayColumn.implicitWidth+Theme.dp(30); height: replayColumn.implicitHeight+Theme.dp(14)
                Accessible.role: Accessible.StaticText; Accessible.name: replayTitle.text+(scene.slowMotion ? ". "+replaySlow.text : "")
                Jump3DGlass { anchors.fill: parent }
                Rectangle { width: Theme.dp(4); height: parent.height-Theme.dp(14); x: Theme.dp(10); anchors.verticalCenter: parent.verticalCenter; color: Theme.signal }
                Column {
                    id: replayColumn
                    x: Theme.dp(20); anchors.verticalCenter: parent.verticalCenter
                    Label { id: replayTitle; text: qsTr("Powtórka"); color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight; font.capitalization: Font.AllUppercase }
                    Label {
                        id: replaySlow
                        text: qsTr("Zwolnione tempo"); color: Theme.signal; font.pointSize: Theme.caption; font.weight: Font.DemiBold
                        opacity: scene.slowMotion ? 1 : 0
                        Behavior on opacity { NumberAnimation { duration: Theme.motion } }
                    }
                }
            }
            Item {
                id: sweep
                anchors.fill: parent
                visible: band.x<width && band.x+band.width>0 && sweeping.running
                Accessible.ignored: true
                property bool replaying: scene.replaying
                onReplayingChanged: if(Theme.motion>0 && popup.opened)sweeping.restart()
                Rectangle {
                    id: band
                    width: parent.width*.42; height: parent.height*1.6; y: -parent.height*.3
                    rotation: 14; x: -width*1.6
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0; color: Qt.rgba(Theme.signal.r,Theme.signal.g,Theme.signal.b,0) }
                        GradientStop { position: .18; color: Theme.signal }
                        GradientStop { position: .62; color: Qt.darker(Theme.stadium,1.4) }
                        GradientStop { position: 1; color: Qt.rgba(Theme.stadium.r,Theme.stadium.g,Theme.stadium.b,0) }
                    }
                    Label {
                        anchors.centerIn: parent; rotation: -14
                        text: "Sj.Sim"; color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.heading*1.6; font.weight: Theme.displayWeight
                    }
                }
                NumberAnimation { id: sweeping; target: band; property: "x"; from: -band.width*1.6; to: sweep.width+band.width*.6; duration: Theme.motion*4; easing.type: Easing.InOutQuad }
            }

            Jump3DCard {
                id: card
                anchors { left: parent.left; bottom: parent.bottom; bottomMargin: popup.small ? actions.height+Theme.dp(8) : 0 }
                width: Math.min(Theme.dp(400),parent.width)
                trial: popup.trialShown
                summary: popup.trialShown ? trial.summary : ui.jumpSummary
                mark: popup.trialShown ? ({}) : ui.context.jumpMark || ({})
                readonly property bool shown: scene.called && !scene.waiting && !scene.celebrating && !!summary.name
                opacity: shown ? 1 : 0
                visible: opacity>0
                Behavior on opacity { NumberAnimation { duration: Theme.motion*2 } }
            }

            // A knockout pair that waited for each other: their duel once the second athlete stopped.
            Jump3DPair {
                id: duel
                pair: ui.context.koPair || []
                anchors { left: parent.left; leftMargin: Theme.dp(popup.small ? 4 : 18); bottom: card.shown ? plates.top : parent.bottom; bottomMargin: Theme.dp(card.shown ? 4 : 12)+(card.shown ? 0 : popup.small ? actions.height : 0) } // above the news of the result
                width: Math.min(implicitWidth,parent.width-Theme.dp(popup.small ? 8 : 36))
                shown: pairReveal.passed && scene.pairMeeting && !scene.playing && !scene.waiting && popup.competition
                Timer { id: pairReveal; property bool passed: false; interval: 900; running: scene.pairMeeting && !scene.playing && !scene.waiting; onTriggered: passed=true; onRunningChanged: if(running)passed=false }
            }

            Item {
                id: titleCard
                objectName: "jump3DOpening"
                readonly property bool shown: popup.opening && scene.ready && !popup.presenting && !popup.previewed
                property real progress: shown ? 1 : 0
                Behavior on progress { NumberAnimation { duration: Theme.motion*3; easing.type: Easing.OutCubic } }
                anchors { left: parent.left; bottom: parent.bottom; leftMargin: Theme.dp(popup.small ? 4 : 18)-Theme.dp(24)*(1-progress); bottomMargin: popup.small ? actions.height+Theme.dp(16) : Theme.dp(18) }
                width: Math.min(openingText.implicitWidth+Theme.dp(56),parent.width-(popup.small ? 0 : actions.width+Theme.dp(40))); height: openingText.implicitHeight+Theme.dp(32)
                opacity: progress; visible: progress>0
                Accessible.role: Accessible.StaticText; Accessible.name: openingName.text+". "+openingRound.text
                Jump3DGlass { anchors.fill: parent }
                Rectangle { width: Theme.dp(5); height: parent.height-Theme.dp(32); x: Theme.dp(16); anchors.verticalCenter: parent.verticalCenter; color: Theme.signal }
                Column {
                    id: openingText
                    anchors { left: parent.left; right: parent.right; leftMargin: Theme.dp(34); rightMargin: Theme.dp(16); verticalCenter: parent.verticalCenter }
                    Label { id: openingName; width: Math.min(implicitWidth,titleCard.parent.width-Theme.dp(60)); elide: Text.ElideRight; text: (ui.context.hillName || "")+(ui.context.hillSize ? " HS"+Math.round(ui.context.hillSize) : ""); color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.title*1.5; font.weight: Theme.displayWeight; Accessible.ignored: true }
                    Label { id: openingRound; text: popup.phaseName+" · "+qsTr("Lista startowa: %1").arg(ui.context.athleteCount || 0); color: Theme.headerMuted; font.pointSize: Theme.section; Accessible.ignored: true }
                }
            }
            // The name of the winner under the podium.
            Item {
                id: winnerCard
                objectName: "jump3DWinner"
                readonly property var best: ((ui.context.standings || {}).rows || [])[0] || ({})
                readonly property bool shown: scene.celebrating && !!best.name
                property real progress: shown ? 1 : 0
                Behavior on progress { NumberAnimation { duration: Theme.motion*4; easing.type: Easing.OutCubic } }
                anchors { left: parent.left; bottom: parent.bottom; leftMargin: -Theme.dp(24)*(1-progress); bottomMargin: popup.small ? actions.height+Theme.dp(8) : 0 }
                width: Math.min(Math.max(nameSize.natural+winnerFlag.width+Theme.dp(14),winnerTitle.implicitWidth,winnerPoints.implicitWidth)+Theme.dp(56),parent.width-(popup.small ? 0 : actions.width+Theme.dp(20))); height: winnerText.implicitHeight+Theme.dp(26)
                opacity: progress; visible: progress>0
                Accessible.role: Accessible.StaticText; Accessible.name: winnerTitle.text+": "+winnerName.text+", "+winnerPoints.text
                Label { id: nameSize; readonly property real natural: Math.ceil(implicitWidth)+Theme.dp(2); visible: false; font: winnerName.font; text: winnerName.text; Accessible.ignored: true }
                Jump3DGlass { anchors.fill: parent }
                Rectangle { width: Theme.dp(5); height: (parent.height-Theme.dp(26))*winnerCard.progress; x: Theme.dp(14); anchors.verticalCenter: parent.verticalCenter; color: Theme.signal }
                Column {
                    id: winnerText
                    anchors { left: parent.left; right: parent.right; leftMargin: Theme.dp(32); rightMargin: Theme.dp(16); verticalCenter: parent.verticalCenter }
                    Label { id: winnerTitle; text: qsTr("Wygrywa konkurs"); color: Theme.signal; font.pointSize: Theme.body; font.weight: Font.DemiBold; Accessible.ignored: true }
                    Row {
                        spacing: Theme.dp(14)
                        Image { id: winnerFlag; anchors.verticalCenter: parent.verticalCenter; width: Theme.dp(popup.small ? 30 : 42); height: width*.7; source: winnerCard.best.flag || ""; sourceSize.width: 84; sourceSize.height: 60; fillMode: Image.PreserveAspectFit }
                        Label { id: winnerName; width: Math.min(nameSize.natural,hud.width-Theme.dp(110)); elide: Text.ElideRight; text: winnerCard.best.name || ""; color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: popup.small ? Theme.heading : Theme.title*1.25; font.weight: Theme.displayWeight; Accessible.ignored: true }
                    }
                    Label { id: winnerPoints; text: Number(winnerCard.best.points || 0).toLocaleString(Qt.locale(Theme.localeName),'f',1)+" "+qsTr("pkt"); color: Theme.headerMuted; font.pointSize: Theme.section; Accessible.ignored: true }
                }
            }
            // Short news above the result: the lead and the records.
            Column {
                id: plates
                objectName: "jump3DPlates"
                readonly property bool leading: popup.competition && card.shown && !scene.playing && !popup.trialShown && Number(ui.context.liveStage || 0)%5===0
                    && card.summary.positionNumber===1 && card.shows("points") && Number((ui.context.standings || {}).count || 0)>1
                anchors { left: parent.left; bottom: card.top; bottomMargin: Theme.dp(8) }
                width: card.width; spacing: Theme.dp(6)
                visible: card.shown
                Plate { shown: plates.leading; title: popup.complete ? (ui.context.qualifications ? qsTr("Wygrywa kwalifikacje") : qsTr("Wygrywa konkurs")) : qsTr("Nowe prowadzenie") }
                Repeater {
                    model: notices
                    Plate { required property var model; shown: !scene.playing; title: model.title; note: model.text }
                }
            }
            Jump3DNext {
                id: nextCard
                readonly property bool shown: popup.atBeam && !!athlete.name
                anchors { left: parent.left; bottom: parent.bottom; bottomMargin: popup.small ? actions.height+Theme.dp(8) : 0 }
                width: Math.min(Theme.dp(400),parent.width)
                instantVisible: popup.role===Jump3DView.Viewer && !popup.complete && !popup.roundPause
                instantEnabled: popup.canJump && !popup.starting
                onInstantJump: {popup.simulate("jumps",1);scene.forceActiveFocus()}
                athlete: ui.context.next || ({})
                gap: ui.context.currentGap ? Number(ui.context.currentGap).toLocaleString(Qt.locale(Theme.localeName),'f',1)+" "+qsTr("pkt") : ""
                opacity: shown ? 1 : 0; visible: opacity>0; enabled: shown
                Behavior on opacity { NumberAnimation { duration: Theme.motion*2 } }
                onChanged: scene.forceActiveFocus()
            }
            Jump3DStandings {
                id: board
                readonly property real edge: (popup.small ? viewBar.y+viewBar.height : closeButton.height)+Theme.dp(10)
                anchors.right: parent.right
                y: edge
                width: Math.min(Theme.dp(popup.small ? 282 : 344),parent.width*.46)
                room: (telemetry.visible ? telemetry.y-(scene.flightGraphics ? flightData.implicitHeight+Theme.dp(10) : 0) : actions.y)-edge-Theme.dp(10)
                longest: closing ? 15 : 10
                ceremony: scene.celebrating
                medals: popup.complete && closing
                closing: popup.tableTime && !scene.playing
                standings: ui.context.standings || ({})
                title: popup.complete ? qsTr("Wyniki końcowe") : popup.roundPause && closing ? (ui.context.roundComplete ? qsTr("Po %1. serii").arg(ui.context.round || 1) : qsTr("Po %1. grupie").arg(ui.context.group || 1)) : qsTr("Klasyfikacja")
                opacity: popup.standingsShown && !popup.startListShown && (!popup.seasonShown || scene.celebrating) && scene.ready && !(empty && (scene.playing || popup.opening)) ? 1 : 0; visible: opacity>0
                Behavior on opacity { NumberAnimation { duration: Theme.motion*2 } }
            }
            Jump3DStartList {
                id: startListBoard
                anchors.right: parent.right
                y: board.edge
                width: board.width
                room: board.room
                list: ui.context.startList || ({})
                opacity: popup.startListShown && popup.competition && scene.ready && !scene.celebrating ? 1 : 0; visible: opacity>0
                Behavior on opacity { NumberAnimation { duration: Theme.motion*2 } }
            }

            Jump3DSeason {
                id: seasonBoard
                anchors.right: parent.right
                y: board.edge
                width: Math.min(Theme.dp(popup.small ? 260 : 330),parent.width*.46)
                room: board.room
                season: ui.context.seasonStandings || ({})
                opacity: popup.seasonShown && scene.ready && !scene.celebrating ? 1 : 0; visible: opacity>0
                Behavior on opacity { NumberAnimation { duration: Theme.motion*2 } }
            }

            // Decisions after the jump.
            Item {
                id: actions
                objectName: "jump3DActions"
                opacity: cameras.opacity; visible: opacity>0
                anchors { right: parent.right; bottom: parent.bottom }
                width: actionRow.implicitWidth+Theme.dp(20); height: actionRow.implicitHeight+Theme.dp(20)
                Jump3DGlass { anchors.fill: parent }
                Row {
                    id: actionRow
                    anchors.centerIn: parent; spacing: Theme.dp(8)
                    Label {
                        objectName: "jump3DCountdown"
                        readonly property int remaining: Number(ui.context.automaticSeconds || 0)
                        visible: popup.canJump && !!ui.context.automaticPlayback && remaining>0
                        anchors.verticalCenter: parent.verticalCenter; leftPadding: Theme.dp(4); rightPadding: Theme.dp(4)
                        text: qsTr("Skok za %1 s").arg(remaining); color: Theme.snow; font.pointSize: Theme.body
                    }
                    Jump3DButton { objectName: "jump3DTable"; visible: popup.competition && !popup.small; text: qsTr("Klasyfikacja"); toggled: popup.standingsShown && !popup.startListShown && !popup.seasonShown; hint: qsTr("Pokaż lub ukryj klasyfikację (klawisz K)"); onClicked: {popup.toggleStandings();scene.forceActiveFocus()} }
                    Jump3DButton { objectName: "jump3DStartListButton"; visible: popup.competition && !popup.small; text: qsTr("Lista startowa"); toggled: popup.startListShown; hint: qsTr("Pokaż lub ukryj listę startową w miejscu klasyfikacji (klawisz L)"); onClicked: {popup.toggleStartList();scene.forceActiveFocus()} }
                    Jump3DButton { objectName: "jump3DSeasonButton"; visible: popup.seasonAvailable && !popup.small; text: qsTr("Wirtualna klasyfikacja"); toggled: popup.seasonShown; hint: qsTr("Klasyfikacja sezonu z punktami, które każdy ma już w tym konkursie pewne (klawisz V)"); onClicked: {popup.toggleSeason();scene.forceActiveFocus()} }
                    Jump3DButton { objectName: "jump3DPause"; visible: scene.playing; text: scene.paused ? qsTr("Wznów") : qsTr("Pauza"); hint: qsTr("Zatrzymaj obraz, na przykład aby ustawić kamerę (spacja)"); onClicked: {scene.paused=!scene.paused;scene.forceActiveFocus()} }
                    Jump3DButton { objectName: "jump3DSkip"; visible: scene.playing; text: scene.replaying ? qsTr("Zakończ powtórkę") : qsTr("Przejdź do wyniku"); hint: qsTr("Pomiń resztę animacji"); onClicked: {popup.skipped=true;scene.skipToResult();scene.forceActiveFocus()} }
                    // Out of the way: only an icon, and only when a Discord webhook is set in the settings.
                    Jump3DButton {
                        objectName: "jump3DPublish"
                        readonly property var publishControl: popup.competition ? ui.find("pushButton_publishJumpDiscord") : null
                        visible: !scene.playing && scene.hasJump && !!publishControl && publishControl.values.enabled!==false
                        enabled: popup.settled && !sending
                        property bool sending: false
                        text: ""; plain: true; implicitWidth: implicitHeight; leftPadding: 0; rightPadding: 0
                        hint: qsTr("Wyślij ten skok na Discorda razem z obrazem 3D")
                        Accessible.name: qsTr("Wyślij skok na Discorda")
                        Image { anchors.centerIn: parent; source: "qrc:/ui/icons/discord.svg"; sourceSize: Qt.size(Theme.dp(18),Theme.dp(18)); opacity: parent.enabled ? .78 : .35 }
                        onClicked: {sending=true;scene.grabToImage(function(result){sending=false;ui.publishJump3D(result.image)});scene.forceActiveFocus()}
                    }
                    Jump3DButton { visible: !scene.playing; objectName: "jump3DReplay"; text: qsTr("Powtórka"); hint: (popup.competition ? qsTr("Obejrzyj ostatni skok jeszcze raz (klawisz R)") : qsTr("Obejrzyj skok jeszcze raz (klawisz R)"))+". "+qsTr("Sposób pokazania zmienisz u góry w trakcie powtórki."); enabled: scene.hasJump && popup.settled; onClicked: {autoReplay.stop();scene.replay();scene.forceActiveFocus()} }
                    Jump3DSimulate {
                        id: simulateButton
                        objectName: "jump3DSimulate"
                        visible: popup.competition && !scene.playing && !popup.complete && !popup.roundPause && popup.role===Jump3DView.Viewer
                        enabled: popup.canJump && !popup.starting
                        team: Number(ui.context.group || 0)>0
                        remaining: Math.max(1,Number(ui.context.athleteCount || 1)-Number(ui.context.athlete || 1)+1)
                        lastRound: Number(ui.context.round || 1)>=Number(ui.context.roundCount || 1)
                        onRequested: function(part,count){popup.simulate(part,count);scene.forceActiveFocus()}
                    }
                    Jump3DButton {
                        objectName: "jump3DPutAside"
                        visible: popup.competition && !!ui.context.canPutAside && !scene.playing
                        enabled: popup.settled
                        text: qsTr("Zapisz i wróć później"); hint: qsTr("Zapisuje konkurs po tej serii. Dokończysz go później.")
                        onClicked: ui.putCompetitionAside(scene.environment.weather)
                    }
                    Jump3DButton {
                        objectName: "jump3DPrimary"
                        visible: !scene.playing && (popup.competition || !popup.panelOpen) // the panel has its own button
                        readonly property bool round: popup.roundPause && !popup.complete
                        text: !popup.competition ? (trial.summary.name ? qsTr("Kolejny skok próbny") : qsTr("Oddaj skok próbny")) : popup.complete ? qsTr("Wróć do konkursu") : round && popup.nextControl ? popup.nextControl.values.text : popup.atBeam ? qsTr("Skok") : popup.opening ? qsTr("Rozpocznij") : qsTr("Następny zawodnik")
                        hint: popup.canJump ? qsTr("Spacja") : ""
                        primary: !podiumButton.visible // the podium comes first once the competition is over
                        leftPadding: Theme.dp(popup.atBeam ? 30 : 16); rightPadding: leftPadding
                        enabled: !popup.competition ? popup.settled : popup.complete ? true : round ? popup.settled && !!popup.nextControl && popup.nextControl.values.enabled : popup.canJump && !popup.starting
                        onClicked: {
                            if(!popup.competition)popup.trialJump()
                            else if(popup.complete)popup.close()
                            else if(round)popup.nextRound()
                            else if(popup.atBeam)popup.nextJump()
                            else popup.showNext(false)
                            scene.forceActiveFocus()
                        }
                    }
                    Jump3DButton {
                        id: podiumButton
                        objectName: "jump3DPodium"
                        visible: popup.canShowEnding
                        primary: true
                        text: appearance.broadcastResults ? qsTr("Pokaż zakończenie") : qsTr("Ceremonia na podium")
                        hint: qsTr("Spacja")
                        onClicked: {popup.showEnding();scene.forceActiveFocus()}
                    }
                }
            }
        }

        Item { // a moment without pictures
            objectName: "jump3DSimulating"
            anchors.centerIn: parent; width: waitingText.implicitWidth+Theme.dp(44); height: waitingText.implicitHeight+Theme.dp(26)
            visible: popup.simulating
            Jump3DGlass { anchors.fill: parent }
            Label { id: waitingText; anchors.centerIn: parent; text: qsTr("Symulacja skoków…"); color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight }
        }
        Jump3DBroadcast {
            id: broadcast
            anchors { fill: parent; margins: Theme.dp(popup.small ? 10 : 24) }
            controlsShown: !scene.pointerResting
            ready: scene.ready || scene.error.length>0
            onShown: function(card) {
                const first=!scene.presenting,kind=card.kind
                scene.present(kind,card.shot===undefined ? -1 : card.shot)
                if(appearance.broadcastJingle && (first || kind==="person" || kind==="odds" || kind==="settled"))scene.jingle(first && index===0)
            }
            onFinished: function(part,skipped){popup.presented(part)}
            onPreviewChanged: broadcast.start("before",scene.programme("before",ui.broadcast("before")))
            onCustomizeRequested: popup.customize()
        }
        // The settings of the programme over everything; a preview waits and begins again in its new form.
        Loader {
            id: programmeSettings
            objectName: "jump3DProgrammeSettings"
            property bool heldBefore: false
            active: false; visible: false
            onLoaded: item.open()
            sourceComponent: Component {
                BroadcastSettings {
                    chosen: !broadcast.active ? 0 : broadcast.part==="between" ? 1 : broadcast.part==="ending" ? 2 : 0
                    onClosed: {
                        programmeSettings.active=false;scene.forceActiveFocus()
                        if(!broadcast.active)return
                        broadcast.held=programmeSettings.heldBefore
                        if(broadcast.part==="before"){if(appearance.broadcastPreview)broadcast.previewChanged();else broadcast.end(true)}
                        else if(!appearance.broadcastResults)broadcast.end(true)
                        else broadcast.start(broadcast.part,scene.programme(broadcast.part,ui.broadcast(broadcast.part)))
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
                onCloseRequested: {popup.panelOpen=false;scene.forceActiveFocus()}
                onProgrammeRequested: popup.customize()
                onHelpRequested: {popup.helpShown=true;scene.forceActiveFocus()}
                onJumpRequested: popup.trialJump()
            }
        }
    }
    component ViewButton: Jump3DButton {
        property string label: text
        plain: true; font.pointSize: Theme.caption
        implicitHeight: Theme.captionMetrics.height+Theme.dp(12)
        Accessible.name: label
    }
    component Plate: Item {
        id: plate
        property bool shown: false
        property string title
        property string note
        width: parent ? parent.width : 0
        height: (plateTitle.implicitHeight+Theme.dp(12))*progress; visible: progress>0; clip: true
        property real progress: shown ? 1 : 0
        Behavior on progress { NumberAnimation { duration: Theme.motion*2.5; easing.type: Easing.OutCubic } }
        Accessible.role: Accessible.StaticText; Accessible.name: title+(note.length ? ": "+note : "")
        Rectangle { width: parent.width*plate.progress; height: parent.height; radius: Theme.dp(6); color: Theme.signal }
        Label { id: plateTitle; x: Theme.dp(14); anchors.verticalCenter: parent.verticalCenter; text: plate.title; color: Theme.stadium; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight; Accessible.ignored: true }
        Label { anchors.left: plateTitle.right; anchors.leftMargin: Theme.dp(12); anchors.right: parent.right; anchors.rightMargin: Theme.dp(10); anchors.baseline: plateTitle.baseline; elide: Text.ElideRight; text: plate.note; color: Theme.stadium; font.pointSize: Theme.body; Accessible.ignored: true }
    }
    component GlassBack: Item {
        property var control
        Jump3DGlass { anchors.fill: parent }
        Rectangle { anchors.fill: parent; radius: Theme.controlRadius+Theme.dp(2); color: Theme.snow; opacity: parent.control.down ? .22 : parent.control.hovered ? .12 : 0 }
        Rectangle { anchors.fill: parent; radius: Theme.controlRadius+Theme.dp(2); color: "transparent"; border.width: parent.control.visualFocus ? Theme.focusBorder : 0; border.color: Theme.signal }
    }
}
