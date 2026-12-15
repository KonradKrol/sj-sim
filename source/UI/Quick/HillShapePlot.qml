import QtQuick 2.15

Canvas {
    id: plot
    property var shape: ({})
    property int activePart: -1
    readonly property color ink: Theme.ink
    readonly property color muted: Theme.muted
    readonly property color accent: Theme.accent
    readonly property color line: Theme.divider
    onShapeChanged: requestPaint()
    onActivePartChanged: requestPaint()
    onInkChanged: requestPaint()
    onAccentChanged: requestPaint()

    onPaint: {
        const ctx=getContext("2d")
        ctx.reset()
        ctx.clearRect(0,0,width,height)
        if (!shape.inrun || !shape.landing) return
        const first=shape.inrun[0],last=shape.landing[shape.landing.length-1]
        let floor=last.y
        for (let i=0;i<shape.landing.length;++i) floor=Math.min(floor,shape.landing[i].y)
        const pad=Theme.dp(18),sx=(width-2*pad)/Math.max(1,last.x-first.x)
        const sy=(height-2*pad)/Math.max(1,first.y-floor)
        const scale=Math.min(sx,sy)
        const left=(width-(last.x-first.x)*scale)/2
        const top=(height-(first.y-floor)*scale)/2
        function x(value) {return left+(value-first.x)*scale}
        function y(value) {return top+(first.y-value)*scale}
        function draw(points,colour,weight,range) {
            ctx.beginPath()
            let started=false
            for (let i=0;i<points.length;++i) {
                const p=points[i]
                if (range && (p.x<range[0] || p.x>range[1])) continue
                if (started) ctx.lineTo(x(p.x),y(p.y))
                else {ctx.moveTo(x(p.x),y(p.y));started=true}
            }
            ctx.strokeStyle=colour
            ctx.lineWidth=weight
            ctx.lineCap="round"
            ctx.lineJoin="round"
            ctx.stroke()
        }
        draw(shape.inrun,muted,2)
        draw(shape.landing,ink,2)
        if (activePart===0) draw(shape.inrun,accent,3)
        if (activePart===1) draw([{x:0,y:0},shape.landing[0]],accent,3)
        if (activePart===2) draw(shape.landing,accent,3,[0,shape.k.x*.64])
        if (activePart===3) draw(shape.landing,accent,3,[shape.k.x*.82,shape.k.x*1.10])
        if (activePart===4) draw(shape.landing,accent,3,[shape.hs.x,shape.end])
        if (activePart===5) draw(shape.landing,accent,3,[shape.end,last.x])
        ctx.font=Math.round(Theme.dp(11))+"px "+Theme.bodyFamily
        for (const mark of [[shape.k,"K"],[shape.hs,"HS"]]) {
            ctx.beginPath()
            ctx.arc(x(mark[0].x),y(mark[0].y),3,0,Math.PI*2)
            ctx.fillStyle=accent
            ctx.fill()
            ctx.fillStyle=ink
            ctx.fillText(mark[1],x(mark[0].x)+6,y(mark[0].y)-7)
        }
    }
}
