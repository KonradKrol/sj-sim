import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// How the competition goes on while it is watched in 3D.
ColumnLayout {
    id: part
    readonly property var waits: [1,3,5,10,15,30]
    readonly property var gateSetting: ui.find("checkBox_automaticRaceGate")
    readonly property var weatherNode: ui.find("pushButton_windsGeneratorSettings")
    property var scene: null
    spacing: Theme.dp(8)
    SCheck { objectName: "jump3DAutomatic"; text: qsTr("Oddawaj skoki automatycznie"); checked: !!ui.context.automaticPlayback; enabled: !ui.context.complete && !ui.context.roundComplete; Layout.fillWidth: true; onClicked: {ui.setAutomaticPlayback(checked);if(part.scene && part.scene.role>0)part.scene.roleAutomatic=checked} }
    Label { text: qsTr("Przerwa między skokami"); visible: !!ui.context.automaticPlayback; color: Theme.ink; font.pointSize: Theme.caption; Layout.fillWidth: true; wrapMode: Text.WordWrap }
    SChoice {
        objectName: "jump3DWaitSeconds"; Layout.fillWidth: true
        visible: !!ui.context.automaticPlayback
        model: part.waits.map(function(value){return qsTr("%1 s").arg(value)})
        displayText: qsTr("%1 s").arg(ui.context.liveWaitSeconds || 5)
        currentIndex: part.waits.indexOf(Number(ui.context.liveWaitSeconds || 5))
        Accessible.name: qsTr("Przerwa między skokami")
        onActivated: function(index){ui.setLivePreference("waitSeconds",part.waits[index])}
    }
    SCheck { objectName: "jump3DAutomaticGate"; visible: !!part.gateSetting; text: qsTr("Dobieraj belkę automatycznie"); checked: !!part.gateSetting && !!part.gateSetting.values.value; Layout.fillWidth: true; onClicked: ui.activate(part.gateSetting.values.id) }
    SButton { objectName: "jump3DWindSettings"; visible: !!part.weatherNode; enabled: !!part.weatherNode && part.weatherNode.values.enabled; text: qsTr("Wiatr i opady w konkursie…"); dense: true; font.pointSize: Theme.caption; Layout.fillWidth: true; onClicked: ui.activate(part.weatherNode.values.id) }
}
