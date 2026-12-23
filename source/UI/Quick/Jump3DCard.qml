import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// Result of the jump, unfolding as the coverage goes on. The same values, colours and
// wording as in RaceLastJump, arranged for reading from a distance over the picture.
Pane {
    id: card
    objectName: "jump3DCard"
    property var summary: ({})
    property bool trial: false
    property var mark: ({})   // the longest jump of the competition
    readonly property bool marked: !trial && !out && !!mark.name && mark.name===summary.name
    function decimal(value){return Number(value).toLocaleString(Qt.locale(Theme.localeName),'f',1)}
    readonly property var visibility: summary.visibility || ({})
    readonly property int placeBefore: trial ? 0 : Number(summary.placeBefore || 0) // after the rounds before, of the team in a team event
    readonly property string beforeText: (summary.teamBefore ? qsTr("miejsce drużyny") : qsTr("miejsce"))+"\n"+qsTr("po %1. serii").arg(summary.roundBefore || 1)
    readonly property bool out: !!summary.dsq || !!summary.dns
    function shows(key){return visibility[key]!==false && summary[key]!==undefined && summary[key]!==""}
    function signedColor(value){return value>0 ? Theme.success : value<0 ? Theme.danger : Theme.ink}
    function signedText(text,value){var shown=text || "—";if(value===0 && parseFloat(shown)===0)shown=shown.replace(/^[-−]/,"");return (value>0 ? "+" : "")+shown}
    readonly property color landingColor: summary.landingType===0 ? (Theme.dark ? "#a9c4df" : "#466781") : summary.landingType===1 ? (Theme.dark ? "#f1d478" : "#795900") : summary.landingType===2 ? (Theme.dark ? "#ffba78" : "#994700") : summary.landingType===3 ? Theme.danger : Theme.ink
    component Fact: Row {
        property string caption
        property string value
        property color valueColor: Theme.ink
        spacing: Theme.dp(6)
        Accessible.role: Accessible.StaticText
        Accessible.name: caption+": "+value
        Label { text: parent.caption; color: Theme.muted; font.pointSize: Theme.caption; anchors.baseline: factValue.baseline; Accessible.ignored: true }
        Label { id: factValue; text: parent.value; color: parent.valueColor; font.family: Theme.mono; font.pointSize: Theme.caption; Accessible.ignored: true }
    }
    padding: Theme.dp(14)
    implicitHeight: content.implicitHeight+topPadding+bottomPadding
    background: Rectangle {
        color: Theme.surface; radius: Theme.radius
        Rectangle { x: Theme.dp(14); width: Theme.dp(34); height: Theme.dp(4); color: card.trial ? Theme.accent : Theme.signal }
    }
    contentItem: Column {
        id: content
        spacing: Theme.dp(6)
        // Television marks a special jump with a tag above the name.
        Row {
            objectName: "jump3DMark"
            spacing: Theme.dp(6)
            visible: card.marked
            component Tag: Rectangle {
                property alias text: tagText.text
                radius: Theme.dp(3); color: Theme.signal
                implicitWidth: tagText.implicitWidth+Theme.dp(12); implicitHeight: tagText.implicitHeight+Theme.dp(4)
                Label { id: tagText; anchors.centerIn: parent; color: Theme.stadium; font.pointSize: Theme.caption-1; font.weight: Font.Bold; font.capitalization: Font.AllUppercase }
            }
            Tag { visible: !!card.mark.longest; text: qsTr("Najdłuższy skok konkursu") }
        }
        RowLayout {
            width: parent.width; spacing: Theme.dp(10)
            Image { source: card.summary.flag || ""; visible: source.toString().length>0; Layout.preferredWidth: Theme.dp(28); Layout.preferredHeight: Theme.dp(20); sourceSize.width: 56; sourceSize.height: 40; fillMode: Image.PreserveAspectFit; Accessible.ignored: true }
            ColumnLayout {
                Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 0
                Label { visible: card.trial; text: qsTr("Skok próbny"); color: Theme.accent; font.pointSize: Theme.caption-1; font.weight: Font.DemiBold; Layout.fillWidth: true }
                Label { objectName: "jump3DName"; text: card.summary.name || "—"; color: Theme.ink; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight; Layout.fillWidth: true; Layout.minimumWidth: 0; wrapMode: Text.WordWrap }
            }
            Rectangle {
                objectName: "jump3DQualified"
                visible: !card.trial && !card.out && card.summary.qualified===true
                implicitWidth: qualifiedLabel.implicitWidth+Theme.dp(14)
                implicitHeight: qualifiedLabel.implicitHeight+Theme.dp(6)
                color: Theme.selection
                border.color: Theme.accent
                radius: Theme.dp(6)
                Accessible.role: Accessible.StaticText
                Accessible.name: card.summary.roundQualified ? qsTr("Awans do następnej serii") : qsTr("Awans do konkursu")
                Label {
                    id: qualifiedLabel
                    anchors.centerIn: parent
                    text: "Q"
                    font.family: Theme.mono
                    font.weight: Font.Bold
                    color: Theme.ink
                    Accessible.ignored: true
                }
            }
            Rectangle {
                objectName: "jump3DRank"
                readonly property bool known: card.shows("position") && card.summary.positionNumber>0 && card.shows("points")
                // Until the result is known, the place after the rounds before.
                readonly property bool before: !known && !card.out && card.placeBefore>0
                color: before ? "transparent" : Theme.selection; radius: Theme.dp(6)
                border.width: before ? 1 : 0; border.color: Theme.divider
                opacity: known || before ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: Theme.motion*2 } }
                visible: opacity>0
                implicitWidth: rank.implicitWidth+Theme.dp(16); implicitHeight: rank.implicitHeight+Theme.dp(6)
                Row {
                    id: rank
                    anchors.centerIn: parent; spacing: Theme.dp(6)
                    Label { objectName: "jump3DPosition"; text: rank.parent.before ? card.placeBefore+"." : card.summary.positionNumber>0 ? card.summary.positionNumber+"." : ""; color: rank.parent.before ? Theme.ink : Theme.accent; font.family: Theme.displayFamily; font.pointSize: Theme.heading; font.weight: Font.ExtraBold }
                    Label { objectName: "jump3DPositionNote"; text: rank.parent.before ? card.beforeText : qsTr("miejsce"); color: Theme.ink; font.pointSize: Theme.caption; anchors.verticalCenter: parent.verticalCenter }
                }
            }
        }
        Jump3DReveal {
            width: parent.width; shown: card.shows("distance")
            RowLayout {
                width: parent.width; spacing: Theme.dp(12)
                Label { objectName: "jump3DDistance"; text: card.summary.distance || ""; color: card.out ? Theme.danger : Theme.ink; font.family: Theme.displayFamily; font.pointSize: Theme.title*1.15; font.weight: Font.ExtraBold }
                Label { visible: card.shows("landing"); text: card.summary.landing || ""; color: card.landingColor; font.pointSize: Theme.body; Layout.fillWidth: true; Layout.minimumWidth: 0; wrapMode: Text.WordWrap }
                Label {
                    objectName: "jump3DPoints"
                    opacity: card.shows("points") ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: Theme.motion*2 } }
                    text: card.summary.points || ""; color: Theme.accent; font.family: Theme.displayFamily; font.pointSize: Theme.heading; font.weight: Font.Bold
                }
            }
        }
        Jump3DReveal {
            width: parent.width; shown: card.shows("distance") && card.shows("judges") && !card.out
            RowLayout {
                width: parent.width; spacing: Theme.dp(10)
                JudgeMarks { objectName: "jump3DJudges"; judges: card.summary.judges || [] }
                Label { text: card.shows("judgesPoints") ? card.summary.judgesPoints : ""; color: Theme.muted; font.family: Theme.mono; font.pointSize: Theme.caption; Layout.fillWidth: true; horizontalAlignment: Text.AlignRight }
            }
        }
        Flow {
            width: parent.width; spacing: Theme.dp(16)
            visible: !card.out
            Fact { caption: qsTr("Belka"); value: card.summary.gate || "—" }
            Fact { objectName: "jump3DWind"; visible: card.shows("wind"); caption: qsTr("Wiatr"); value: card.signedText(card.summary.wind,card.summary.windValue); valueColor: card.signedColor(card.summary.windValue) }
            Fact { visible: card.shows("compensation"); caption: qsTr("Rekomp."); value: card.signedText(card.summary.compensation,card.summary.compensationValue); valueColor: card.signedColor(card.summary.compensationValue) }
        }
        Jump3DReveal {
            width: parent.width; shown: card.shows("points") && (card.shows("totalPoints") || leader.text.length>0 || card.placeBefore>0)
            Flow {
                width: parent.width; spacing: Theme.dp(16)
                Fact { visible: card.shows("totalPoints"); caption: qsTr("Suma"); value: card.summary.totalPoints || "—" }
                Fact { objectName: "jump3DPlaceBefore"; visible: card.placeBefore>0; caption: qsTr("Po %1. serii").arg(card.summary.roundBefore || 1); value: qsTr("%1. miejsce").arg(card.placeBefore) }
                Label {
                    id: leader
                    text: card.visibility.leaderGap!==false && card.summary.leaderGap!==undefined ? card.summary.leaderGap>0 ? qsTr("Do lidera: %1 pkt").arg(Number(card.summary.leaderGap).toLocaleString(Qt.locale(Theme.localeName),'f',1)) : qsTr("Lider") : ""
                    color: Theme.muted; font.pointSize: Theme.caption
                }
            }
        }
    }
}
