import QtQuick

// Local coordinates keep the crest on the simulated waterline at any zoom.
Item {
    id: surf
    property real margin: 0
    // Everything here is painted once: a repaint is work for the processor in every frame.
    Rectangle {
        y:205; width:parent.width; height:Math.max(0,parent.height-y)
        color:"#0e80ad"
    }
    Canvas {
        width:parent.width; height:206
        onWidthChanged:requestPaint()
        onVisibleChanged:if(visible)requestPaint()
        onPaint:{
            const c=getContext("2d")
            c.reset()
            const sea=c.createLinearGradient(0,6,0,205)
            sea.addColorStop(0,"#30bdc4")
            sea.addColorStop(.25,"#25aebf")
            sea.addColorStop(.65,"#1796bb")
            sea.addColorStop(1,"#0e80ad")
            c.fillStyle=sea
            c.fillRect(0,12,width,height-12)
        }
    }
    Canvas {
        id:ripples
        width:parent.width; height:190
        onWidthChanged:requestPaint()
        onVisibleChanged:if(visible)requestPaint()
        onPaint:{
            const c=getContext("2d")
            c.reset()
            const t=0
            let seed=213
            function rand(){seed=seed*16807%2147483647; return seed/2147483647}
            for(let i=0;i<width*.17;i++){
                const x=rand()*width, y=rand()*rand()*168+16
                const phase=rand()*6.28, a=Math.sin(phase+t*1.55)
                const w=(4+rand()*24)*(1+a*.44)
                c.globalAlpha=(.24+.14*a)*Math.max(.15,1-y/185)
                c.fillStyle=i%4?"#ccfff3":"#087ea6"
                c.beginPath()
                c.ellipse(x+7*Math.sin(t*.85+phase),y+Math.cos(t+phase),w,1.2+rand()*1.7)
                c.fill()
            }
        }
        NumberAnimation on x {
            running:surf.visible && !surf.stopped
            from:-4; to:4; duration:3100; loops:Animation.Infinite
            easing.type:Easing.SineCurve
        }
    }
    property bool stopped:false
    // Two trains of waves pass through each other at the waterline. Each is painted
    // once, a period too wide, and from then on only moved.
    component Swell: Canvas {
        id:swell
        required property real period
        required property int travel       // ms for one period
        property bool leftward:true
        property var shape:function(a){ return 0 }
        property var foam:[]
        property real depth:0
        width:(surf.width+period)*2; height:28; scale:.5; transformOrigin:Item.TopLeft
        onWidthChanged:requestPaint()
        onVisibleChanged:if(visible)requestPaint()
        onPaint: {
            const c=getContext("2d")
            c.reset(); c.scale(2,2)
            const w=width/2
            const sea=c.createLinearGradient(0,6,0,205)
            sea.addColorStop(0,"#30bdc4")
            sea.addColorStop(.25,"#25aebf")
            sea.addColorStop(.65,"#1796bb")
            sea.addColorStop(1,"#0e80ad")
            c.beginPath()
            c.moveTo(0,20)
            for(let x=0;x<=w+1;x++) c.lineTo(x,depth+shape(x*2*Math.PI/period))
            c.lineTo(w,20); c.closePath()
            c.fillStyle=sea; c.fill()
            c.clip()
            for(const [thick,color] of foam) { c.lineWidth=thick; c.strokeStyle=color; c.stroke() }
        }
        NumberAnimation on x {
            running:surf.visible; paused:running && surf.stopped
            from:swell.leftward?0:-swell.period; to:swell.leftward?-swell.period:0
            duration:swell.travel; loops:Animation.Infinite
        }
    }
    Swell {
        period:151.4; travel:7600; depth:5.6
        shape:function(a){ return 1.7*Math.sin(2*a)+.65*Math.cos(a) }
        foam:[[4,"#8fe9df"]]
    }
    Swell {
        period:74; travel:5200; depth:6.6; leftward:false
        shape:function(a){ return 1.15*Math.sin(2*a)+.75*Math.cos(a) }
        foam:[[5,"#73e1d7"],[2,"#e0fff3"]]
    }
}
