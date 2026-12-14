import QtQuick

// Local coordinates keep the crest on the simulated waterline at any zoom.
Canvas {
    property int tick: 0
    property real margin: 0
    onTickChanged: if (visible && tick%2===0) requestPaint()
    onVisibleChanged: if (visible) requestPaint()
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
        c.moveTo(0,height)
        for(let x=0;x<=width+2;x+=2) c.lineTo(x,swell(x-margin))
        c.lineTo(width,height); c.closePath()
        c.fillStyle=sea; c.fill()
        c.clip()
        c.lineWidth=5; c.strokeStyle="#73e1d7"; c.stroke()
        c.lineWidth=2; c.strokeStyle="#e0fff3"; c.stroke()
        let seed=213
        function rand(){seed=seed*16807%2147483647; return seed/2147483647}
        for(let i=0;i<width*.17;i++){
            const x=rand()*width, y=rand()*rand()*190+9
            const phase=rand()*6.28, a=Math.sin(phase+t*1.55)
            const w=(4+rand()*24)*(1+a*.44)
            c.globalAlpha=(.24+.14*a)*Math.max(.15,1-y/185)
            c.fillStyle=i%4?"#ccfff3":"#087ea6"
            c.beginPath()
            c.ellipse(x+7*Math.sin(t*.85+phase),y+Math.cos(t+phase),w,1.2+rand()*1.7)
            c.fill()
        }
    }
}
