import QtQuick

// All distant silhouettes live on a separate canvas, behind the collision layer.
Canvas {
    id: sky
    required property int biome
    required property int climate
    required property int variation
    onBiomeChanged:requestPaint()
    onClimateChanged:requestPaint()
    onVariationChanged:requestPaint()
    onVisibleChanged:if(visible)requestPaint()
    onWidthChanged:requestPaint()
    onHeightChanged:requestPaint()
    onPaint:{
        if(!visible || !available || width<1 || height<1)return
        const c=getContext("2d")
        c.reset(); c.scale(width/1280,height/720)
        const city=biome===2
        let seed=517+variation
        function rand(){seed=seed*16807%2147483647;return seed/2147483647}
        function rect(col,x,y,w,h){c.fillStyle=col;c.fillRect(x,y,w,h)}
        function oval(col,x,y,w,h){c.fillStyle=col;c.beginPath();c.ellipse(x-w,y-h,w*2,h*2);c.fill()}
        function poly(col,p){
            c.beginPath();c.moveTo(p[0],p[1])
            for(let j=2;j<p.length;j+=2)c.lineTo(p[j],p[j+1])
            c.closePath();c.fillStyle=col;c.fill()
        }
        function line(col,w,x,y,u,v){c.lineWidth=w;c.strokeStyle=col;c.beginPath();c.moveTo(x,y);c.lineTo(u,v);c.stroke()}
        let g=c.createLinearGradient(0,0,0,720)
        g.addColorStop(0,city?"#718da3":"#638cc2")
        g.addColorStop(.33,city?"#c5d2d5":"#ffd197")
        g.addColorStop(.6,city?"#f7d7ae":"#ffad64")
        g.addColorStop(1,city?"#839dab":"#d17964")
        rect(g,0,0,1280,720)
        const sun=city?865:276
        for(let i=4;i>0;--i)oval(city?"rgba(255,248,204,0.082)":"rgba(255,228,137,0.157)",sun,218,54+i*23,54+i*23)
        oval(city?"rgba(255,245,219,0.533)":"#fff5be",sun,218,55,55)
        for(let j=0;j<(city?18:9);++j){
            let x=rand()*1440-90,y=(city?18:44)+rand()*200,r=24+rand()*38
            c.save();c.translate(x,y);c.scale(city?2.8:1.7,city?.72:.47)
            c.globalAlpha=city?.59:.55
            const a=city?"#d4dfe3":"#fff1d3",b=city?"#94adbd":"#ffddbb"
            for(let k=0;k<6;++k){
                let dx=(k-3)*r*.58,h=r*(.33+Math.sin(k*.61)*rand()*.79)
                oval(a,dx,-h*.65,r*.81,h)
            }
            oval(b,0,0,r*2.35,r*.36)
            c.restore()
        }
        if(city){
            // Distant art deco towers, bridge and warehouse roofs recede into mist.
            for(let layer=0;layer<3;++layer){
                let col=["#aebdc2","#8da4af","#708b9d"][layer]
                let shadow=["#a5b5bd","#839ba8","#647f92"][layer]
                for(let x=-24;x<1280;){
                    let w=25+rand()*(40+layer*32), y=248+layer*102+rand()*114
                    if(layer===0 && (Math.abs(x-285)<30 || Math.abs(x-890)<32)) y-=88
                    rect(col,x,y,w,720-y);rect(shadow,x+w*.73,y,w*.27,720-y)
                    if(layer<2 && rand()<.46){
                        for(let k=1;k<=3;k++)rect(col,x+w*.1*k,y-13*k,w*(1-.2*k),14)
                        rect(col,x+w*.5-1,y-75,2,40)
                    }else if(layer===2 && rand()<.5){
                        const tx=x+w*.42
                        line(shadow,3,tx-9,y,tx-6,y-24);line(shadow,3,tx+9,y,tx+6,y-24)
                        rect(shadow,tx-12,y-38,24,22);poly(shadow,[tx-15,y-38,tx,y-47,tx+15,y-38])
                    }else rect(col,x+7,y-10,15,12)
                    for(let u=x+5;u<x+w*.73-3;u+=8)
                        for(let v=y+7;v<650;v+=13)
                            if(rand()<.56)rect(rand()<.09?"rgba(255,223,173,0.467)":"rgba(238,245,245,0.133)",u,v,3,6)
                    x+=w+rand()*6
                }
                if(layer===1){
                    for(let x=110;x<1400;x+=480){
                        rect("#7f99a6",x,316,24,280);rect("#7f99a6",x-4,326,32,10)
                        for(let d=0;d<480;d+=15){
                            let y=330+104*Math.sin(d*Math.PI/480)
                            line("#7f99a6",1.6,x+12+d,y,x+12+d,461)
                            line("#7f99a6",3,x+12+d,y,x+27+d,330+104*Math.sin((d+15)*Math.PI/480))
                        }
                    }
                    rect("#7f99a6",0,459,1280,11)
                }
            }
        }else{
            for(let layer=0;layer<3;layer++){
                const face=["#eea275","#d88260","#b76555"][layer]
                const shade=["#e89571","#c7735e","#a75851"][layer]
                for(let x=-90;x<1380;){
                    let base=386+layer*96+rand()*50,w=38+rand()*124,h=65+rand()*145
                    let y=base-h
                    poly(face,[x-68,base+40,x-18,base-37,x-8,y+23,x,y,x+w*.89,y-2,x+w,y+12,x+w+12,base-55,x+w+75,base+22,x+w+100,760,x-78,760])
                    poly(shade,[x+w*.62,y,x+w*.9,y-2,x+w,y+12,x+w+12,base-55,x+w+60,base+21,x+w*.7,base-14])
                    rect("rgba(255,208,155,0.467)",x,y,w*.84,4)
                    for(let j=0;j<4;j++){
                        const u=x+rand()*w*.72
                        poly(shade,[u,y+6,u+w*.06,y+6,u+w*.04,y+h*rand()])
                    }
                    x+=w+35+rand()*145
                }
            }
        }
        g=c.createLinearGradient(0,270,0,720)
        g.addColorStop(0,"rgba(255,255,255,0.000)");g.addColorStop(.66,city?"rgba(213,226,223,0.271)":"rgba(255,199,142,0.333)")
        g.addColorStop(1,city?"#465f76":"#894456")
        rect(g,0,270,1280,450)
        if(climate===1)rect("rgba(25,39,69,0.400)",0,0,1280,720)
        if(climate===2)rect("rgba(255,158,40,0.200)",0,0,1280,720)
    }
}
