import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

GridLayout {
    id: parameters
    property var certificate: ({})
    property var referenceProfile: ({})
    signal edited(string key, var value, bool topLevel)
    columns: width>=Theme.dp(620) ? 3 : width>=Theme.dp(370) ? 2 : 1
    rowSpacing: Theme.dp(5)
    columnSpacing: Theme.dp(12)

    Repeater {
        model: [
            ["K",qsTr("Punkt konstrukcyjny"),"m"],["HS",qsTr("Koniec strefy lądowania"),"m"],
            ["e1",qsTr("Najwyższa belka od progu"),"m"],["e2",qsTr("Najniższa belka od progu"),"m"],
            ["es",qsTr("Zasięg belek"),"m"],["gates",qsTr("Liczba belek"),"",true],
            ["gateSpacing",qsTr("Odstęp między belkami"),"m",true],["t",qsTr("Długość progu"),"m"],
            ["gamma",qsTr("Nachylenie rozbiegu"),"°"],["alpha",qsTr("Nachylenie progu"),"°"],
            ["r1",qsTr("Promień przejścia rozbiegu"),"m"],["s",qsTr("Wysokość progu"),"m"],
            ["h",qsTr("Pionowy spadek do K"),"m"],["n",qsTr("Pozioma odległość do K"),"m"],
            ["P",qsTr("Początek strefy lądowania"),"m"],["l1",qsTr("Odcinek P–K"),"m"],
            ["l2",qsTr("Odcinek od K do HS"),"m"],["beta0",qsTr("Kąt tuż za progiem"),"°"],
            ["betaP",qsTr("Kąt na początku lądowania"),"°"],["beta",qsTr("Kąt przy K"),"°"],
            ["betaL",qsTr("Kąt przy HS"),"°"],["rL",qsTr("Promień strefy lądowania"),"m"],
            ["r2L",qsTr("Promień przejścia przy HS"),"m"],["r2",qsTr("Promień końca wypłaszczenia"),"m"],
            ["zU",qsTr("Spadek do początku odjazdu"),"m"],["a",qsTr("Długość odjazdu"),"m"],
            ["delta",qsTr("Nachylenie odjazdu"),"°"],["ru",qsTr("Promień wznoszącego odjazdu"),"m"],
            ["b1",qsTr("Szerokość progu"),"m"],["b2",qsTr("Szerokość za progiem"),"m"],
            ["bK",qsTr("Szerokość przy K"),"m"],["bU",qsTr("Szerokość odjazdu"),"m"],
            ["V0",qsTr("Prędkość projektowa"),"m/s"],["d",qsTr("Położenie wieży sędziów"),"m"],
            ["q",qsTr("Odsunięcie wieży od osi"),"m"]
        ]
        delegate: ColumnLayout {
            id: field
            required property var modelData
            readonly property string key: modelData[0]
            readonly property bool topLevel: modelData.length===4
            readonly property var fieldValue: topLevel ? parameters.certificate[key] : (parameters.certificate.parameters || {})[key]
            readonly property var referenceValue: topLevel ? parameters.referenceProfile[key] : (parameters.referenceProfile.parameters || {})[key]
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.preferredWidth: Theme.dp(145)
            Label {
                Layout.fillWidth: true
                text: field.modelData[1] + " · " + field.key
                wrapMode: Text.WordWrap
                color: Theme.muted; font.pointSize: Theme.caption
            }
            SField {
                Layout.fillWidth: true
                text: field.fieldValue===undefined ? "" : String(field.fieldValue)
                placeholderText: field.modelData[2]
                Accessible.name: field.modelData[1]
                hoverEnabled: true
                ToolTip.visible: hovered && field.referenceValue!==undefined
                ToolTip.delay: 450
                ToolTip.text: field.modelData[1] + " · " + qsTr("Profil bazowy: %1 %2").arg(Number(field.referenceValue).toLocaleString(Qt.locale(Theme.localeName),"f",1)).arg(field.modelData[2]).trim()
                onEditingFinished: {
                    const value=Number(text.replace(",","."))
                    if (text.trim().length && Number.isFinite(value) && value!==field.fieldValue)
                        parameters.edited(field.key,value,field.topLevel)
                }
            }
        }
    }
    SChoice {
        Layout.fillWidth: true
        model: [qsTr("Krzywa kubiczna rozbiegu"),qsTr("Łuk kołowy rozbiegu")]
        currentIndex: parameters.certificate.inrunCurve==="circle" ? 1 : 0
        Accessible.name: qsTr("Krzywa rozbiegu")
        onActivated: function(index) {parameters.edited("inrunCurve",index===1 ? "circle" : "cubic",true)}
    }
}
