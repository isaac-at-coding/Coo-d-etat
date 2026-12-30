import QtQuick
Item {
    required property real tick
    required property bool landed
    Canvas {
        id: chute
        x:-15;y:-39;width:30;height:28
        visible:!landed
        rotation:Math.sin(tick*.12)*8;transformOrigin:Item.Bottom
        onPaint:{
            const c=getContext("2d");c.reset()
            c.strokeStyle="#15293b";c.lineWidth=.9
            for(let j=0;j<4;j++){
                c.beginPath();c.moveTo(1+j*9.3,14);c.lineTo(9+j*4,28);c.stroke()
            }
            c.beginPath();c.moveTo(1,15);c.bezierCurveTo(1,-4,29,-4,29,15)
            for(let i=3;i>0;--i) c.quadraticCurveTo(1+(i-.5)*9.33,11,1+(i-1)*9.33,15)
            c.fillStyle="#ed5738";c.fill();c.stroke()
            c.fillStyle="#fff3c9";c.beginPath();c.moveTo(10.3,14);c.quadraticCurveTo(15,-11,19.7,14);c.quadraticCurveTo(15,11,10.3,14);c.fill()
        }
    }
    Rectangle {
        x:-8;y:-13;width:16;height:13;radius:1.4;color:"#be672c";border.width:1;border.color:"#452d26"
        Rectangle {x:1;y:1;width:14;height:2;color:"#ffca71"}
        Rectangle {anchors.centerIn:parent;width:14;height:2;rotation:-33;color:"#f6b457"}
        Text {anchors.centerIn:parent;text:"?";font.bold:true;font.pixelSize:10;color:"white";style:Text.Outline;styleColor:"#624124"}
    }
}
