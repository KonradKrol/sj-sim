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
    property bool instantEnabled: false
    property bool instantVisible: false
    signal instantJump()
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
                Label { text: card.athlete.place && Number(ui.context.round || 1)>1 ? qsTr("Na belce · po %1. serii na %2. miejscu").arg(Number(ui.context.round)-1).arg(card.athlete.place) : qsTr("Na belce"); color: Theme.muted; font.pointSize: Theme.caption-1; font.weight: Font.DemiBold; Layout.fillWidth: true; elide: Text.ElideRight }
                Label { objectName: "jump3DNext"; text: card.athlete.name || ""; color: Theme.ink; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight; Layout.fillWidth: true; elide: Text.ElideRight }
            }
            // After the first round the place counts; the start number only orders the jumps.
            Rectangle {
                id: badge
                objectName: "jump3DNextBadge"
                readonly property bool ranked: !!card.athlete.place
                visible: ranked || !!card.athlete.number
                color: Theme.selection; radius: Theme.dp(6)
                implicitWidth: Math.max(implicitHeight,badgeText.implicitWidth+Theme.dp(16)); implicitHeight: badgeText.implicitHeight+Theme.dp(6)
                Accessible.role: Accessible.StaticText
                Accessible.name: ranked ? qsTr("%1. miejsce po poprzedniej serii").arg(card.athlete.place) : qsTr("Numer startowy %1").arg(card.athlete.number || "")
                Column {
                    id: badgeText
                    anchors.centerIn: parent
                    Label { visible: badge.ranked; anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("miejsce"); color: Theme.accent; font.pointSize: Theme.caption-2; font.weight: Font.DemiBold; Accessible.ignored: true }
                    Label { id: number; anchors.horizontalCenter: parent.horizontalCenter; text: badge.ranked ? card.athlete.place+"." : card.athlete.number || ""; color: Theme.accent; font.family: Theme.displayFamily; font.pointSize: Theme.heading; font.weight: Font.ExtraBold; Accessible.ignored: true }
                }
            }
        }
        Flow {
            width: parent.width; spacing: Theme.dp(16)
            visible: card.athlete.points!==undefined
            Fact { caption: qsTr("Nr startowy"); value: card.athlete.place && card.athlete.number ? String(card.athlete.number) : "" }
            Fact { caption: qsTr("Punkty"); value: card.athlete.points!==undefined ? card.points(card.athlete.points) : "" }
            Fact { caption: qsTr("Poprzedni skok"); value: card.athlete.distance ? card.points(card.athlete.distance)+" m" : "" }
            Fact { caption: qsTr("Do lidera"); value: card.gap }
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
            Step {
                objectName: "jump3DInstantJump"
                visible: card.instantVisible
                enabled: card.instantEnabled
                text: qsTr("Symuluj bez animacji")
                hint: qsTr("Oblicz wynik tego skoczka i przejdź dalej")
                onClicked: card.instantJump()
            }
        }
    }
}
