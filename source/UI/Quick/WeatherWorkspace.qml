import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Flickable {
    id: workspace
    ViewArrival { target: workspace; expressive: true; emphasis: arrivalHeading }
    objectName: "weatherWorkspace"
    property var node
    readonly property var backend: node.values.backend
    readonly property var values: backend.values
    property bool tuning: false
    property bool presetsExpanded: false
    readonly property string scenarioName: values.modified ? qsTr("Własne warunki") : values.preset>=0 ? backend.presets[values.preset] : qsTr("Wiatr na zeskoku")
    readonly property string variabilityText: values.staticWind ? qsTr("Wiatr nie zmienia się w czasie.") : values.variability<20 ? qsTr("Niewielkie wahania; kierunek zwykle pozostaje podobny.") : values.variability<60 ? qsTr("Warunki wyraźnie się zmieniają, czasem przez kilka kolejnych skoków.") : qsTr("Duże, szybkie zmiany; możliwe silne podmuchy i odwrócenia kierunku.")
    contentWidth: width
    // Taken over after the layout has settled: bound, it would be evaluated again inside itself.
    readonly property bool ready: !!values.ready
    onReadyChanged: fit()
    onHeightChanged: fit()
    function fit() {contentHeight=ready ? weatherContent.implicitHeight+2*editor.padding : height}
    Component.onCompleted: fit()
    boundsBehavior: Flickable.StopAtBounds
    flickableDirection: Flickable.VerticalFlick
    interactive: contentHeight>height
    ScrollBar.vertical: ScrollBar { policy: workspace.contentHeight>workspace.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
    clip: true
    Item {
        id: editor
        visible: workspace.values.ready
        implicitWidth: 0
        height: visible ? workspace.contentHeight : 0
        width: workspace.width
        property real padding: Theme.dp(10)
        ColumnLayout {
            id: weatherContent
            onImplicitHeightChanged: Qt.callLater(workspace.fit)
            x: editor.padding; y: editor.padding
            width: Math.max(0,editor.width-2*editor.padding)
            height: implicitHeight
            spacing: Theme.dp(12)
            RowLayout {
                Layout.fillWidth: true
                Label { id: arrivalHeading; text: qsTr("Warunki"); color: Theme.ink; font.family: Theme.displayFamily; font.pointSize: Theme.title; font.bold: true; Layout.fillWidth: true }
                Image { source: workspace.values.flag || ""; sourceSize.width: 60; sourceSize.height: 40; fillMode: Image.PreserveAspectFit; Layout.preferredWidth: Theme.dp(28); Layout.preferredHeight: Theme.dp(18); Accessible.ignored: true }
                Label { visible: workspace.width>Theme.dp(480); text: qsTr("%1 · HS%2").arg(workspace.values.hillName).arg(workspace.values.hs); color: Theme.muted; font.pointSize: Theme.caption; elide: Text.ElideRight; Layout.maximumWidth: Theme.dp(260) }
            }
            RowLayout {
                Layout.fillWidth: true; spacing: Theme.dp(10)
                SButton {
                    objectName: "weatherSuggest"
                    text: qsTr("Losuj warunki"); primary: true
                    Layout.fillWidth: true; Layout.minimumWidth: 0; Layout.maximumWidth: Theme.dp(360)
                    hint: qsTr("Wiatr i opady według skoczni i jej perków.")
                    onClicked: {workspace.forceActiveFocus();workspace.backend.suggest()}
                }
                SButton {
                    objectName: "weatherPresetsToggle"
                    text: workspace.presetsExpanded ? qsTr("Ukryj scenariusze") : qsTr("Scenariusze ▾")
                    quiet: true
                    onClicked: workspace.presetsExpanded=!workspace.presetsExpanded
                }
                Item { Layout.fillWidth: true }
            }
            Loader {
                active: workspace.presetsExpanded; visible: active
                Layout.fillWidth: true
                Layout.preferredHeight: status===Loader.Ready && item ? item.implicitHeight : 0
                sourceComponent: Component { WeatherPresetGrid { backend: workspace.backend } }
            }
            SButton {
                objectName: "weatherReroll"
                visible: workspace.presetsExpanded && workspace.values.preset>=0
                text: qsTr("Losuj wariant scenariusza"); quiet: true
                onClicked: {workspace.forceActiveFocus();workspace.backend.reroll()}
            }
            GridLayout {
                Layout.fillWidth: true; columns: width>=Theme.dp(1100)?2:1
                columnSpacing: Theme.dp(14); rowSpacing: Theme.dp(10)
                ColumnLayout {
                    Layout.fillWidth: true; Layout.minimumWidth: 0; Layout.preferredWidth: Theme.dp(760); Layout.alignment: Qt.AlignTop
                    spacing: Theme.dp(7)
                    WindSlopePreview {
                        id: windGraph
                        objectName: "weatherSlopePreview"
                        Layout.fillWidth: true
                        // The diagram always shows the editable starting field. Switching to
                        // an instantaneous gust when leaving the editor made every arrow jump.
                        samples: workspace.backend.basePreview
                        backend: workspace.backend
                        heading: workspace.scenarioName
                        onSelectedStationChanged: if(selectedStation>=0)workspace.tuning=false
                    }
                    Label { text: workspace.variabilityText; color: Theme.muted; font.pointSize: Theme.body; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                    SButton { objectName: "weatherTuningToggle"; text: workspace.tuning ? qsTr("Ukryj dostosowanie") : qsTr("Dostosuj wiatr"); enabled: workspace.values.ready; onClicked: {workspace.forceActiveFocus();if(!workspace.tuning)windGraph.selectedStation=-1;workspace.tuning=!workspace.tuning} }
                    Loader {
                        active: workspace.tuning; visible: active
                        Layout.fillWidth: true
                        Layout.preferredHeight: status===Loader.Ready && item ? item.implicitHeight : 0
                        sourceComponent: Component { WeatherTuning { backend: workspace.backend; viewportWidth: workspace.width } }
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                readonly property var gateLabel: ui.find("label_suggestedGate")
                readonly property var autoGate: ui.find("pushButton_autoGate")
                Label { text: parent.gateLabel ? parent.gateLabel.values.text || "" : ""; color: Theme.muted; font.pointSize: Theme.caption; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                SButton { text: qsTr("Zastosuj belkę"); quiet: true; visible: ui.context.suggestedGate>=0; enabled: !!parent.autoGate && ui.context.suggestedGate!==ui.context.startingGate; onClicked: {workspace.forceActiveFocus();ui.activate(parent.autoGate.values.id)} }
            }
            SButton {
                objectName: "weatherCustomReroll"; visible: workspace.values.modified
                text: qsTr("Losuj nowy układ"); quiet: true
                hint: qsTr("Zachowuje cztery ustawienia całej skoczni. Losuje nowe odcinki i podmuchy, zastępując ręczne zmiany miejsc.")
                onClicked: {workspace.forceActiveFocus();workspace.backend.reroll()}
            }
            Label { visible: !!text; text: workspace.backend.message; color: Theme.danger; font.pointSize: Theme.body; wrapMode: Text.WordWrap; Layout.fillWidth: true }
        }
    }
    EmptyState {
        visible: !workspace.values.ready
        width: workspace.width; height: visible ? workspace.height : 0
        title: qsTr("Nie wybrano skoczni")
        description: qsTr("Wybierz paczkę i skocznię w konfiguracji symulacji.")
        actionText: qsTr("Konfiguracja")
        onTriggered: ui.edit(ui.root.values.id,0)
    }
}
