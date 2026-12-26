import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

GridLayout {
    id: controls
    property var values: ({})
    property bool compact: width < Theme.dp(360)
    signal edited(string key, var value)
    signal previewed(string key, var value)
    columns: compact ? 1 : 2
    columnSpacing: Theme.dp(18)
    rowSpacing: Theme.dp(9)

    Repeater {
        model: [
            ["skis", qsTr("Ułożenie nart"), qsTr("Głębokie V"), qsTr("Równoległe / H")],
            ["spread", qsTr("Rozstaw nart"), qsTr("Wąski"), qsTr("Szeroki")],
            ["lean", qsTr("Pochylenie"), qsTr("Wyprostowany"), qsTr("Płasko nad nartami")],
            ["flightHeight", qsTr("Wysokość lotu"), qsTr("Nisko"), qsTr("Wysoko")],
            ["stability", qsTr("Stabilność lotu"), qsTr("Chwiejny"), qsTr("Spokojny")],
            ["asymmetry", qsTr("Asymetria lotu"), qsTr("W lewo"), qsTr("W prawo")],
            ["entrySpeed", qsTr("Wejście w lot"), qsTr("Wolne"), qsTr("Szybkie")],
            ["skiAsymmetry", qsTr("Asymetria nart"), qsTr("Lewa szerzej"), qsTr("Prawa szerzej")],
            ["armHeight", qsTr("Pozycja rąk"), qsTr("Niżej"), qsTr("Za plecami")],
            ["height", qsTr("Wzrost"), "", ""]
        ]
        delegate: Jump3DSlider {
            required property var modelData
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.preferredWidth: Theme.dp(175)
            caption: modelData[1]
            lowLabel: modelData[2]
            highLabel: modelData[3]
            centred: modelData[0] !== "height"
            minimum: centred ? -6 : 150
            maximum: centred ? 6 : 205
            unit: centred ? "" : " cm"
            value: controls.values[modelData[0]] === undefined ? (centred ? 0 : 177) : controls.values[modelData[0]]
            commitOnRelease: true
            onCommitted: function(value) { controls.edited(modelData[0],value) }
            onPreviewed: function(value) { controls.previewed(modelData[0],value) }
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Noga z przodu w telemarku"); color: Theme.ink; font.pointSize: Theme.caption; wrapMode: Text.WordWrap; Layout.fillWidth: true }
        SChoice {
            Layout.fillWidth: true
            model: [qsTr("Lewa"),qsTr("Prawa")]
            currentIndex: controls.values.rightFoot ? 1 : 0
            Accessible.name: qsTr("Noga z przodu w telemarku")
            onActivated: function(index) { controls.edited("rightFoot",index===1) }
        }
    }
}
