import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Window 2.15
import QtQuick.Layouts 1.15

Flow {
    id: controls
    readonly property var history: ui.find("resultsHistory")
    readonly property var liveControl: ui.find("checkBox_liveCompetition")
    readonly property var jumpControl: ui.find("pushButton_jump")
    readonly property var nextControl: ui.find("pushButton_goToNext")
    readonly property real toolHeight: Math.max(Theme.dp(38),Theme.bodyMetrics.height+Theme.dp(12))
    enabled: !history || !history.values.paused
    RaceLiveSettings { id: liveSettings }
    spacing: Theme.dp(8)
    RaceToolGroup {
        width: implicitWidth
        SButton {
            objectName: "racePrimaryAction"
            readonly property bool jumping: !ui.context.complete && !ui.context.roundComplete && !(controls.nextControl && controls.nextControl.values.available===true)
            readonly property var sourceControl: jumping ? controls.jumpControl : controls.nextControl
            text: sourceControl ? sourceControl.values.text : ""
            enabled: !!sourceControl && sourceControl.values.enabled
            primary: true; dense: true; font.pointSize: Theme.body
            implicitWidth: Theme.dp(160)
            implicitHeight: controls.toolHeight
            onClicked: ui.activate(sourceControl.values.id)
        }
        Item {
            id: preview3D
            readonly property bool jumping: !ui.context.complete && !ui.context.roundComplete && !(controls.nextControl && controls.nextControl.values.available===true)
            readonly property bool available: !!ui.context.jump3DAvailable
            property bool opened: false
            // Chosen in the overview of the season: the 3D view opens by itself, once.
            property bool wanted: false
            readonly property bool due: wanted && (jumping ? preview3DButton.enabled : available && !!ui.context.canPutAside) && !!Window.window && controls.width>0
            Component.onCompleted: wanted=ui.takePlayIn3D()
            Timer { running: preview3D.due; interval: 30; onTriggered: {preview3D.wanted=false;preview3D.opened=true} }
            visible: jumping
            implicitWidth: preview3DButton.implicitWidth; implicitHeight: controls.toolHeight
            SToolButton {
                id: preview3DButton
                objectName: "raceJump3D"
                anchors.fill: parent
                text: "3D"; iconSource: "qrc:/ui/icons/tools/jump3d.svg"
                font.weight: Font.Bold
                Accessible.name: qsTr("Konkurs w 3D")
                hint: qsTr("Prowadź konkurs w widoku 3D. Wyniki zapisują się jak zwykle.")
                enabled: preview3D.available && !!controls.jumpControl && controls.jumpControl.values.enabled
                onClicked: preview3D.opened=true
                background: Rectangle {
                    radius: Theme.controlRadius
                    color: preview3DButton.down || preview3DButton.hovered ? Theme.selection : Theme.raised
                    border.width: preview3DButton.visualFocus ? Theme.focusBorder : 0; border.color: Theme.accent
                    Rectangle { anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: Theme.controlRadius; rightMargin: Theme.controlRadius } height: Theme.dp(2); color: Theme.accent; opacity: preview3DButton.enabled ? 1 : .35 }
                }
            }
            // A disabled button does not react to the pointer, so the reason is given here.
            MouseArea {
                id: preview3DReason
                property bool asked: false
                anchors.fill: parent; enabled: !preview3D.available; hoverEnabled: enabled
                onClicked: asked=true
                onExited: asked=false
                ToolTip.visible: enabled && (containsMouse || asked)
                ToolTip.delay: asked ? 0 : 350
                ToolTip.text: qsTr("Podgląd 3D potrzebuje certyfikatu FIS skoczni. Tej skoczni jeszcze go brakuje.")
            }
        }
        // The results programme and podium share one entry point after the last jump.
        SButton {
            objectName: "racePodium3D"
            visible: !!ui.context.complete && (appearance.broadcastResults || !!ui.context.ceremony) && preview3D.available
            text: appearance.broadcastResults ? qsTr("Zakończenie w 3D") : qsTr("Ceremonia na podium")
            primary: true; dense: true; font.pointSize: Theme.body
            implicitHeight: controls.toolHeight
            onClicked: preview3D.opened=true
        }
        Loader {
            active: preview3D.opened
            visible: false
            onLoaded: item.open()
            sourceComponent: Component { Jump3DWindow { onClosed: preview3D.opened=false } }
        }
        SToolButton {
            objectName: "raceLiveToggle"; text: ui.context.automaticPlayback ? qsTr("Automat ▾") : qsTr("Relacja ▾")
            hint: qsTr("Relacja skoku i automatyczne skoki")
            checked: !!ui.context.automaticPlayback || (!!controls.liveControl && !!controls.liveControl.values.value)
            enabled: !!controls.liveControl
            onClicked: liveSettings.open()
        }
        SToolButton {
            objectName: "racePutAside"; visible: !!ui.context.canPutAside
            text: qsTr("Zapisz i wróć później")
            hint: qsTr("Zapisuje konkurs po tej serii. Dokończysz go później.")
            onClicked: ui.putCompetitionAside()
        }
        SToolButton { objectName: "editNextKoGroups"; visible: !!ui.context.nextKoEditable; text: qsTr("Grupy KO…"); onClicked: ui.editNextKoGroups() }
        SToolButton { visible: !!ui.context.complete && !!ui.context.quickResults; text: qsTr("Zapisz wyniki…"); onClicked: ui.saveQuickResults() }
        // Final results: offered next to "finish" so they can be saved before the window closes.
        SToolButton {
            objectName: "raceSaveFinalResults"
            readonly property var exportControl: ui.find("pushButton_exportResultsImage")
            visible: !!ui.context.complete && !!exportControl
            text: qsTr("Zapisz wyniki jako obraz…")
            hint: qsTr("Zapisuje końcowe wyniki jako PNG i kopiuje je do schowka.")
            onClicked: if(exportControl)ui.activate(exportControl.values.id,-1)
        }
    }
    RaceToolGroup {
        width: implicitWidth
        Label { text: qsTr("Belka"); color: Theme.muted; font.pointSize: Theme.caption; Layout.leftMargin: Theme.dp(4); Layout.rightMargin: Theme.dp(2) }
        RowLayout {
            spacing: Theme.dp(6)
            readonly property var gate: ui.find("spinBox_actualGate")
            SToolButton { text: "−"; autoRepeat: true; autoRepeatDelay: 250; autoRepeatInterval: 60; enabled: !!parent.gate && parent.gate.values.enabled && !ui.context.complete && !ui.context.roundComplete && parent.gate.values.value>parent.gate.values.minimum; onClicked: ui.edit(parent.gate.values.id,parent.gate.values.value-1) }
            Label { text: parent.gate ? parent.gate.values.value : "—"; font.family: Theme.mono; font.bold: true; font.pointSize: Theme.section; color: Theme.ink; horizontalAlignment: Text.AlignHCenter; Layout.minimumWidth: Theme.dp(32) }
            SToolButton { text: "+"; autoRepeat: true; autoRepeatDelay: 250; autoRepeatInterval: 60; enabled: !!parent.gate && parent.gate.values.enabled && !ui.context.complete && !ui.context.roundComplete && parent.gate.values.value<parent.gate.values.maximum; onClicked: ui.edit(parent.gate.values.id,parent.gate.values.value+1) }
        }
        SToolButton { text: ""; iconSource: "qrc:/ui/icons/tools/auto.svg"; Accessible.name: qsTr("Dobierz belkę"); enabled: !ui.context.complete && !ui.context.roundComplete && (!ui.context.liveStage || ui.context.liveStage>=5); hint: qsTr("Dobierz belkę do warunków."); onClicked: ui.suggestRaceGate(false) }
        SToolButton {
            objectName: "raceAutomaticGate"; text: qsTr("Auto")
            readonly property var setting: ui.find("checkBox_automaticRaceGate")
            checked: !!setting && !!setting.values.value
            Accessible.name: qsTr("Automatyczna belka")
            hint: qsTr("Automatycznie zmienia belkę.")
            onClicked: if(setting)ui.activate(setting.values.id)
        }
        SToolButton {
            objectName: "raceCoachGate"; text: qsTr("TRENER")
            hint: qsTr("Obniż belkę o 1 na życzenie trenera"); Accessible.name: hint
            checked: Number(ui.context.coachReduction)>0
            readonly property var coachControl: ui.find("pushButton_coachGate")
            enabled: !!coachControl && coachControl.values.enabled && !!ui.context.canLowerCoachGate && !ui.context.complete && !ui.context.roundComplete && (!ui.context.liveStage || ui.context.liveStage>=5)
            onClicked: ui.lowerCoachGate()
        }
    }
    RaceToolGroup {
        width: implicitWidth
        SToolButton { text: qsTr("Czekaj 30s"); readonly property var waitControl: ui.find("pushButton_generateNewWinds"); enabled: !ui.context.complete && !!waitControl && waitControl.values.enabled; onClicked: if(waitControl)ui.activate(waitControl.values.id) }
        SToolButton {
            objectName: "raceConditionsOptions"
            text: ""; iconSource: "qrc:/ui/icons/weather/rain.svg"
            hint: qsTr("Ustawienia wiatru i opadów"); Accessible.name: hint
            readonly property var settingsControl: ui.find("pushButton_windsGeneratorSettings")
            enabled: !!settingsControl && settingsControl.values.enabled
            onClicked: if(settingsControl)ui.activate(settingsControl.values.id)
        }
    }
    RaceToolGroup {
        width: implicitWidth
        SToolButton {
            objectName: "skipCurrentJump"; text: "DNS"
            hint: qsTr("Pomiń skok aktualnego zawodnika"); Accessible.name: hint
            enabled: !ui.context.complete && !ui.context.roundComplete && (!ui.context.liveStage || ui.context.liveStage>=5)
            onClicked: ui.skipCurrentJump()
        }
        SToolButton {
            objectName: "raceManipulateJump"; text: ""; iconSource: "qrc:/ui/icons/tools/adjust.svg"
            hint: qsTr("Jednorazowo manipuluj skokiem"); Accessible.name: qsTr("Manipulacja skoku")
            checked: !!ui.context.manipulationPending
            readonly property var manipulationControl: ui.find("pushButton_manipulateJump")
            enabled: !!manipulationControl && manipulationControl.values.enabled && !ui.context.complete && !ui.context.roundComplete
            onClicked: if(manipulationControl)ui.activate(manipulationControl.values.id)
        }
    }
}
