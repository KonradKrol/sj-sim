import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

RowLayout {
    id: root
    property bool flight: false
    property string controlName
    readonly property int seconds: flight ? Number(ui.context.liveFlightSeconds || 7) : Number(ui.context.liveWaitSeconds || 5)
    readonly property var presets: flight ? [3,5,7,10,15,20,30,60] : [1,3,5,10,15,20,30,60]
    property bool editing: false
    function save(seconds) { ui.setLivePreference(flight ? "flightSeconds" : "waitSeconds",seconds) }
    SChoice {
        objectName: root.controlName
        Layout.fillWidth: true
        model: root.presets.map(function(v){ return qsTr("%1 s").arg(v) }).concat([qsTr("Własny czas…")])
        currentIndex: root.editing || root.presets.indexOf(root.seconds)<0 ? root.presets.length : root.presets.indexOf(root.seconds)
        displayText: qsTr("%1 s").arg(root.seconds)
        Accessible.name: root.flight ? qsTr("Czas relacji") : qsTr("Przerwa między skokami")
        onActivated: function(index) {
            root.editing=index===root.presets.length
            if(root.editing) custom.forceActiveFocus()
            else root.save(root.presets[index])
        }
    }
    SpinBox {
        id: custom
        visible: root.editing || root.presets.indexOf(root.seconds)<0
        editable: true
        from: root.flight ? 3 : 1
        to: 3600
        value: root.seconds
        Accessible.name: qsTr("Czas w sekundach")
        onValueModified: root.save(value)
    }
}
