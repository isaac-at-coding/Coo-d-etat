import QtQuick
Canvas {
    onPaint:{
        const c=getContext("2d")
        c.reset(); c.scale(width/40,height/40)
        c.fillStyle="#fffeee";c.strokeStyle="#212437";c.lineWidth=2.2
        c.beginPath();c.moveTo(2,9);c.quadraticCurveTo(9,15,19,10)
        c.bezierCurveTo(34,5,42,21,30,29);c.quadraticCurveTo(16,37,12,23)
        c.quadraticCurveTo(6,24,2,9);c.fill();c.stroke()
        c.fillStyle="#49543d";c.beginPath();c.arc(25,21,6,0,6.29);c.fill()
        c.fillStyle="#fff";c.beginPath();c.arc(27,17,2.4,0,6.29);c.fill()
        c.beginPath();c.arc(5,29,3.5,0,6.29);c.fill();c.stroke()
    }
}
