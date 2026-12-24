import QtQuick

// A few birds far behind the board, on their way across the sky every now and then. Too small to be a squadron.
Item {
    id: far
    required property var game
    readonly property real time: game.frameNo/30
    Repeater {
        model: 3
        Canvas {
            id: gull
            required property int index
            readonly property real way: (far.time*(.017+.0012*index)+index*.031+.62)%1.35 // off the picture a quarter of the time
            visible: way<1.04
            width: 20-index*2; height: 9
            x: (way-.03)*far.width; y: far.height*(.17+.021*(index*2%3))+5*Math.sin(far.time*.6+index)
            opacity: .42
            transform: Scale { origin.y:5; yScale:Math.sin(far.time*.9+index*2)>-.2 ? .55+.45*Math.sin(far.time*7+index*1.7) : .8 }
            onPaint: {
                const c=getContext("2d"); c.reset()
                c.strokeStyle="#33405c"; c.lineWidth=1.7; c.lineCap="round"
                c.beginPath(); c.moveTo(1,2); c.quadraticCurveTo(width*.36,1,width/2,7); c.quadraticCurveTo(width*.64,1,width-1,2); c.stroke()
            }
        }
    }
}
