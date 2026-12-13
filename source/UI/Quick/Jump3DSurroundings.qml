import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// Time of the day, season, surface and weather in the picture. Available at any moment.
ColumnLayout {
    id: part
    property var scene
    property var sceneries: []
    readonly property var now: scene.environment
    readonly property var sceneryNames: ({night:qsTr("Noc, reflektory"),dusk:qsTr("Zmierzch"),golden:qsTr("Przed zachodem słońca"),day:qsTr("Dzień")})
    spacing: Theme.dp(8)
    component Caption: Label { color: Theme.ink; font.pointSize: Theme.caption; Layout.fillWidth: true; wrapMode: Text.WordWrap }
    Caption { text: qsTr("Pora dnia") }
    SChoice {
        objectName: "jump3DScenery"; Layout.fillWidth: true
        model: part.sceneries.map(function(id){return part.sceneryNames[id] || id})
        currentIndex: part.sceneries.indexOf(part.scene.scenery)
        Accessible.name: qsTr("Pora dnia")
        onActivated: function(index){part.scene.scenery=part.sceneries[index]}
    }
    Caption { text: qsTr("Pogoda") }
    SChoice {
        objectName: "jump3DWeather"; Layout.fillWidth: true
        model: [qsTr("Bez opadów"),qsTr("Lekki śnieg"),qsTr("Gęsty śnieg"),qsTr("Deszcz"),qsTr("Mgła")]
        currentIndex: part.now.weather
        Accessible.name: qsTr("Pogoda")
        onActivated: function(index){part.scene.setEnvironment("weather",index)}
    }
    SCheck { objectName: "jump3DByDate"; visible: part.now.dated; text: qsTr("Pora roku i śnieg według daty konkursu"); checked: part.now.byDate; Layout.fillWidth: true; onClicked: part.scene.setEnvironment("byDate",checked) }
    Caption { text: qsTr("Pora roku") }
    SChoice {
        objectName: "jump3DSeason"; Layout.fillWidth: true
        model: [qsTr("Zima"),qsTr("Wiosna"),qsTr("Lato"),qsTr("Jesień")]
        currentIndex: part.now.season
        Accessible.name: qsTr("Pora roku")
        onActivated: function(index){part.scene.setEnvironment("season",index)}
    }
    Caption { text: qsTr("Nawierzchnia skoczni") }
    SChoice {
        objectName: "jump3DSurface"; Layout.fillWidth: true
        model: [qsTr("Śnieg"),qsTr("Igelit")]
        currentIndex: part.now.plastic ? 1 : 0
        Accessible.name: qsTr("Nawierzchnia skoczni")
        onActivated: function(index){part.scene.setEnvironment("plastic",index===1)}
    }
    Jump3DSlider { controlName: "jump3DSnow"; Layout.fillWidth: true; caption: qsTr("Śnieg dookoła skoczni"); unit: "%"; step: 5; value: part.now.snow; onCommitted: part.scene.setEnvironment("snow",value) }
    Label { text: qsTr("Zmienia tylko obraz. Wiatr i wyniki pozostają bez zmian."); color: Theme.muted; font.pointSize: Theme.caption; Layout.fillWidth: true; wrapMode: Text.WordWrap }
}
