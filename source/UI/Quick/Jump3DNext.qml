import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// The athlete on the beam and the decisions of the jury before the jump.
Pane {
    id: card
    objectName: "jump3DNextCard"
    property var athlete: ({})
    property string gap           // points behind the leader
    readonly property var gateNode: ui.find("spinBox_actualGate")
    readonly property var waitNode: ui.find("pushButton_generateNewWinds")
    readonly property var coachNode: ui.find("pushButton_coachGate")
    readonly property bool gateEditable: !!gateNode && gateNode.values.enabled
    signal changed()
    function setGate(value) {
        if(!gateEditable || value<gateNode.values.minimum || value>gateNode.values.maximum)return
        ui.edit(gateNode.values.id,value);ui.refresh();changed()
    }
    function points(value) {return Number(value).toLocaleString(Qt.locale(Theme.localeName),'f',1)}
    padding: Theme.dp(14)
    implicitHeight: content.implicitHeight+topPadding+bottomPadding
    background: Rectangle {
        color: Theme.surface; radius: Theme.radius
        Rectangle { x: Theme.dp(14); width: Theme.dp(34); height: Theme.dp(4); color: Theme.signal }
    }
    component Fact: Row {
        property string caption
        property string value
        spacing: Theme.dp(6)
        visible: value.length>0
        Accessible.role: Accessible.StaticText; Accessible.name: caption+": "+value
        Label { text: parent.caption; color: Theme.muted; font.pointSize: Theme.caption; anchors.baseline: factValue.baseline; Accessible.ignored: true }
        Label { id: factValue; text: parent.value; color: Theme.ink; font.family: Theme.mono; font.pointSize: Theme.caption; font.weight: Font.DemiBold; Accessible.ignored: true }
    }
    component Step: SToolButton { focusPolicy: Qt.TabFocus; implicitHeight: Math.max(Theme.dp(34),Theme.bodyMetrics.height+Theme.dp(8)) }
    contentItem: Column {
        id: content
        spacing: Theme.dp(8)
        RowLayout {
            width: parent.width; spacing: Theme.dp(10)
            Image { source: card.athlete.flag || ""; visible: source.toString().length>0; Layout.preferredWidth: Theme.dp(28); Layout.preferredHeight: Theme.dp(20); sourceSize.width: 56; sourceSize.height: 40; fillMode: Image.PreserveAspectFit; Accessible.ignored: true }
            ColumnLayout {
                Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 0
                Label { text: qsTr("Na belce"); color: Theme.muted; font.pointSize: Theme.caption-1; font.weight: Font.DemiBold }
                Label { objectName: "jump3DNext"; text: card.athlete.name || ""; color: Theme.ink; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight; Layout.fillWidth: true; elide: Text.ElideRight }
            }
            Rectangle {
                visible: !!card.athlete.number
                color: Theme.selection; radius: Theme.dp(6)
                implicitWidth: Math.max(implicitHeight,number.implicitWidth+Theme.dp(16)); implicitHeight: number.implicitHeight+Theme.dp(6)
                Accessible.role: Accessible.StaticText; Accessible.name: qsTr("Numer startowy %1").arg(card.athlete.number || "")
                Label { id: number; anchors.centerIn: parent; text: card.athlete.number || ""; color: Theme.accent; font.family: Theme.displayFamily; font.pointSize: Theme.heading; font.weight: Font.ExtraBold; Accessible.ignored: true }
            }
        }
        Flow {
            width: parent.width; spacing: Theme.dp(16)
            visible: card.athlete.points!==undefined
            Fact { caption: qsTr("Miejsce"); value: card.athlete.place ? card.athlete.place+"." : "" }
            Fact { caption: qsTr("Punkty"); value: card.athlete.points!==undefined ? card.points(card.athlete.points) : "" }
            Fact { caption: qsTr("Poprzedni skok"); value: card.athlete.distance ? card.points(card.athlete.distance)+" m" : "" }
            Fact { caption: qsTr("Do lidera"); value: card.gap }
        }
        Label {
            objectName: "jump3DFollowing"
            width: parent.width; elide: Text.ElideRight
            visible: !!card.athlete.following && card.athlete.following.length>0
            text: visible ? qsTr("Następni: %1").arg(card.athlete.following.join(" · ")) : ""
            color: Theme.muted; font.pointSize: Theme.caption
        }
        Rectangle { width: parent.width; height: 1; color: Theme.divider }
        RowLayout {
            width: parent.width; spacing: Theme.dp(6)
            Label { text: qsTr("Belka"); color: Theme.muted; font.pointSize: Theme.caption }
            Step { objectName: "jump3DGateDown"; text: "−"; Accessible.name: qsTr("Niższa belka"); autoRepeat: true; enabled: card.gateEditable && card.gateNode.values.value>card.gateNode.values.minimum; onClicked: card.setGate(card.gateNode.values.value-1) }
            Label { objectName: "jump3DGateValue"; text: card.gateNode ? card.gateNode.values.value : "—"; color: Theme.ink; font.family: Theme.mono; font.bold: true; font.pointSize: Theme.section; horizontalAlignment: Text.AlignHCenter; Layout.minimumWidth: Theme.dp(30) }
            Step { objectName: "jump3DGateUp"; text: "+"; Accessible.name: qsTr("Wyższa belka"); autoRepeat: true; enabled: card.gateEditable && card.gateNode.values.value<card.gateNode.values.maximum; onClicked: card.setGate(card.gateNode.values.value+1) }
            Step { objectName: "jump3DGateSuggest"; text: qsTr("Dobierz"); hint: qsTr("Dobierz belkę do warunków."); enabled: card.gateEditable; onClicked: {ui.suggestRaceGate(false);card.changed()} }
            Item { Layout.fillWidth: true }
        }
        Flow {
            width: parent.width; spacing: Theme.dp(6)
            Step {
                objectName: "jump3DCoachGate"; text: qsTr("Trener: belka −1")
                hint: qsTr("Obniż belkę o 1 na życzenie trenera")
                checked: Number(ui.context.coachReduction)>0
                enabled: !!card.coachNode && card.coachNode.values.enabled && !!ui.context.canLowerCoachGate
                onClicked: {ui.lowerCoachGate();card.changed()}
            }
            Step { objectName: "jump3DWait"; text: qsTr("Czekaj 30 s"); hint: qsTr("Zawodnik czeka na belce na lepszy wiatr."); enabled: !!card.waitNode && card.waitNode.values.enabled; onClicked: {ui.activate(card.waitNode.values.id);ui.refresh();card.changed()} }
        }
    }
}
