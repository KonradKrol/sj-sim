import QtQuick 2.15
import QtQuick.Controls 2.15

// One live measurement; its width stays fixed so that changing digits do not move the row.
Column {
    id: reading
    property string caption
    property string captionWidest: caption
    property string widest
    property string unit
    property real value: 0
    property int decimals: 0
    property color valueColor: Theme.snow
    spacing: 0
    Accessible.role: Accessible.StaticText
    Accessible.name: caption+": "+number.text+" "+unit
    TextMetrics { id: captionSize; font.family: Theme.bodyFamily; font.pointSize: Theme.caption-1; text: reading.captionWidest }
    TextMetrics { id: numberSize; font: number.font; text: reading.widest }
    Label { text: reading.caption; width: Math.max(implicitWidth,captionSize.width+1); color: Theme.headerMuted; font.pointSize: Theme.caption-1; Accessible.ignored: true }
    Row {
        spacing: Theme.dp(4)
        Label { id: number; width: numberSize.width+2; horizontalAlignment: Text.AlignRight; text: Number(reading.value).toLocaleString(Qt.locale(Theme.localeName),'f',reading.decimals); color: reading.valueColor; font.family: Theme.mono; font.pointSize: Theme.section; font.weight: Font.DemiBold; Accessible.ignored: true }
        Label { anchors.baseline: number.baseline; text: reading.unit; color: Theme.headerMuted; font.pointSize: Theme.caption; Accessible.ignored: true }
    }
}
