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
    // The inrun cameras in the order of the list and of the keys.
    readonly property var inrunOrder: [Jump3DView.InrunGate,Jump3DView.InrunTable,Jump3DView.InrunRail,Jump3DView.InrunFree,Jump3DView.InrunStand,Jump3DView.InrunHalf,Jump3DView.InrunSame]
    readonly property bool small: width<Theme.dp(760) || height<Theme.dp(520)
    readonly property bool jumping: competition && Number(ui.context.liveStage || 0)>0 && Number(ui.context.liveStage)<5
    readonly property bool roundPause: competition && (!!ui.context.roundComplete || !!nextControl && nextControl.values.available===true)
    readonly property bool complete: competition && !!ui.context.complete
    readonly property var jumpControl: competition ? ui.find("pushButton_jump") : null
    readonly property var nextControl: competition ? ui.find("pushButton_goToNext") : null
    readonly property var nameNode: competition ? ui.find("label_nameAndSurname") : null
    readonly property bool settled: !jumping && !trial.busy && (scene.finished || !scene.called || !scene.playing)
    // During a jump the controls leave the picture until the pointer moves.
    readonly property bool controlsShown: !scene.playing || scene.paused || !scene.pointerResting || panelOpen || inrunChooser.open || flightChooser.open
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
        scene.forceActiveFocus()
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
            scene.wake()
            const control=event.modifiers & Qt.ControlModifier,shift=event.modifiers & Qt.ShiftModifier
            const digit=event.key>=Qt.Key_1 && event.key<=Qt.Key_9 ? event.key-Qt.Key_1 : -1
            // Shift with a digit gives the sign printed above it.
            const inrun=shift ? (digit>=0 ? digit : [Qt.Key_Exclam,Qt.Key_At,Qt.Key_NumberSign,Qt.Key_Dollar,Qt.Key_Percent,Qt.Key_AsciiCircum,Qt.Key_Ampersand].indexOf(event.key)) : -1
            if(event.key===Qt.Key_Escape)popup.close()
            else if(control && event.key===Qt.Key_S)scene.saveView()
            else if(control)event.accepted=false
            else if(inrun>=0 && inrun<popup.inrunOrder.length)scene.inrunCamera=popup.inrunOrder[inrun]
            else if(digit>=0 && !shift)scene.camera=digit
            else if(event.key===Qt.Key_Space && scene.playing){if(!event.isAutoRepeat)scene.paused=!scene.paused}
            else if(event.key===Qt.Key_Plus || event.key===Qt.Key_Equal)scene.zoomBy(1)
            else if(event.key===Qt.Key_Minus)scene.zoomBy(-1)
            else if(event.key===Qt.Key_S)scene.mirrored=!scene.mirrored
            else if(event.key===Qt.Key_0)scene.resetView()
            else if(scene.freedom!==Jump3DView.Fixed && [Qt.Key_Left,Qt.Key_Right,Qt.Key_Up,Qt.Key_Down].indexOf(event.key)>=0) {
                const across=event.key===Qt.Key_Right ? 1 : event.key===Qt.Key_Left ? -1 : 0,up=event.key===Qt.Key_Up ? 1 : event.key===Qt.Key_Down ? -1 : 0
                if(shift)scene.turnBy(across*5,up*4);else scene.moveBy(across*.05,up*.05)
            }
            else if(scene.freedom===Jump3DView.Turns && (event.key===Qt.Key_PageUp || event.key===Qt.Key_PageDown))scene.moveBy(0,0,event.key===Qt.Key_PageUp ? -1 : 1)
            else if(event.key===Qt.Key_R && scene.hasJump && popup.settled)scene.replay()
            else event.accepted=false
        }
        Jump3DView {
            id: scene
            objectName: "jump3DScene"
            focus: true // not a button: every shortcut works on the picture
            anchors.fill: parent
            reducedMotion: Theme.motion===0
            Accessible.role: Accessible.Graphic
            Accessible.name: qsTr("Animacja skoku w 3D")
            opacity: ready ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.motion*3 } }
        }
        Jump3DTrial { id: trial }
        // The wheel changes the distance of every camera, dragging turns or moves the free ones.
        MouseArea {
            id: lens
            objectName: "jump3DLens"
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            property point last
            property string mode: "" // "turn" or "move" while the mouse drags a free camera
            readonly property bool turns: scene.freedom!==Jump3DView.Fixed
            property bool used: false
            cursorShape: !popup.controlsShown ? Qt.BlankCursor : mode==="move" ? Qt.SizeAllCursor : mode==="turn" ? Qt.ClosedHandCursor : Qt.ArrowCursor
            // Free cameras: the right button changes the direction, Ctrl with the left one the position.
            onPressed: function(mouse) {
                last=Qt.point(mouse.x,mouse.y);scene.forceActiveFocus()
                mode=!turns ? "" : mouse.button===Qt.RightButton ? "turn" : mouse.modifiers & Qt.ControlModifier ? "move" : ""
            }
            onPositionChanged: function(mouse) {
                const x=mouse.x-last.x,y=mouse.y-last.y
                last=Qt.point(mouse.x,mouse.y)
                if(!turns || mode==="" || !pressed)return
                if(mode==="move")scene.moveBy(-x/Math.max(1,height),y/Math.max(1,height))
                else scene.turnBy(-x*180/Math.max(1,width),y*110/Math.max(1,height))
                used=true
            }
            onReleased: mode=""
            onCanceled: mode=""
            onWheel: function(wheel) {
                const delta=wheel.angleDelta.y,steps=Math.max(-3,Math.min(3,delta!==0 ? delta/120 : wheel.pixelDelta.y/40))
                if(steps!==0 && scene.freedom===Jump3DView.Turns && wheel.modifiers & Qt.ControlModifier)scene.moveBy(0,0,-steps)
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

            // What is on the screen.
            Item {
                id: titleBar
                opacity: cameras.opacity; visible: opacity>0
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
            Jump3DButton { id: settingsButton; objectName: "jump3DSettings"; opacity: cameras.opacity; visible: !popup.panelOpen && opacity>0; anchors.right: closeButton.left; anchors.rightMargin: Theme.dp(8); text: qsTr("Ustawienia"); hint: qsTr("Jakość obrazu, pora dnia, wiatr i skok próbny"); background: GlassBack { control: settingsButton } onClicked: popup.panelOpen=true }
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
                opacity: popup.controlsShown ? 1 : 0; visible: opacity>0
                Behavior on opacity { NumberAnimation { duration: Theme.motion*2 } }
                Jump3DGlass { anchors.fill: parent }
                Row {
                    id: cameraRow
                    anchors.centerIn: parent; spacing: Theme.dp(2)
                    Jump3DChooser {
                        id: inrunChooser
                        objectName: "jump3DInrunCamera"; listName: "jump3DInrunCameras"
                        caption: qsTr("Na rozbiegu"); current: popup.inrunOrder.indexOf(scene.inrunCamera); onAir: scene.inrunOnAir
                        hint: open ? "" : qsTr("Kamera od belki do wyjścia z progu (Shift i cyfra)")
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
                        caption: qsTr("W locie"); current: scene.camera; onAir: !scene.inrunOnAir
                        hint: open ? "" : qsTr("Kamera lotu, lądowania i wybiegu (cyfry 1–9)")
                        choices: [
                            {name:qsTr("TV 1"),note:qsTr("Z okolic wieży sędziowskiej"),key:"1"},
                            {name:qsTr("TV 2"),note:qsTr("Z boku zeskoku, obraca się za skoczkiem"),key:"2"},
                            {name:qsTr("TV 3"),note:qsTr("Od strony wybiegu, przodem do skoczka"),key:"3"},
                            {name:qsTr("Zbliżenia"),note:qsTr("Kolejne ujęcia z bliska"),key:"4"},
                            {name:qsTr("Za skoczkiem"),note:qsTr("Leci tuż za plecami"),key:"5"},
                            {name:qsTr("Oczami skoczka"),note:qsTr("To, co widzi skoczek"),key:"6"},
                            {name:qsTr("Wolna (zmienia pozycję)"),note:qsTr("Leci ze skoczkiem. Obracasz ją i przesuwasz myszą."),key:"7"},
                            {name:qsTr("Wolna (zmienia kąt)"),note:qsTr("Stoi w wybranym miejscu i obraca się za skoczkiem. Miejsce ustawiasz myszą."),key:"8"},
                            {name:qsTr("Wolna (pół na pół)"),note:qsTr("Trochę leci za skoczkiem, trochę się obraca. Ustawiasz ją myszą."),key:"9"}]
                        onChosen: function(index){scene.camera=index;scene.forceActiveFocus()}
                    }
                }
            }

            // How the chosen camera looks: distance, side of the hill and a way back.
            Item {
                id: viewBar
                objectName: "jump3DViewBar"
                width: viewRow.implicitWidth+Theme.dp(8); height: viewRow.implicitHeight+Theme.dp(8)
                x: cameras.fits ? Math.max(0,Math.min(parent.width-width,cameras.x+(cameras.width-width)/2)) : 0
                y: cameras.y+cameras.height+Theme.dp(6)
                opacity: cameras.opacity; visible: opacity>0
                Jump3DGlass { anchors.fill: parent }
                Row {
                    id: viewRow
                    anchors.centerIn: parent; spacing: Theme.dp(2)
                    ViewButton { objectName: "jump3DCloser"; text: "+"; label: qsTr("Przybliż"); hint: qsTr("Przybliż (kółko myszy)"); onClicked: scene.zoomBy(1) }
                    ViewButton { objectName: "jump3DFurther"; text: "−"; label: qsTr("Oddal"); hint: qsTr("Oddal (kółko myszy)"); onClicked: scene.zoomBy(-1) }
                    ViewButton { objectName: "jump3DSide"; visible: scene.inrunOnAir || scene.camera!==Jump3DView.FirstPerson; text: qsTr("Z drugiej strony"); checked: scene.mirrored; hint: qsTr("Pokaż skok z przeciwnej strony skoczni (klawisz S)"); Accessible.role: Accessible.CheckBox; onClicked: scene.mirrored=!scene.mirrored }
                    ViewButton { objectName: "jump3DResetView"; visible: scene.viewChanged; text: qsTr("Domyślny widok"); hint: qsTr("Przywróć odległość i kierunek tej kamery (klawisz 0)"); onClicked: scene.resetView() }
                    ViewButton { objectName: "jump3DSaveView"; visible: scene.viewUnsaved; primary: true; text: qsTr("Zapisz widok"); hint: qsTr("Bez zapisania następny skok wróci do poprzedniego widoku (Ctrl+S)."); onClicked: {scene.saveView();scene.forceActiveFocus()} }
                    Label { visible: lens.turns && !lens.used && !popup.small; anchors.verticalCenter: parent.verticalCenter; leftPadding: Theme.dp(8); rightPadding: Theme.dp(8); text: scene.freedom===Jump3DView.Travels ? qsTr("Prawy przycisk myszy: kąt. Ctrl i lewy przycisk: położenie. Kółko: odległość.") : qsTr("Prawy przycisk myszy: kąt. Ctrl i lewy przycisk: położenie. Ctrl i kółko: bliżej lub dalej od skoczni."); color: Theme.snow; font.pointSize: Theme.caption }
                }
            }

            // Wind on the hill and the distance needed for the lead: of the jump on the screen,
            // or of the next one while its athlete waits for the decision.
            Jump3DConditions {
                id: conditions
                objectName: "jump3DConditions"
                readonly property bool ahead: popup.competition && popup.canJump && !scene.playing
                readonly property var known: scene.conditions
                readonly property var beatNode: popup.competition ? ui.find("label_toBeatDistance") : null
                readonly property var advanceNode: popup.competition ? ui.find("label_toAdvancementDistance") : null
                function metres(value) {return value>0 ? Number(value).toLocaleString(Qt.locale(Theme.localeName),'f',1)+" m" : ""}
                title: ahead ? qsTr("Wiatr przed następnym skokiem") : qsTr("Wiatr przed skokiem")
                sections: ahead ? ui.context.windPreview || [] : known.sections || []
                forecast: Number((ahead ? ui.context.windValue : known.forecast) || 0)
                toBeat: ahead ? (beatNode ? beatNode.values.text || "" : "") : metres(known.toBeat)
                toAdvance: ahead ? (advanceNode ? advanceNode.values.text || "" : "") : metres(known.toAdvance)
                travelled: !ahead && scene.playing && scene.phase===2 ? scene.distance : -1
                width: Math.min(Theme.dp(popup.small ? 230 : 290),parent.width)
                y: (cameras.fits ? titleBar.height : viewBar.y+viewBar.height)+Theme.dp(8)
                readonly property real floor: card.shown ? card.y : actions.y
                visible: scene.conditionsShown && scene.ready && scene.called && y+height+Theme.dp(8)<=floor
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
                opacity: cameras.opacity; visible: opacity>0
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
                    Jump3DButton { objectName: "jump3DPause"; visible: scene.playing; text: scene.paused ? qsTr("Wznów") : qsTr("Pauza"); hint: qsTr("Zatrzymaj obraz, na przykład aby ustawić kamerę (spacja)"); onClicked: {scene.paused=!scene.paused;scene.forceActiveFocus()} }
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
                onCloseRequested: {popup.panelOpen=false;scene.forceActiveFocus()}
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
    component GlassBack: Item {
        property var control
        Jump3DGlass { anchors.fill: parent }
        Rectangle { anchors.fill: parent; radius: Theme.controlRadius+Theme.dp(2); color: Theme.snow; opacity: parent.control.down ? .22 : parent.control.hovered ? .12 : 0 }
        Rectangle { anchors.fill: parent; radius: Theme.controlRadius+Theme.dp(2); color: "transparent"; border.width: parent.control.visualFocus ? Theme.focusBorder : 0; border.color: Theme.signal }
    }
}
