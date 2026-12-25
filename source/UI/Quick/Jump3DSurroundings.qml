import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// Time of the day, season, surface and weather in the picture. Available at any moment.
ColumnLayout {
    id: part
    property var scene
    property var sceneries: []
    property bool brief: false       // before a competition: only the time of the day and the weather
    signal sceneryChosen(string id)
    readonly property var now: scene.environment
    readonly property var sceneryNames: ({dawn:qsTr("Świt"),morning:qsTr("Rano"),day:qsTr("Przed południem, około 10:30"),noon:qsTr("Południe"),early:qsTr("Wczesne popołudnie, około 14:00"),afternoon:qsTr("Późne popołudnie"),golden:qsTr("Przed zachodem słońca"),dusk:qsTr("Zmierzch"),night:qsTr("Noc, reflektory")})
    spacing: Theme.dp(8)
    component Caption: Label { color: Theme.ink; font.pointSize: Theme.caption; Layout.fillWidth: true; wrapMode: Text.WordWrap }
    readonly property int minute: now.clockMinute===undefined ? -1 : now.clockMinute
    Caption { text: qsTr("Pora dnia") }
    SChoice {
        objectName: "jump3DScenery"; Layout.fillWidth: true
        model: part.sceneries.map(function(id){return part.sceneryNames[id] || id}).concat([qsTr("Dokładna godzina")])
        currentIndex: part.minute>=0 ? part.sceneries.length : part.sceneries.indexOf(part.scene.scenery)
        Accessible.name: qsTr("Pora dnia")
        onActivated: function(index){
            if(index===part.sceneries.length)part.scene.setEnvironment("clockMinute",part.minute>=0 ? part.minute : 720)
            else if(part.brief)part.sceneryChosen(part.sceneries[index])
            else part.scene.scenery=part.sceneries[index]
        }
    }
    RowLayout {
        visible: part.minute>=0
        Layout.fillWidth: true
        Caption { text: qsTr("Czas lokalny") }
        SField {
            objectName: "jump3DClock"
            Layout.preferredWidth: Theme.dp(92)
            horizontalAlignment: TextInput.AlignHCenter
            inputMask: "99:99"
            Accessible.name: qsTr("Godzina na skoczni")
            function displayTime(){
                const m=Math.max(0,part.minute)
                return ("0"+Math.floor(m/60)).slice(-2)+":"+("0"+m%60).slice(-2)
            }
            text: displayTime()
            onEditingFinished: {
                const pieces=text.split(":")
                if(part.minute>=0 && acceptableInput && Number(pieces[0])<24 && Number(pieces[1])<60)
                    part.scene.setEnvironment("clockMinute",Number(pieces[0])*60+Number(pieces[1]))
                text=Qt.binding(displayTime)
            }
        }
    }
    // From calm days to extremes. "kind" is the number kept in the settings.
    readonly property var weathers: [
        {kind:0,name:qsTr("Pogodnie"),says:qsTr("Bezchmurne niebo. Za dnia słońce i ostre cienie.")},
        {kind:5,name:qsTr("Słońce i chmury"),says:qsTr("Cienie chmur suną po zeskoku.")},
        {kind:6,name:qsTr("Ciężkie chmury"),says:qsTr("Niskie, ciemne chmury i mało światła.")},
        {kind:4,name:qsTr("Mgła")},
        {kind:10,name:qsTr("Morze mgieł"),says:qsTr("Mgła leży w dolinie. Skoczek rusza ponad nią i ląduje w środku.")},
        {kind:1,name:qsTr("Lekki śnieg")},
        {kind:2,name:qsTr("Gęsty śnieg")},
        {kind:3,name:qsTr("Deszcz")},
        {kind:9,name:qsTr("Siarczysty mróz"),says:qsTr("W powietrzu lśnią kryształki lodu, w nocy nad reflektorami stoją słupy światła. Skocznia jest pokazana zimą.")},
        {kind:8,name:qsTr("Zawieja"),says:qsTr("Wiatr pędzi śnieg pasmami po zeskoku. Skocznia jest pokazana zimą.")},
        {kind:7,name:qsTr("Burza z piorunami"),says:part.scene.reducedMotion ? qsTr("Deszcz i grzmoty. Animacje są ograniczone, więc niebo rozjaśnia się powoli, bez błysków.") : qsTr("Deszcz, grzmoty i błyskawice. Obraz chwilami mocno błyska.")},
        {kind:11,name:qsTr("Ekstremalna śnieżyca"),says:qsTr("Śnieg pędzi poziomo i zasłania skocznię. Skocznia jest pokazana zimą.")},
        {kind:12,name:qsTr("Ekstremalna ulewa"),says:qsTr("Ściana deszczu i krople na obiektywie kamery.")},
        {kind:13,name:qsTr("Upał"),says:qsTr("Powietrze drży nad wyschniętą trawą. Skocznia jest pokazana latem.")}
    ]
    readonly property int weatherPlace: weathers.findIndex(function(w){return w.kind===part.now.weather})
    Caption { text: part.brief ? qsTr("Niebo i opady") : qsTr("Pogoda") }
    SChoice {
        objectName: "jump3DWeather"; Layout.fillWidth: true
        model: part.weathers.map(function(w){return w.name})
        currentIndex: part.weatherPlace
        Accessible.name: qsTr("Pogoda")
        onActivated: function(index){part.scene.setEnvironment("weather",part.weathers[index].kind)}
    }
    Label {
        objectName: "jump3DWeatherNote"; visible: text.length>0
        text: part.weatherPlace>=0 && part.weathers[part.weatherPlace].says || ""
        color: Theme.muted; font.pointSize: Theme.caption; Layout.fillWidth: true; wrapMode: Text.WordWrap
    }
    // Over every weather, also the one of the calendar.
    Caption { visible: !part.brief; text: qsTr("Do każdej pogody"); font.weight: Font.DemiBold; Layout.topMargin: Theme.dp(4) }
    Jump3DSlider { visible: !part.brief; controlName: "jump3DGale"; Layout.fillWidth: true; caption: qsTr("Wichura wokół skoczni"); unit: "%"; step: 5; value: part.now.gale || 0; lowLabel: qsTr("bez dodatku"); highLabel: qsTr("drzewa się gną, śnieg leci poziomo"); onCommitted: part.scene.setEnvironment("gale",value) }
    Jump3DSlider { visible: !part.brief; controlName: "jump3DFog"; Layout.fillWidth: true; caption: qsTr("Dodatkowa mgła"); unit: "%"; step: 5; value: part.now.fog || 0; lowLabel: qsTr("bez dodatku"); highLabel: qsTr("ledwie widać dolinę"); onCommitted: part.scene.setEnvironment("fog",value) }
    Label { text: qsTr("Tylko obraz i dźwięk: wiatr w konkursie i wyniki się nie zmieniają."); color: Theme.muted; font.pointSize: Theme.caption; Layout.fillWidth: true; wrapMode: Text.WordWrap }
    SCheck { objectName: "jump3DByDate"; visible: !part.brief && part.now.dated===true; text: qsTr("Pogoda i śnieg według daty i położenia"); checked: part.now.byDate===true; Layout.fillWidth: true; onClicked: part.scene.setEnvironment("byDate",checked) }
    Caption { visible: !part.brief; text: qsTr("Pora roku") }
    SChoice { visible: !part.brief
        objectName: "jump3DSeason"; Layout.fillWidth: true
        model: [qsTr("Zima"),qsTr("Wiosna"),qsTr("Lato"),qsTr("Jesień")]
        currentIndex: part.now.season || 0
        Accessible.name: qsTr("Pora roku")
        onActivated: function(index){part.scene.setEnvironment("season",index)}
    }
    Caption { visible: !part.brief; text: qsTr("Nawierzchnia skoczni") }
    SChoice { visible: !part.brief
        objectName: "jump3DSurface"; Layout.fillWidth: true
        model: [qsTr("Śnieg"),qsTr("Igelit")]
        currentIndex: part.now.plastic ? 1 : 0
        Accessible.name: qsTr("Nawierzchnia skoczni")
        onActivated: function(index){part.scene.setEnvironment("plastic",index===1)}
    }
    Jump3DSlider { visible: !part.brief; controlName: "jump3DSnow"; Layout.fillWidth: true; caption: qsTr("Śnieg dookoła skoczni"); unit: "%"; step: 5; value: part.now.snow || 0; onCommitted: part.scene.setEnvironment("snow",value) }
    Label { visible: !part.brief; text: qsTr("Zmienia tylko obraz. Wiatr i wyniki pozostają bez zmian."); color: Theme.muted; font.pointSize: Theme.caption; Layout.fillWidth: true; wrapMode: Text.WordWrap }
    // The open data of the maps asks to be named wherever it is shown.
    Label {
        objectName: "jump3DMapCredit"; visible: !part.brief && part.now.mapped === true; Layout.topMargin: Theme.dp(4)
        text: qsTr("Teren, lasy, drogi i domy wokół tej skoczni pochodzą z prawdziwych map: © współtwórcy OpenStreetMap.")
              + (part.now.scan && part.now.photo === part.now.scan
                 ? " " + qsTr("Ukształtowanie terenu i zdjęcia lotnicze przy skoczni: %1.").arg(part.now.scan)
                 : part.now.scan ? " " + qsTr("Ukształtowanie terenu przy skoczni: %1 (skanowanie laserowe).").arg(part.now.scan) : "")
        color: Theme.muted; font.pointSize: Theme.caption; Layout.fillWidth: true; wrapMode: Text.WordWrap
    }
}
