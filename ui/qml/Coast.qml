import QtQuick

Canvas {
    id: coast
    property int styleIndex: 1
    onStyleIndexChanged: {requestPaint(); cumulus.requestPaint()}
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onVisibleChanged: if (visible) requestPaint()
    onPaint: {
        if (!available || !width || !height) return
        const c=getContext("2d")
        c.reset()
        c.scale(width/1280,height/600)
        let seed=438
        function rand() { seed=seed*16807%2147483647; return seed/2147483647 }
        function oval(x,y,w,h,col) {
            c.fillStyle=col
            c.beginPath(); c.ellipse(x-w,y-h,2*w,2*h); c.fill()
        }
        function poly(col,p) {
            c.fillStyle=col; c.beginPath(); c.moveTo(p[0],p[1])
            for(let i=2;i<p.length;i+=2)c.lineTo(p[i],p[i+1])
            c.closePath(); c.fill()
        }
        let sky=c.createLinearGradient(0,0,0,515)
        const n=styleIndex
        sky.addColorStop(0,["#1178c7","#387bc5","#338fd4"][n])
        sky.addColorStop(.59,["#73d9f6","#98d6eb","#a5e4f7"][n])
        sky.addColorStop(1,["#fff4c6","#ffe4b6","#fffbe7"][n])
        c.fillStyle=sky; c.fillRect(0,0,1280,600)
        const r=[34,53,26][n], sy=[220,260,197][n]
        c.save(); c.translate(960,sy); c.scale(1,width*600/(1280*height))
        let glow=c.createRadialGradient(0,0,r*.55,0,0,[158,295,200][n])
        glow.addColorStop(0,"#fff5b3"); glow.addColorStop(.34,n===1?"rgba(255,222,137,.56)":"rgba(255,250,198,.35)")
        glow.addColorStop(1,"rgba(255,244,202,0)")
        c.fillStyle=glow; c.fillRect(-300,-300,600,600)
        if(n===0){
            c.lineCap="round"; c.strokeStyle="#fff4ad"; c.lineWidth=5
            for(let i=0;i<12;i++){
                c.rotate(Math.PI/6); c.beginPath(); c.moveTo(47,0); c.lineTo(i%2?57:65,0); c.stroke()
            }
        }
        const disc=c.createLinearGradient(0,-r,0,r)
        disc.addColorStop(0,n===0?"#fff38a":"#fffef4")
        disc.addColorStop(1,["#ffb73e","#ffe697","#fffbe1"][n])
        c.fillStyle=disc; c.beginPath(); c.arc(0,0,r,0,Math.PI*2); c.fill()
        c.strokeStyle=n===0?"#fff9ce":"rgba(255,249,201,.42)"; c.lineWidth=n===0?3:7; c.stroke()
        c.restore()
        // Distant, low banks soften the horizon.
        for(let i=0;i<80;i++) {
            const x=rand()*1340
            oval(x,436+22*Math.sin(x*.012)+rand()*26,rand()*84+20,8+rand()*31,"rgba(255,255,238,.19)")
        }
        for(let j=0;j<2;j++) {
            let p=[0,520]
            for(let x=0;x<=1280;x+=5) p.push(x,465+j*31+25*Math.sin(x*.013+j*5)+12*Math.cos(x*.031)+rand()*4)
            p.push(1280,520); poly(j?"#7cbcc3":"#abd6d1",p)
        }
        let sea=c.createLinearGradient(0,510,0,600)
        sea.addColorStop(0,"#84dfdd"); sea.addColorStop(1,"#30bdc4")
        c.fillStyle=sea; c.fillRect(0,510,1280,90)
        for(let i=0;i<120;i++) oval(rand()*1280,511+rand()*89,rand()*15,rand()*1.6,"rgba(240,255,238,.49)")
        // Sun path across the far shallows
        for(let i=0;i<47;i++){
            const y=rand()*88
            oval(960+(rand()-.5)*(60+y*1.5),511+y,3+rand()*20,.5+rand(),"rgba(255,252,205,.65)")
        }
        // Distant beacon
        c.translate(99,489)
        poly("#639da8",[-128,38,-91,17,-56,15,-38,-2,8,-7,27,10,59,18,71,31,110,40])
        for(let i=0;i<22;i++) oval(-100+rand()*119,rand()*11,11,8,"#74b7a3")
        poly("#fff4d9",[-15,0,-8,-82,8,-82,15,0])
        poly("#e77c65",[-13,-21,-11,-40,11,-40,13,-21])
        poly("#de7662",[-10,-59,-8,-77,8,-77,10,-59])
        poly("rgba(55,111,150,.26)",[0,0,3,-82,8,-82,15,0])
        c.fillStyle="#467b92"; c.fillRect(-14,-84,28,5); c.fillRect(-8,-99,16,16)
        c.fillRect(-2,-54,4,7); c.fillRect(-2,-16,5,9)
        c.fillStyle="#ffedaf"; c.fillRect(-5,-96,10,10)
        poly("#cd6755",[-13,-98,0,-110,13,-98])
    }
    Canvas {
        id:cumulus
        width:parent.width*1.1; height:parent.height*.74
        onWidthChanged:requestPaint()
        onHeightChanged:requestPaint()
        SequentialAnimation on x {
            loops:Animation.Infinite
            NumberAnimation { from:0; to:-42; duration:25000; easing.type:Easing.InOutSine }
            NumberAnimation { from:-42; to:0; duration:25000; easing.type:Easing.InOutSine }
        }
        onPaint: {
            const c=getContext("2d"); c.reset()
            c.scale(parent.width/1280,parent.height/600)
        function oval(x,y,w,h,col) {
            c.fillStyle=col
            c.beginPath(); c.ellipse(x-w,y-h,2*w,2*h); c.fill()
        }
        const n=coast.styleIndex
        // Each lobe has its own width, height and centre. Offset highlights follow its crown.
        function bank(x,y,s,shape) {
            c.save(); c.translate(x,y); c.scale(s,s)
            const shadow=["#c2e4f6","#d8dfea","#c8ebf5"][n]
            const mid=["#ecfaff","#fff1df","#effaff"][n]
            const light=["#fffef4","#fffbdc","#ffffff"][n]
            for(let pass=0;pass<3;pass++){
                for(let i=0;i<shape.length;i+=3) {
                    const a=shape[i], w=shape[i+1], h=shape[i+2]
                    if(pass===0) oval(a,-h*.39,w,h*.61,shadow)
                    if(pass===1) oval(a+3,-h*.50,w*.98,h*.53,mid)
                    if(pass===2) oval(a+4,-h*.73,w*.81,h*.34,light)
                }
            }
            c.restore()
        }
        const tower=[-139,43,21,-91,46,55,-55,39,81,-7,57,132,41,43,84,83,49,50,136,34,20]
        const curl=[-90,35,14,-50,38,33,-24,38,70,18,41,48,57,31,33,84,28,15]
        const tuft=[-47,21,19,-17,28,44,14,24,30,40,27,11]
        const ridge=[-130,56,14,-69,46,32,-18,54,27,27,37,59,69,36,46,112,42,25,155,32,9]
        if(n===0){
            bank(20,295,1.32,tower); bank(380,223,.74,tuft)
            bank(696,301,.81,curl); bank(1270,279,1.13,tower); bank(271,371,.8,ridge)
        } else if(n===1){
            bank(72,304,1.41,tower); bank(415,204,.72,curl)
            bank(612,332,.98,tuft); bank(1077,307,1.06,ridge); bank(1317,265,1.36,tower)
            bank(237,382,.93,curl)
        } else {
            bank(-34,288,1.55,curl); bank(241,268,.7,ridge); bank(535,181,.64,tuft)
            bank(755,307,1.19,tower); bank(1004,222,.73,curl); bank(1262,350,1.7,tuft)
        }
        }
    }
}
