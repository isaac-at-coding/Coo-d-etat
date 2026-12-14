import QtQuick

// Coordinates are in the menu illustration's 1672 x 941 design space.
Item {
    id: bird
    required property bool dark
    required property bool live
    anchors.fill: parent
    property real glance: 0
    property real squint: 0
    property real lid: 0
    property real lift: 0
    onLiveChanged: if (!live) { blink.stop(); look.stop(); glance=0; squint=0; lid=0; lift=0 }

    Timer {
        running:bird.live; repeat:true
        interval:bird.dark?3440:1760
        onTriggered: {
            blink.start()
            interval=2600+Math.random()*3900
        }
    }
    SequentialAnimation {
        id:blink
        running:false
        NumberAnimation {target:bird;property:"lid";to:1;duration:65;easing.type:Easing.InQuad}
        PauseAnimation {duration:42}
        NumberAnimation {target:bird;property:"lid";to:0;duration:107;easing.type:Easing.OutQuad}
    }
    Timer {
        running:bird.live; repeat:true
        interval:bird.dark?1050:2750
        onTriggered: {
            look.start()
            interval=3450+Math.random()*4350
        }
    }
    SequentialAnimation {
        id:look
        NumberAnimation {target:bird;property:"glance";to:1;duration:95;easing.type:Easing.OutCubic}
        PauseAnimation {duration:350}
        NumberAnimation {target:bird;property:"glance";to:0;duration:116}
        NumberAnimation {target:bird;property:"squint";to:1;duration:126;easing.type:Easing.OutQuad}
        PauseAnimation {duration:285}
        NumberAnimation {target:bird;property:"squint";to:0;duration:236;easing.type:Easing.InOutSine}
    }
    Canvas {
        x:bird.dark?1162:382; y:bird.dark?525:520
        width:56; height:42
        visible:bird.live && (bird.lid>0 || bird.glance>0 || bird.squint>0)
        property real closure:bird.lid
        property real shift:bird.glance
        property real brow:bird.squint
        onClosureChanged:requestPaint()
        onShiftChanged:requestPaint()
        onBrowChanged:requestPaint()
        onVisibleChanged:if(visible) requestPaint()
        onPaint:{
            const c=getContext("2d")
            c.reset()
            c.save()
            c.translate(28,11)
            if(bird.dark) {c.rotate(.05); c.scale(-1,1)}
            c.beginPath()
            c.moveTo(-18.5,0);c.bezierCurveTo(-20,27,19,28,18.5,0);c.closePath()
            c.clip()
            const white=c.createLinearGradient(0,0,0,15)
            white.addColorStop(0,"#bcb8b8");white.addColorStop(.52,"#f9f8f5");white.addColorStop(1,"#fffdfa")
            c.fillStyle=white;c.fillRect(-21,0,42,25)
            c.save()
            c.translate(11-6*shift,1+3.4*shift);c.scale(1,1.34)
            c.fillStyle="#100e12";c.beginPath();c.arc(0,0,5.6,0,Math.PI*2);c.fill()
            c.restore()
            const close=closure*26
            const dip=7*brow*(1-closure)
            c.beginPath();c.moveTo(-21,-1);c.lineTo(-21,close*.68-1)
            c.quadraticCurveTo(0,close*1.38+dip*.43,21,close*.74+dip)
            c.lineTo(21,-2);c.closePath()
            c.fillStyle=bird.dark?"#63697c":"#b9b8c4";c.fill()
            c.strokeStyle="#141320";c.lineWidth=2.1;c.stroke()
            c.restore()
        }
    }

    // One rigid shoulder joint per bird. Cache the outline once and move
    // the wing as a unit so that the fingers stay around the grip.
    Canvas {
        id: wing
        x:bird.dark?1053:263; y:bird.dark?556:596
        width:bird.dark?110:166; height:bird.dark?147:118
        property url art:Qt.resolvedUrl("assets/menu.png")
        Component.onCompleted:loadImage(art)
        onImageLoaded:requestPaint()
        onPaint:{
            if(!isImageLoaded(art))return
            const c=getContext("2d")
            c.reset(); c.save(); c.translate(-x,-y)
            c.beginPath()
            if(bird.dark){
                c.moveTo(1142,635)
                c.lineTo(1138,624);c.quadraticCurveTo(1131,618,1121,607)
                c.lineTo(1117,592);c.quadraticCurveTo(1131,582,1111,568)
                c.lineTo(1108,564);c.lineTo(1086,564);c.lineTo(1086,568)
                c.quadraticCurveTo(1074,566,1078,581);c.lineTo(1084,581)
                c.quadraticCurveTo(1060,596,1068,605)
                c.quadraticCurveTo(1053,613,1062,632)
                c.quadraticCurveTo(1057,645,1072,654)
                c.quadraticCurveTo(1073,665,1085,668)
                c.quadraticCurveTo(1089,683,1106,683)
                c.quadraticCurveTo(1110,697,1155,695)
                c.quadraticCurveTo(1136,670,1142,635)
            }else{
                c.moveTo(285,638)
                c.quadraticCurveTo(318,588,358,610)
                c.quadraticCurveTo(372,618,374,643)
                c.quadraticCurveTo(387,660,419,667)
                c.quadraticCurveTo(426,682,400,686)
                c.quadraticCurveTo(397,698,376,698)
                c.quadraticCurveTo(357,714,323,701)
                c.quadraticCurveTo(286,696,280,677)
                c.quadraticCurveTo(269,656,285,638)
            }
            c.closePath();c.clip()
            c.drawImage(art,x,y,width,height,x,y,width,height)
            c.restore()
        }
        transform:Rotation {
            origin.x:bird.dark?88:55;origin.y:bird.dark?119:38
            angle:bird.lift*(bird.dark?1.55:-1.05)
        }
    }
    SequentialAnimation on lift {
        running:bird.live;loops:Animation.Infinite
        PauseAnimation {duration:bird.dark?2580:880}
        NumberAnimation {to:1;duration:620;easing.type:Easing.InOutSine}
        PauseAnimation {duration:175}
        NumberAnimation {to:0;duration:815;easing.type:Easing.InOutSine}
        PauseAnimation {duration:bird.dark?2520:1860}
    }
}
