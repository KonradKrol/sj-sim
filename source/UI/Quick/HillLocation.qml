import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// Where the hill really stands: the take-off edge on the map, the direction of the jump, its height
// above the sea and the side of the judges' tower.
ColumnLayout {
    id: place
    objectName: "hillLocation"
    property var backend
    readonly property var profile: backend.profile
    readonly property var location: profile.location || ({})
    readonly property bool known: location.latitude !== undefined && location.longitude !== undefined
    property bool invalid: false
    spacing: Theme.dp(6)

    function coordinatesText() {
        return known ? Number(location.latitude).toFixed(5)+", "+Number(location.longitude).toFixed(5) : ""
    }
    // Accepts "49.27935, 19.96383", "49,27935 19,96383" and "49.27935° N, 19.96383° E".
    function parse(text) {
        var t=text.replace(/°/g," ").trim()
        var m=/^([+-]?\d+(?:[.,]\d+)?)\s*([NS])?\s*[,; ]\s*([+-]?\d+(?:[.,]\d+)?)\s*([EW])?$/i.exec(t)
        if(!m)return null
        var latitude=Number(m[1].replace(",",".")),longitude=Number(m[3].replace(",","."))
        if(m[2] && m[2].toUpperCase()==="S")latitude=-latitude
        if(m[4] && m[4].toUpperCase()==="W")longitude=-longitude
        if(!isFinite(latitude) || !isFinite(longitude) || Math.abs(latitude)>90 || Math.abs(longitude)>180)return null
        return {latitude:Math.round(latitude*1e6)/1e6,longitude:Math.round(longitude*1e6)/1e6}
    }
    function update(key,value) {
        var next={}
        for(var k in location)next[k]=location[k]
        if(value===undefined)delete next[key]
        else next[key]=value
        backend.setLocation(next)
    }
    function commitCoordinates(text) {
        if(text.trim().length===0){invalid=false;if(known)backend.setLocation({});return}
        var point=parse(text)
        if(!point){invalid=true;return}
        invalid=false
        var next={}
        for(var k in location)next[k]=location[k]
        next.latitude=point.latitude;next.longitude=point.longitude
        backend.setLocation(next)
        coordinates.text=Qt.binding(coordinatesText)
    }

    RowLayout {
        Layout.fillWidth: true
        Label { text: qsTr("Położenie"); color: Theme.ink; font.family: Theme.displayFamily; font.pointSize: Theme.heading; font.bold: true }
        Label { text: place.known ? "" : qsTr("nieustawione"); color: Theme.muted; font.pointSize: Theme.caption }
        Item { Layout.fillWidth: true }
        HelpDot { explanation: qsTr("Gdzie naprawdę stoi skocznia. Z tych danych przygotowuje się prawdziwy teren, lasy i zabudowę wokół skoczni w widoku 3D.") }
    }
    ColumnLayout {
        Layout.fillWidth: true
        spacing: Theme.dp(3)
        RowLayout {
            Layout.fillWidth: true
            Label { text: qsTr("Współrzędne progu"); color: Theme.muted; font.pointSize: Theme.caption; Layout.fillWidth: true; wrapMode: Text.WordWrap }
            HelpDot { explanation: qsTr("Szerokość i długość geograficzna krawędzi progu, w stopniach. Możesz je skopiować z mapy, np. prawym przyciskiem myszy w Mapach Google. Usuń tekst, aby wyczyścić położenie.") }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(8)
            SField {
                id: coordinates
                objectName: "hillCoordinates"
                Layout.fillWidth: true
                font.family: Theme.mono
                text: place.coordinatesText()
                placeholderText: qsTr("np. 49.27935, 19.96383")
                Accessible.name: qsTr("Współrzędne progu")
                onTextEdited: place.invalid=false
                onEditingFinished: place.commitCoordinates(text)
            }
            SButton {
                objectName: "hillShowOnMap"
                text: qsTr("Pokaż na mapie")
                quiet: true
                enabled: place.known
                onClicked: {
                    var lat=Number(place.location.latitude).toFixed(5),lon=Number(place.location.longitude).toFixed(5)
                    Qt.openUrlExternally("https://www.openstreetmap.org/?mlat="+lat+"&mlon="+lon+"#map=17/"+lat+"/"+lon)
                }
            }
        }
        Label {
            visible: place.invalid
            text: qsTr("Wpisz dwie liczby oddzielone przecinkiem, np. 49.27935, 19.96383.")
            color: Theme.danger; font.pointSize: Theme.caption
            Layout.fillWidth: true; wrapMode: Text.WordWrap
        }
    }
    GridLayout {
        Layout.fillWidth: true
        columns: width>Theme.dp(520)?3:2; columnSpacing: Theme.dp(10); rowSpacing: Theme.dp(6)
        enabled: place.known
        opacity: enabled ? 1 : 0.55
        ColumnLayout {
            Layout.fillWidth: true; Layout.minimumWidth: 0
            spacing: Theme.dp(3)
            RowLayout {
                Layout.fillWidth: true
                Label { text: qsTr("Kierunek skoku · °"); color: Theme.muted; font.pointSize: Theme.caption; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                HelpDot { explanation: qsTr("W którą stronę świata leci skoczek, w stopniach od północy zgodnie z ruchem wskazówek zegara: 0° to północ, 90° wschód, 180° południe, 270° zachód.") }
            }
            NumberField {
                Layout.fillWidth: true
                direct: false; label: qsTr("Kierunek skoku")
                recordKey: place.profile.id || ""
                fields: ({value:Number(place.location.direction || 0),mixed:place.location.direction===undefined,placeholder:qsTr("nieznany"),minimum:0,maximum:359,step:1,decimals:0,suffix:"°",name:"hill-direction"})
                onCommitted: function(value){place.update("direction",value)}
            }
        }
        ColumnLayout {
            Layout.fillWidth: true; Layout.minimumWidth: 0
            spacing: Theme.dp(3)
            RowLayout {
                Layout.fillWidth: true
                Label { text: qsTr("Wysokość progu · m n.p.m."); color: Theme.muted; font.pointSize: Theme.caption; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                HelpDot { explanation: qsTr("Na jakiej wysokości nad poziomem morza leży krawędź progu.") }
            }
            NumberField {
                Layout.fillWidth: true
                direct: false; label: qsTr("Wysokość progu")
                recordKey: place.profile.id || ""
                fields: ({value:Number(place.location.altitude || 0),mixed:place.location.altitude===undefined,placeholder:qsTr("nieznana"),minimum:-500,maximum:9000,step:1,decimals:0,name:"hill-altitude"})
                onCommitted: function(value){place.update("altitude",value)}
            }
        }
        ColumnLayout {
            Layout.fillWidth: true; Layout.minimumWidth: 0
            spacing: Theme.dp(3)
            RowLayout {
                Layout.fillWidth: true
                Label { text: qsTr("Wieża sędziowska"); color: Theme.muted; font.pointSize: Theme.caption; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                HelpDot { explanation: qsTr("Po której stronie zeskoku stoi wieża sędziowska, patrząc ze szczytu rozbiegu w dół skoczni.") }
            }
            SChoice {
                objectName: "hillJudgesSide"
                Layout.fillWidth: true
                model: [qsTr("Nieznana"),qsTr("Po lewej"),qsTr("Po prawej")]
                Accessible.name: qsTr("Wieża sędziowska")
                currentIndex: place.location.judges==="left" ? 1 : place.location.judges==="right" ? 2 : 0
                onActivated: function(index){place.update("judges",index===1?"left":index===2?"right":undefined)}
            }
        }
    }
}
