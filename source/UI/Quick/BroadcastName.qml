import QtQuick 2.15
import QtQuick.Controls 2.15

// A name as television writes it: the surname stands out, the country follows quietly.
Label {
    property string full
    property string country
    property bool quiet: false
    property bool whole: false // a team
    function safe(text) {return String(text).replace(/&/g,"&amp;").replace(/</g,"&lt;").replace(/>/g,"&gt;")}
    readonly property int cut: full.indexOf(" ")
    textFormat: Text.StyledText
    text: cut<0 || whole ? "<b>"+safe(full)+"</b>" : safe(full.slice(0,cut))+" <b>"+safe(full.slice(cut+1))+"</b>"+(country.length && !quiet ? "  <font color='#9fb4cc'>"+safe(country)+"</font>" : "")
    elide: Text.ElideRight
    color: Theme.snow
    font.pointSize: Theme.body
    Accessible.name: full
}
