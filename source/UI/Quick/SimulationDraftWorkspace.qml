import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

ColumnLayout {
    id: workspace
    objectName: "simulationDraftWorkspace"
    property var node
    readonly property var backend: node.values.backend
    readonly property bool hill: !!node.values.hill
    property bool appearanceOpen: false
    spacing: Theme.dp(6)
    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Zmiany tylko dla tej symulacji"); color: Theme.muted; font.pointSize: Theme.caption; wrapMode: Text.WordWrap; Layout.fillWidth: true }
        HelpDot { explanation: qsTr("Edytujesz kopię danych dla tej rozgrywki. Oryginalna paczka w bazie danych pozostaje bez zmian.") }
        SButton { text: workspace.node.values.season ? qsTr("Cofnij edycję") : qsTr("Przywróć z paczki"); enabled: workspace.backend.valid; onClicked: {workspace.forceActiveFocus(); workspace.backend.reset()} }
    }
    ColumnLayout {
        visible: workspace.hill && ui.profile==="CompetitionConfigWindow" && !workspace.node.values.season
        Layout.fillWidth: true; spacing: Theme.dp(5)
        Label { text: qsTr("Zaawansowana edycja skoczni"); color: Theme.ink; font.family: Theme.displayFamily; font.pointSize: Theme.section; Layout.fillWidth: true }
        RowLayout {
            Layout.fillWidth: true
            Node { objectName: "inlineHillPack"; node: ui.find("comboBox_hillPack"); Layout.fillWidth: true; Layout.minimumWidth: 0 }
            Node { objectName: "inlineHillChoice"; node: ui.find("comboBox_existingHill"); Layout.fillWidth: true; Layout.minimumWidth: 0 }
        }
    }
    Label { visible: text.length>0; text: workspace.backend.message; color: Theme.danger; font.pointSize: Theme.body; wrapMode: Text.WordWrap; Layout.fillWidth: true }
    EmptyState {
        visible: !workspace.backend.valid
        Layout.fillWidth: true; Layout.fillHeight: true
        title: workspace.hill ? qsTr("Nie wybrano skoczni") : qsTr("Nie wybrano zawodnika")
        description: qsTr("Wybierz paczkę i jej pozycję w sekcji Konfiguracja.")
    }
    SectionTabs {
        visible: !workspace.hill && workspace.backend.valid
        Layout.fillWidth: true
        options: [qsTr("Profil"),qsTr("Styl i wygląd")]
        currentIndex: workspace.appearanceOpen ? 1 : 0
        onSelected: function(index) {workspace.appearanceOpen=index===1}
    }
    Loader {
        active: workspace.backend.valid; visible: active
        Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumWidth: 0; Layout.minimumHeight: 0
        sourceComponent: workspace.hill ? hillEditor : athleteEditor
    }
    Component { id: hillEditor; HillEditor { backend: workspace.backend } }
    Component {
        id: athleteEditor
        ScrollView {
            id: athleteScroll
            contentWidth: availableWidth; clip: true
            Loader {
                width: athleteScroll.availableWidth
                sourceComponent: workspace.appearanceOpen ? athleteAppearance : athleteProfile
                onLoaded: athleteScroll.contentItem.contentY=0
            }
            Component { id: athleteAppearance; AthleteAppearanceEditor { backend: workspace.backend; profiles: workspace.backend.profiles } }
            Component { id: athleteProfile; AthletePatches { backend: workspace.backend } }
        }
    }
}
