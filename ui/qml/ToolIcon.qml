import QtQuick
Item {
    id:icon
    required property int slot
    Loader {active:icon.slot===10;anchors.fill:parent;rotation:-33;sourceComponent:Dropping{}}
    Repeater {
        model:icon.slot===5?3:0
        FlockBird {
            width:icon.width*.56;height:width
            x:(index-1)*icon.width*.29+icon.width*.22
            y:icon.height*(index===1?.02:.37)
            flying:true;clock:1;dark:index===0
        }
    }
    Canvas {
        width:120;height:120;scale:icon.width/width;transformOrigin:Item.TopLeft
        visible:icon.slot>=7 && icon.slot<=9
        onPaint:{
            const c=getContext("2d");c.reset();c.scale(3,3)
            c.lineJoin="round"; c.lineCap="round"
            const ink="#121d30"
            function coat(light,shadow){
                let g=c.createLinearGradient(8,7,24,33)
                g.addColorStop(0,light);g.addColorStop(1,shadow)
                c.fillStyle=g;c.fill();c.strokeStyle=ink;c.lineWidth=1.8;c.stroke()
            }
            if(icon.slot===7){
                for(const pass of [0,1,2]){
                    c.strokeStyle=[ink,"#9db0c3","#f5fbff"][pass]; c.lineWidth=[8,4.6,1.5][pass]
                    c.beginPath();c.moveTo(13,11);c.lineTo(27,25)
                    c.bezierCurveTo(37,39,6,41,10,23);c.stroke()
                    c.beginPath();c.arc(10,8,4,0,6.29);c.stroke()
                }
                c.beginPath();c.moveTo(5,26);c.lineTo(9,17);c.lineTo(16,25);c.closePath();coat("white","#8e9daf")
                for(let i=0;i<3;i++){
                    c.beginPath();c.moveTo(11+i*2.7,17+i*2.7);c.lineTo(19+i*2.7,10+i*2.7)
                    c.strokeStyle=ink;c.lineWidth=5;c.stroke();c.strokeStyle="#ffb330";c.lineWidth=3;c.stroke()
                }
            }else if(icon.slot===8){
                c.beginPath();c.moveTo(2,30);c.bezierCurveTo(3,-1,28,1,27,19);c.lineTo(19,33);c.closePath();coat("#efedfb","#7776a3")
                c.fillStyle="#56b9c0";c.beginPath();c.moveTo(5,21);c.lineTo(17,28);c.lineTo(9,27);c.lineTo(13,30);c.lineTo(4,27);c.fill()
                c.beginPath();c.moveTo(22,17);c.quadraticCurveTo(35,16,36,32);c.lineTo(19,24);c.closePath();coat("#fff0a2","#ed891b")
                c.beginPath();c.arc(18,15,5,0,6.29);coat("white","#ccddef")
                c.beginPath();c.arc(20,16,2.8,0,6.29);c.fillStyle=ink;c.fill()
                c.beginPath();c.moveTo(12,10);c.lineTo(24,15);c.lineWidth=3;c.stroke()
                c.strokeStyle="#fff299";c.lineWidth=2.3
                c.beginPath();c.moveTo(30,33);c.lineTo(25,36);c.moveTo(34,14);c.lineTo(37,9);c.stroke()
            }else if(icon.slot===9){
                c.beginPath();c.moveTo(6,32);c.quadraticCurveTo(0,19,15,12)
                for(let i=0;i<3;i++){
                    const y=12+i*8
                    c.bezierCurveTo(38,y-14,42,y-5,24,y+3)
                }
                c.quadraticCurveTo(11,39,6,32);coat("#fcf9ff","#8987b0")
                c.beginPath();c.moveTo(9,21);c.quadraticCurveTo(25,10,19,22);c.quadraticCurveTo(28,20,16,29);c.strokeStyle="#66628c";c.stroke()
                c.strokeStyle="#ffce52";c.beginPath();c.moveTo(5,14);c.lineTo(2,9);c.moveTo(10,10);c.lineTo(10,4);c.stroke()
            }
        }
    }
}
