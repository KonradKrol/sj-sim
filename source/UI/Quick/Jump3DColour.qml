import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// One colour of the jumper: a swatch that opens a picker under it, and the same colour as #rrggbb.
// The jumper changes while the colour is being chosen.
ColumnLayout {
    id: field
    property string caption
    property string value: "#000000"
    property string controlName
    property bool open: false
    property bool commitWhileDragging: true
    signal previewed(string value)
    signal committed(string value)
    signal toggled()
    spacing: Theme.dp(6)
    // The colour in the picker. Hue stays when the colour turns grey, so that it can come back.
    property real hue: 0
    property real saturation: 0
    property real brightness: 0
    property bool dragging: false
    readonly property color chosen: Qt.hsva(hue,saturation,brightness,1)
    readonly property var presets: ["#ffffff","#e7ecf3","#a9b0ba","#4b525c","#1b1e24","#28436d","#1f5fbf","#53a7f5","#0d7a52","#9ccc2c","#ffd21f","#ff8a1f","#d7262e","#7d1630","#d0307e","#6a3fb5"]
    // HEX and HSV are converted here, the same way in every version of Qt.
    function take(hex) {
        const digits=String(hex).replace("#","");if(digits.length!==6)return
        const r=parseInt(digits.substr(0,2),16)/255,g=parseInt(digits.substr(2,2),16)/255,b=parseInt(digits.substr(4,2),16)/255
        const most=Math.max(r,g,b),span=most-Math.min(r,g,b)
        if(span>1e-6){let h=most===r ? ((g-b)/span)%6 : most===g ? (b-r)/span+2 : (r-g)/span+4;h/=6;hue=h<0 ? h+1 : h}
        saturation=most>0 ? span/most : 0;brightness=most
    }
    function picked() {
        const h=hue*6,i=Math.floor(h)%6,f=h-Math.floor(h),v=brightness,p=v*(1-saturation),q=v*(1-saturation*f),t=v*(1-saturation*(1-f))
        const rgb=[[v,t,p],[q,v,p],[p,v,t],[p,q,v],[t,p,v],[v,p,q]][i]
        return "#"+rgb.map(function(c){const n=Math.round(c*255).toString(16);return n.length<2 ? "0"+n : n}).join("")
    }
    function send() {if(!sending.running)sending.start()}
    function finish() {dragging=false;sending.stop();committed(picked())}
    onValueChanged: if(!dragging && picked()!==value.toLowerCase())take(value)
    Component.onCompleted: take(value)
    Timer { id: sending; interval: 60; onTriggered: {
        if(field.commitWhileDragging)field.committed(field.picked())
        else field.previewed(field.picked())
    } }

    RowLayout {
        Layout.fillWidth: true; spacing: Theme.dp(8)
        Label { text: field.caption; color: Theme.ink; font.pointSize: Theme.caption; Layout.fillWidth: true; wrapMode: Text.WordWrap }
        AbstractButton {
            id: swatch
            objectName: field.controlName
            implicitWidth: Theme.dp(42); implicitHeight: Theme.dp(24)
            focusPolicy: Qt.StrongFocus
            Accessible.name: qsTr("%1: wybierz kolor").arg(field.caption)
            onClicked: field.toggled()
            background: Rectangle {
                radius: Theme.dp(4); color: field.dragging ? field.chosen : field.value
                border.width: swatch.visualFocus || field.open ? 2 : 1
                border.color: swatch.visualFocus || field.open ? Theme.accent : Theme.outline
            }
        }
        SField {
            id: code
            objectName: field.controlName+"Code"
            Layout.preferredWidth: Theme.dp(86)
            text: field.value; font.pointSize: Theme.caption
            Accessible.name: qsTr("%1: kod HEX").arg(field.caption)
            inputMethodHints: Qt.ImhNoPredictiveText
            validator: RegularExpressionValidator { regularExpression: /#?[0-9A-Fa-f]{0,6}/ }
            onEditingFinished: {
                const digits=text.replace("#","")
                if(digits.length===6 || digits.length===3)field.committed("#"+digits.toLowerCase())
                text=Qt.binding(function(){return field.value})
            }
        }
    }
    Item {
        Layout.fillWidth: true
        Layout.preferredHeight: field.open ? body.implicitHeight : 0
        visible: Layout.preferredHeight>0; clip: true
        Behavior on Layout.preferredHeight { NumberAnimation { duration: Theme.motion*1.5; easing.type: Easing.OutCubic } }
        ColumnLayout {
            id: body
            width: parent.width; spacing: Theme.dp(8)
            // Saturation grows to the right, brightness upwards.
            Rectangle {
                id: plane
                Layout.fillWidth: true; Layout.preferredHeight: Theme.dp(104); radius: Theme.dp(4)
                color: Qt.hsva(field.hue,1,1,1)
                Rectangle { anchors.fill: parent; radius: parent.radius; gradient: Gradient { orientation: Gradient.Horizontal; GradientStop { position: 0; color: "#ffffffff" } GradientStop { position: 1; color: "#00ffffff" } } }
                Rectangle { anchors.fill: parent; radius: parent.radius; gradient: Gradient { GradientStop { position: 0; color: "#00000000" } GradientStop { position: 1; color: "#ff000000" } } }
                Rectangle {
                    x: field.saturation*plane.width-width/2; y: (1-field.brightness)*plane.height-height/2
                    width: Theme.dp(14); height: width; radius: width/2; color: "transparent"
                    border.width: 2; border.color: field.brightness>.6 && field.saturation<.45 ? "#1b1e24" : "#ffffff"
                }
                MouseArea {
                    anchors.fill: parent; preventStealing: true
                    function pick(x,y) {field.dragging=true;field.saturation=Math.max(0,Math.min(1,x/width));field.brightness=Math.max(0,Math.min(1,1-y/height));field.send()}
                    onPressed: function(mouse){pick(mouse.x,mouse.y)}
                    onPositionChanged: function(mouse){pick(mouse.x,mouse.y)}
                    onReleased: field.finish()
                }
            }
            Rectangle {
                id: hues
                Layout.fillWidth: true; Layout.preferredHeight: Theme.dp(14); radius: Theme.dp(3)
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: "#ff0000" } GradientStop { position: 1/6; color: "#ffff00" } GradientStop { position: 2/6; color: "#00ff00" }
                    GradientStop { position: 3/6; color: "#00ffff" } GradientStop { position: 4/6; color: "#0000ff" } GradientStop { position: 5/6; color: "#ff00ff" } GradientStop { position: 1; color: "#ff0000" }
                }
                Rectangle {
                    x: field.hue*hues.width-width/2; y: -Theme.dp(2)
                    width: Theme.dp(6); height: hues.height+Theme.dp(4); radius: Theme.dp(2)
                    color: "transparent"; border.width: 2; border.color: "#ffffff"
                }
                MouseArea {
                    anchors.fill: parent; anchors.margins: -Theme.dp(4); preventStealing: true
                    function pick(x) {field.dragging=true;field.hue=Math.max(0,Math.min(.999,(x-Theme.dp(4))/hues.width));if(field.saturation<.05)field.saturation=.8;if(field.brightness<.05)field.brightness=.7;field.send()}
                    onPressed: function(mouse){pick(mouse.x)}
                    onPositionChanged: function(mouse){pick(mouse.x)}
                    onReleased: field.finish()
                }
            }
            Flow {
                Layout.fillWidth: true; spacing: Theme.dp(6)
                Repeater {
                    model: field.presets
                    delegate: AbstractButton {
                        width: Theme.dp(22); height: width
                        focusPolicy: Qt.StrongFocus
                        Accessible.name: modelData
                        onClicked: {field.take(modelData);field.finish()}
                        background: Rectangle {
                            radius: Theme.dp(3); color: modelData
                            border.width: parent.visualFocus || field.value===modelData ? 2 : 1
                            border.color: parent.visualFocus || field.value===modelData ? Theme.accent : Theme.outline
                        }
                    }
                }
            }
        }
    }
}
