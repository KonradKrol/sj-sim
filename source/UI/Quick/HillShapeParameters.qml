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
            ["K",qsTr("Punkt konstrukcyjny"),"m",
             qsTr("Odległość od progu do punktu K, od którego liczy się punkty za metry.")],
            ["HS",qsTr("Koniec strefy lądowania"),"m",
             qsTr("Odległość od progu do końca strefy lądowania. Dalej zeskok zaczyna się wypłaszczać.")],
            ["e1",qsTr("Najwyższa belka od progu"),"m",
             qsTr("Długość rozbiegu od najwyższej belki do krawędzi progu, mierzona po torze.")],
            ["e2",qsTr("Najniższa belka od progu"),"m",
             qsTr("Długość rozbiegu z pierwszej, najniższej belki.")],
            ["es",qsTr("Zasięg belek"),"m",
             qsTr("Odległość między skrajnymi belkami. To różnica między e1 i e2.")],
            ["gates",qsTr("Liczba belek"),"",
             qsTr("Ile pozycji startowych jest na rozbiegu. Belka 1 jest najniżej."),true],
            ["gateSpacing",qsTr("Odstęp między belkami"),"m",
             qsTr("O ile metrów wydłuża się najazd po podniesieniu belki o jeden stopień."),true],
            ["t",qsTr("Długość progu"),"m",
             qsTr("Długość prostego odcinka tuż przed odbiciem.")],
            ["gamma",qsTr("Nachylenie rozbiegu"),"°",
             qsTr("Większy kąt oznacza bardziej stromy najazd przed łukiem.")],
            ["alpha",qsTr("Nachylenie progu"),"°",
             qsTr("O ile stopni próg opada w kierunku skoku. Mniejszy kąt daje bardziej płaski próg.")],
            ["r1",qsTr("Promień przejścia rozbiegu"),"m",
             qsTr("Im większy promień, tym łagodniej rozbieg przechodzi w próg.")],
            ["s",qsTr("Wysokość progu"),"m",
             qsTr("Pionowa odległość od krawędzi progu do śniegu tuż pod nią.")],
            ["h",qsTr("Pionowy spadek do K"),"m",
             qsTr("O ile metrów punkt K leży niżej niż krawędź progu.")],
            ["n",qsTr("Pozioma odległość do K"),"m",
             qsTr("Odległość od progu do K mierzona w poziomie, bez uwzględniania spadku.")],
            ["P",qsTr("Początek strefy lądowania"),"m",
             qsTr("Odległość od progu do punktu P, gdzie zaczyna się strefa lądowania.")],
            ["l1",qsTr("Odcinek P–K"),"m",
             qsTr("Długość zeskoku od początku strefy lądowania do punktu K.")],
            ["l2",qsTr("Odcinek od K do HS"),"m",
             qsTr("Długość zeskoku od punktu K do końca strefy lądowania.")],
            ["beta0",qsTr("Kąt tuż za progiem"),"°",
             qsTr("Jak stromo opada zeskok bezpośrednio pod progiem.")],
            ["betaP",qsTr("Kąt na początku lądowania"),"°",
             qsTr("Nachylenie zeskoku w punkcie P, gdzie ląduje się po krótszych skokach.")],
            ["beta",qsTr("Kąt przy K"),"°",
             qsTr("Im większy kąt, tym bardziej stromy jest zeskok w punkcie K.")],
            ["betaL",qsTr("Kąt przy HS"),"°",
             qsTr("Nachylenie zeskoku na końcu strefy lądowania, tuż przed wypłaszczeniem.")],
            ["rL",qsTr("Promień strefy lądowania"),"m",
             qsTr("Większy promień oznacza łagodniejszą zmianę nachylenia między P a HS.")],
            ["r2L",qsTr("Promień przejścia przy HS"),"m",
             qsTr("Jak łagodnie zaczyna się wypłaszczenie za HS. Mniejszy promień daje ostrzejszy łuk.")],
            ["r2",qsTr("Promień końca wypłaszczenia"),"m",
             qsTr("Jak łagodnie zeskok przechodzi w odjazd. Większy promień wydłuża ten łuk.")],
            ["zU",qsTr("Spadek do początku odjazdu"),"m",
             qsTr("O ile metrów początek odjazdu leży niżej niż próg. Wartość kontrolna z certyfikatu.")],
            ["a",qsTr("Długość odjazdu"),"m",
             qsTr("Ile metrów za wypłaszczeniem pozostaje na wyhamowanie.")],
            ["delta",qsTr("Nachylenie odjazdu"),"°",
             qsTr("Wartość ujemna oznacza odjazd pod górę, dodatnia w dół. Zero daje płaski odjazd.")],
            ["ru",qsTr("Promień wznoszącego odjazdu"),"m",
             qsTr("Gdy odjazd prowadzi pod górę, większy promień łagodzi początek wzniesienia.")],
            ["b1",qsTr("Szerokość progu"),"m",
             qsTr("Szerokość rozbiegu w miejscu odbicia.")],
            ["b2",qsTr("Szerokość za progiem"),"m",
             qsTr("Szerokość zeskoku bezpośrednio pod progiem.")],
            ["bK",qsTr("Szerokość przy K"),"m",
             qsTr("Szerokość zeskoku od bandy do bandy na wysokości punktu K.")],
            ["bU",qsTr("Szerokość odjazdu"),"m",
             qsTr("Szerokość toru na początku odjazdu, za wypłaszczeniem.")],
            ["V0",qsTr("Prędkość projektowa"),"m/s",
             qsTr("Prędkość na progu przyjęta w projekcie skoczni. Nie ustawia prędkości zawodnika.")],
            ["d",qsTr("Położenie wieży sędziów"),"m",
             qsTr("Jak daleko za progiem stoi wieża sędziowska, mierząc poziomo wzdłuż skoczni.")],
            ["q",qsTr("Odsunięcie wieży od osi"),"m",
             qsTr("Jak daleko w bok od środka zeskoku stoi wieża sędziowska.")]
        ]
        delegate: ColumnLayout {
            id: field
            required property var modelData
            readonly property string key: modelData[0]
            readonly property bool topLevel: modelData[4]===true
            readonly property var fieldValue: topLevel ? parameters.certificate[key] : (parameters.certificate.parameters || {})[key]
            readonly property var referenceValue: topLevel ? parameters.referenceProfile[key] : (parameters.referenceProfile.parameters || {})[key]
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.preferredWidth: Theme.dp(145)
            Layout.alignment: Qt.AlignBottom
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(4)
                Label {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: field.modelData[1] + " · " + field.key
                    wrapMode: Text.WordWrap
                    color: Theme.muted
                    font.pointSize: Theme.caption
                }
                HelpDot {
                    objectName: "hillHelp-" + field.key
                    Accessible.name: field.modelData[1]
                    explanation: field.modelData[3]
                }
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
    ColumnLayout {
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.preferredWidth: Theme.dp(145)
        Layout.alignment: Qt.AlignBottom
        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: qsTr("Krzywa rozbiegu")
                color: Theme.muted
                font.pointSize: Theme.caption
            }
            HelpDot {
                objectName: "hillHelp-inrunCurve"
                Accessible.name: qsTr("Krzywa rozbiegu")
                explanation: qsTr("Krzywa kubiczna stopniowo zmienia promień łuku przed progiem. Łuk kołowy ma stały promień.")
            }
        }
        SChoice {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            model: [qsTr("Krzywa kubiczna"),qsTr("Łuk kołowy")]
            currentIndex: parameters.certificate.inrunCurve==="circle" ? 1 : 0
            Accessible.name: qsTr("Krzywa rozbiegu")
            onActivated: function(index) {parameters.edited("inrunCurve",index===1 ? "circle" : "cubic",true)}
        }
    }
}
