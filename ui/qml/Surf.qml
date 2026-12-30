import QtQuick

// Local coordinates keep the crest on the simulated waterline at any zoom.
Item {
    id: surf
    property int tick: 0
    property real margin: 0
    // Paint deep water once. Only the narrow wave band needs frequent updates.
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
    Canvas {
        id:crest
        width:parent.width; height:14
        readonly property int tick:2*Math.floor(surf.tick/2)
        onWidthChanged:requestPaint()
        onVisibleChanged:if(visible)requestPaint()
        onTickChanged:if(visible && !surf.stopped)requestPaint()
        onPaint: {
            const c=getContext("2d")
            c.reset()
            const t=tick/30
            const sea=c.createLinearGradient(0,6,0,205)
            sea.addColorStop(0,"#30bdc4")
            sea.addColorStop(.25,"#25aebf")
            sea.addColorStop(.65,"#1796bb")
            sea.addColorStop(1,"#0e80ad")
            function swell(x) {
                return 6+1.6*Math.sin(.083*x+t*1.65)+.9*Math.sin(.17*x-t*2.4)+.65*Math.cos(.036*x-t)
            }
            c.beginPath()
            c.moveTo(0,height+6)
            for(let x=0;x<=width+2;x+=2) c.lineTo(x,swell(x-surf.margin))
            c.lineTo(width,height+6); c.closePath()
            c.fillStyle=sea; c.fill()
            c.clip()
            c.lineWidth=5; c.strokeStyle="#73e1d7"; c.stroke()
            c.lineWidth=2; c.strokeStyle="#e0fff3"; c.stroke()
        }
    }
}
