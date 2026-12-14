import QtQuick
Item {
    id: fx
    required property var game
    readonly property int storm:game.st.weather||0
    readonly property int tick:game.fr?.tick||0
    readonly property int cycle:tick%300
    readonly property int strike:game.st.strikeX ?? -1
    visible:storm!==0 || game.elapsed>=0
    // World coordinates keep the warning and bolt aligned under camera motion.
    Rectangle {
        visible:fx.storm===1 && fx.cycle>=270 && fx.strike>=0
        x:fx.strike-18;y:-380;width:36;height:parent.height+380
        color:"#fff2a8";opacity:.12+.1*Math.sin(fx.tick*.54)
        Rectangle {x:17;width:2;height:parent.height;color:"white"}
    }
    Canvas {
        visible:fx.storm===1 && fx.cycle<10 && fx.strike>=0
        x:fx.strike-40;y:-420;width:80;height:840
        opacity:fx.cycle===3?.35:Math.max(0,1-fx.cycle/11)
        onVisibleChanged:if(visible)requestPaint()
        property int end:game.st.strikeY||0
        onEndChanged:if(visible)requestPaint()
        onPaint:{
            const c=getContext("2d");c.reset()
            c.beginPath();c.moveTo(40,0)
            for(let j=25;j<end+406;j+=20)c.lineTo(40+15*Math.sin(j*35+fx.strike),j)
            c.lineTo(40,420+end)
            c.lineJoin="round"
            for(const i of [0,1,2]){
                c.lineWidth=[14,6,2.4][i];c.strokeStyle=["rgba(146,199,255,0.400)","#b8e8ff","white"][i];c.stroke()
            }
        }
    }
    Repeater {
        model:fx.storm===1?96:0
        Rectangle {
            required property int index
            width:.85;height:7+index%8;color:"#d6edfa";opacity:.42;rotation:14
            x:(index*119+1230-y*.24)%1152
            y:(index*497+fx.tick*(9+index%4))%800-380
        }
    }
    Repeater {
        model:fx.storm===2?35:0
        Rectangle {
            required property int index
            x:(index*173)%1152+Math.sin(index+fx.tick*.12)*2
            y:420-((fx.tick*1.1+index*145)%480)
            width:2;height:2;radius:1;color:"#fff4b2"
            opacity:.39+.28*Math.sin(fx.tick*.15+index)
        }
    }
    Repeater {
        model:game.curEnv===1 && game.elapsed>=0 && game.elapsed%180<32?30:0
        Rectangle {
            required property int index
            readonly property int age:game.elapsed%180
            readonly property int edge:game.st.edge||0
            x:(index%2?edge:1152-edge)+(index%2?-1:1)*(index%19+age*.53)
            y:170+index*67%158+age*age*.27
            width:3+index%7;height:width*.7;radius:1.5
            color:index%3?"#c5673d":"#ffb559";rotation:index*42+age*8;opacity:1-age/32
        }
    }
}
