import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Pane {
    id: footer
    readonly property var submit: ui.find("pushButton_submit")
    readonly property bool competition: ui.profile === "CompetitionConfigWindow"
    padding: Theme.compact ? 4 : 12
    background: Rectangle { color: Theme.surface; border.color: Theme.outline }
    function start() {
        footer.forceActiveFocus()
        if (!submit || !submit.values.enabled) return
        if (competition) ui.startCompetition(submit.values.id)
        else ui.activate(submit.values.id)
    }
    contentItem: RowLayout {
        spacing: Theme.compact ? 8 : 16
        Label { visible: footer.width >= 700; text: footer.competition ? qsTr("Ctrl+Enter · rozegraj") : qsTr("Ctrl+Enter · rozpocznij symulację"); color: Theme.muted; font.pointSize: Theme.caption; Layout.fillWidth: true }
        SButton {
            objectName: "startCompetition"
            visible: footer.competition
            Layout.fillWidth: true; Layout.maximumWidth: footer.width >= 700 ? 320 : 10000
            primary: true
            enabled: !!footer.submit && footer.submit.values.enabled === true
            text: ui.context.in3D && appearance.playIn3D ? qsTr("Rozegraj w 3D") : qsTr("Rozegraj")
            hint: qsTr("Sprawdza ustawienia i zaczyna konkurs.")
            onClicked: footer.start()
        }
        Node { visible: !footer.competition; node: footer.submit; Layout.fillWidth: true; Layout.maximumWidth: footer.width >= 700 ? 320 : 10000; Layout.preferredHeight: implicitHeight }
    }
    Shortcut { sequence: "Ctrl+Return"; onActivated: footer.start() }
}
