import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

ColumnLayout {
    id: field
    property string caption
    property string lowLabel
    property string highLabel
    property real value: 0
    property real minimum: 0
    property real maximum: 100
    property real step: 1
    property int decimals: 0
    property string unit: ""
    property string reading // shown instead of the number
    property bool showValue: true
    property bool centred: false // the bar grows from zero in the middle
    property bool absolute: false // the direction is given by the labels
    property string controlName
    property bool commitOnRelease: false
    signal previewed(real value)
    signal committed(real value)
    spacing: 0
    RowLayout {
        Layout.fillWidth: true
        Label { text: field.caption; color: Theme.ink; font.pointSize: Theme.caption; Layout.fillWidth: true; wrapMode: Text.WordWrap }
        Label { visible: field.showValue; text: field.reading.length ? field.reading : (field.centred && !field.absolute && slider.value>0 ? "+" : "")+Number(field.absolute ? Math.abs(slider.value) : slider.value).toLocaleString(Qt.locale(Theme.localeName),'f',field.decimals)+field.unit; color: Theme.ink; font.family: Theme.mono; font.pointSize: Theme.caption }
    }
    Slider {
        id: slider
        objectName: field.controlName
        Layout.fillWidth: true; implicitHeight: Theme.dp(26)
        from: field.minimum; to: field.maximum; stepSize: field.step; value: field.value
        Accessible.name: field.caption
        snapMode: Slider.SnapAlways
        onMoved: {
            if (field.commitOnRelease && pressed) field.previewed(value)
            else field.committed(value)
        }
        onPressedChanged: if (!pressed && field.commitOnRelease && value!==field.value) field.committed(value)
        background: Rectangle {
            x: slider.leftPadding; y: slider.topPadding+slider.availableHeight/2-height/2
            width: slider.availableWidth; height: Theme.dp(4); radius: height/2; color: Theme.divider
            Rectangle { readonly property real origin: field.centred ? .5 : 0; x: Math.min(origin,slider.visualPosition)*parent.width; width: Math.abs(slider.visualPosition-origin)*parent.width; height: parent.height; radius: parent.radius; color: Theme.accent }
        }
        handle: Rectangle {
            x: slider.leftPadding+slider.visualPosition*(slider.availableWidth-width); y: slider.topPadding+slider.availableHeight/2-height/2
            width: Theme.dp(16); height: width; radius: Theme.minimal ? Theme.dp(3) : width/2
            color: Theme.accent; border.width: slider.visualFocus ? 3 : 2; border.color: slider.visualFocus ? Theme.ink : Theme.surface
        }
    }
    RowLayout {
        visible: field.lowLabel.length>0
        Layout.fillWidth: true
        Label { text: field.lowLabel; color: Theme.muted; font.pointSize: Theme.caption-1; Layout.fillWidth: true; Accessible.ignored: true }
        Label { text: field.highLabel; color: Theme.muted; font.pointSize: Theme.caption-1; Accessible.ignored: true }
    }
}
