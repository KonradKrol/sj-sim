import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

ColumnLayout {
    id: library
    property var backend
    property bool readOnly: !!backend && backend.locked
    property string heading: qsTr("Zawodnicy")
    RosterPresets { enabled: !library.readOnly; visible: !library.backend.savedList; backend: library.backend; stacked: true; Layout.fillWidth: true }

    readonly property bool cramped: height<280
    spacing: cramped ? 4 : 8
    Label { visible: !library.cramped; text: library.heading; color: Theme.ink; font.family: Theme.displayFamily; font.pointSize: Theme.section }
    GridLayout {
        columns: library.width >= 400 || library.cramped ? 2 : 1
        Layout.fillWidth: true; columnSpacing: 8; rowSpacing: 8
        SField { objectName: "rosterSearch"; Layout.fillWidth: true; Layout.minimumWidth: 0; text: library.backend.query; placeholderText: qsTr("Szukaj nazwiska lub kraju"); Accessible.name: placeholderText; onTextEdited: library.backend.query=text }
        SChoice { objectName: "rosterCountry"; Layout.fillWidth: true; Layout.minimumWidth: 0; Layout.preferredWidth: 150; model: library.backend.countries; currentIndex: library.backend.country; Accessible.name: qsTr("Kraj"); onActivated: library.backend.country=currentIndex }
    }
    RowLayout {
        visible: library.backend.membership && !library.backend.savedList && !library.readOnly
        Layout.fillWidth: true; spacing: 8
        SButton {
            objectName: "rosterSelectAll"; Layout.fillWidth: true; Layout.minimumWidth: 0
            implicitHeight: library.cramped ? Theme.dp(32) : Theme.controlHeight
            text: qsTr("Zaznacz wszystkich"); quiet: true
            hint: qsTr("Dodaje do listy startowej wszystkich zawodników pasujących do wyszukiwania i kraju.")
            enabled: candidates.count>0; onClicked: library.backend.addVisible()
        }
        SButton {
            objectName: "rosterDeselectAll"; Layout.fillWidth: true; Layout.minimumWidth: 0
            implicitHeight: library.cramped ? Theme.dp(32) : Theme.controlHeight
            text: qsTr("Odznacz wszystkich"); quiet: true
            hint: qsTr("Usuwa z listy startowej wszystkich zawodników pasujących do wyszukiwania i kraju.")
            enabled: candidates.count>0; onClicked: library.backend.removeVisible()
        }
    }
    ListView {
        id: candidates
        objectName: "rosterLibrary"
        Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 0
        model: library.backend.library
        spacing: 4; clip: true; activeFocusOnTab: true
        ScrollBar.vertical: ScrollBar {}
        section.property: library.backend.savedList && library.backend.grouped ? "countryCode" : ""
        section.delegate: Label {
            required property string section
            width: candidates.width
            text: section; color: Theme.ink; font.bold: true; font.pointSize: Theme.body
            topPadding: Theme.dp(7); bottomPadding: Theme.dp(3)
        }
        delegate: RosterRow { enabled: !library.readOnly; required property var model; width: candidates.width; backend: library.backend; athleteId: model.athleteId; athleteName: model.athleteName; countryCode: model.countryCode; flagSource: model.flagSource || ""; included: model.included }
        EmptyState { parent: candidates; anchors.fill: parent; compact: parent.height<150; visible: candidates.count===0; title: qsTr("Brak pasujących zawodników"); description: qsTr("Zmień nazwisko lub kraj, aby zobaczyć innych zawodników."); actionText: library.backend.query.length || library.backend.country>0 ? qsTr("Wyczyść filtry") : ""; onTriggered: {library.backend.query="";library.backend.country=0} }
    }
}
