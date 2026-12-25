import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Popup {
    id: popup
    objectName: "raceLiveSettings"
    parent: Overlay.overlay
    modal: true; focus: true
    width: Math.min(Theme.dp(420),parent ? parent.width-24 : 340)
    height: Math.min(implicitHeight,parent ? parent.height-24 : implicitHeight)
    x: parent ? (parent.width-width)/2 : 0
    y: parent ? Math.max(12,(parent.height-height)/2) : 0
    padding: Theme.dp(16)
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    enter: PopupFade {}
    exit: PopupFade { leaving: true }
    readonly property var liveControl: ui.find("checkBox_liveCompetition")
    readonly property bool progressive: !!liveControl && !!liveControl.values.value
    onAboutToShow: ui.setLiveConfigurationOpen(true)
    onClosed: ui.setLiveConfigurationOpen(false)
    background: Surface { fillColor: Theme.surface; edgeColor: Theme.outline; strokeWidth: 1 }
    contentItem: ScrollView {
        id: scroll
        contentWidth: availableWidth; implicitHeight: content.implicitHeight
        clip: true
        ColumnLayout {
            id: content
            width: scroll.availableWidth; spacing: Theme.dp(10)
            Label { text: qsTr("Relacja i automatyczne skoki"); color: Theme.ink; font.family: Theme.displayFamily; font.pointSize: Theme.heading; Layout.fillWidth: true; wrapMode: Text.WordWrap }
            CheckHelp {
                Layout.fillWidth: true; controlName: "raceProgressiveReveal"
                text: qsTr("Pokazuj skok stopniowo")
                checked: popup.progressive
                editable: !!popup.liveControl && popup.liveControl.values.enabled
                explanation: qsTr("Wstępny wiatr, odległość i lądowanie, noty, a potem końcowy wiatr i wynik. Ostatnia sekunda jest stała. Bez not relacja jest krótsza.")
                onClicked: ui.activate(popup.liveControl.values.id)
            }
            Label { text: qsTr("Czas relacji"); color: Theme.muted; font.pointSize: Theme.caption; Layout.fillWidth: true }
            LiveDuration { controlName: "raceFlightDuration"; Layout.fillWidth: true; flight: true; enabled: popup.progressive
            }
            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.divider }
            CheckHelp {
                Layout.fillWidth: true; controlName: "raceAutomaticPlayback"
                text: qsTr("Oddawaj skoki automatycznie")
                checked: !!ui.context.automaticPlayback
                editable: !ui.context.complete && !ui.context.roundComplete
                explanation: qsTr("Kolejni zawodnicy skaczą bez klikania. Automat zatrzymuje się na końcu grupy lub serii; przechodzisz dalej ręcznie.")
                onClicked: ui.setAutomaticPlayback(value)
            }
            Label { text: qsTr("Przerwa przed następnym skokiem"); color: Theme.muted; font.pointSize: Theme.caption; Layout.fillWidth: true }
            LiveDuration { controlName: "raceWaitDuration"; Layout.fillWidth: true; 
            }
            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.divider }
            CheckHelp {
                Layout.fillWidth: true; controlName: "racePlaceArrows"
                text: qsTr("Strzałki awansu w tabelach wyników")
                checked: appearance.placeArrows
                explanation: qsTr("Od drugiej serii przy miejscu widać, o ile pozycji ktoś awansował lub spadł od poprzedniej serii.")
                onClicked: appearance.placeArrows=value
            }
            SCheck {
                Layout.fillWidth: true
                visible: !!ui.context.discordAvailable
                text: qsTr("Wysyłaj każdy skok na Discord")
                checked: !!ui.context.liveDiscord
                onClicked: ui.setLiveDiscord(checked)
            }
            SButton { objectName: "raceProgramme"; text: qsTr("Zapowiedzi i wyniki TV w widoku 3D…"); hint: qsTr("Styl, tempo, plansze, ujęcia i dźwięk, z podglądem"); Layout.fillWidth: true; onClicked: programme.active=true }
            Loader { id: programme; active: false; visible: false; onLoaded: item.open(); sourceComponent: Component { BroadcastSettings { onClosed: programme.active=false } } }
            SButton { text: qsTr("Gotowe"); Layout.fillWidth: true; onClicked: popup.close() }
        }
    }
}
