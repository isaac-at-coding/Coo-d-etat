import QtQuick

// A single 100-unit rig. Feet are at 95, the wing pivots at the shoulder.
Item {
    id: bird
    property bool dark:false
    property bool flying:false
    property bool walking:false
    property bool riding:false
    property bool blink:false
    property real glance:0
    property real clock:0
    property bool mirrored:false
    property real lean:0
    property real slap:0
    property bool gripping:false
    property real aim:0

    property bool tucked:false
    onDarkChanged: { body.requestPaint(); wing.requestPaint() }
    Item {
        width:100;height:100
        anchors.centerIn:parent
        scale:bird.width/100
        transform:Scale {origin.x:50;xScale:bird.mirrored?-1:1}
        Repeater {
            model:2
            Item {
                visible:!bird.riding
                x:46+index*14; y:80
                rotation:bird.flying?36:bird.walking?Math.sin(bird.clock*.55)*27*(index?1:-1):0
                Rectangle {width:5;height:14;radius:2;color:"#ef9a30";border.color:"#4f3340";border.width:1.4}
                Rectangle {x:-3;y:10;width:16;height:6;radius:3;color:"#ffbd3b";border.color:"#462c3a";border.width:1.5}
            }
        }
        Item {
            width:100;height:100
            y:bird.walking?-2*Math.abs(Math.cos(bird.clock*.55)):0
            transform:Rotation {origin.x:48;origin.y:72;angle:bird.lean}
            Canvas {
                id:body
                width:200;height:200;scale:.5;transformOrigin:Item.TopLeft
                onPaint:{
                    const c=getContext("2d"); c.reset();c.scale(2,2)
                    const d=bird.dark
                    c.lineJoin="round"; c.lineCap="round"
                    function paint(fill,stroke,w) {
                        c.fillStyle=fill; c.fill()
                        if(stroke){ c.strokeStyle=stroke;c.lineWidth=w*.8;c.stroke() }
                    }
                    const ink="#202039"
                    for(let i=0;i<3;i++){
                        c.beginPath();c.moveTo(39,57+i*4)
                        c.quadraticCurveTo(25,63,3+i*3,78+i*4)
                        c.quadraticCurveTo(0,86+i*3,45,75+i*3)
                        paint(d?"#484963":"#9092ac",ink,2)
                    }
                    const coat=c.createLinearGradient(38,15,68,86)
                    coat.addColorStop(0,d?"#89899f":"#dfdeeb")
                    coat.addColorStop(.43,d?"#52536d":"#a5a7bf")
                    coat.addColorStop(.76,d?"#676981":"#c3c3d3")
                    coat.addColorStop(1,d?"#34374f":"#737992")
                    c.beginPath(); c.moveTo(21,71)
                    c.bezierCurveTo(24,59,42,53,45,34)
                    c.bezierCurveTo(47,10,79,10,82,29)
                    c.bezierCurveTo(82,37,78,41,84,52)
                    c.bezierCurveTo(98,78,65,94,38,84)
                    c.quadraticCurveTo(25,80,21,71); c.closePath()
                    paint(coat,ink,2.7)
                    if(!d){
                        const collar=c.createLinearGradient(61,34,59,58)
                        collar.addColorStop(0,"rgba(80,201,209,.06)")
                        collar.addColorStop(.42,"#49bdc4")
                        collar.addColorStop(.8,"#9d68b4")
                        collar.addColorStop(1,"#8061a3")
                        c.beginPath();c.moveTo(45,33); c.quadraticCurveTo(62,45,79,36)
                        c.lineTo(83,53)
                        for(let i=83;i>41;i-=7)c.quadraticCurveTo(i-4,61-(83-i)*.2,i-7,52-(83-i)*.24)
                        c.closePath();paint(collar)
                    }
                    if(bird.riding){
                        const bill=d?"#ffc541":"#d1cbb4"
                        c.beginPath();c.moveTo(78,32);c.lineTo(94,30);c.lineTo(90,48);c.quadraticCurveTo(76,47,78,32)
                        paint("#4d172d",ink,2)
                        c.beginPath();c.moveTo(81,44);c.quadraticCurveTo(85,37,90,46);paint("#ff8291")
                        c.beginPath();c.moveTo(77,33);c.quadraticCurveTo(86,23,97,32);c.lineTo(78,35);paint(bill,ink,2)
                        c.beginPath();c.moveTo(78,42);c.lineTo(94,48);c.quadraticCurveTo(82,52,78,42);paint(bill,ink,2)
                        c.beginPath();c.arc(66,31,7.6,0,Math.PI*2);paint("#fffef6",ink,2)
                    } else {
                    c.beginPath();c.moveTo(77,34);c.quadraticCurveTo(88,28,93,42)
                    c.lineTo(86,39);c.quadraticCurveTo(80,44,77,34)
                    paint(d?"#ffc541":"#d1cbb4",ink,2)
                    c.beginPath();c.moveTo(59,26);c.bezierCurveTo(60,40,74,39,74,27);c.closePath()
                    paint("#fffef6",ink,1.8)
                    c.beginPath(); c.moveTo(56,25);c.lineTo(76,d?29:26);c.strokeStyle=ink;c.lineWidth=2.4;c.stroke()
                    }
                    if(d){
                        c.beginPath();c.moveTo(42,25);c.bezierCurveTo(36,9,58,3,77,10)
                        c.bezierCurveTo(89,13,89,21,82,24); c.quadraticCurveTo(60,18,42,25)
                        const cap=c.createLinearGradient(55,8,55,26)
                        cap.addColorStop(0,"#eb3749");cap.addColorStop(1,"#860f32");paint(cap,ink,2.5)
                        c.beginPath();c.moveTo(44,24);c.quadraticCurveTo(65,18,81,24)
                        c.lineWidth=3.2;c.strokeStyle=ink;c.stroke()
                        c.beginPath();c.moveTo(71,21);c.lineTo(61,19);c.lineTo(57,16);c.lineTo(62,16)
                        c.lineTo(55,11);c.lineTo(63,13);c.lineTo(59,9)
                        c.bezierCurveTo(68,11,73,15,71,21);paint("#ffda58","#774524",.75)
                        c.beginPath(); c.moveTo(62,14);c.lineTo(70,19)
                        c.strokeStyle="#c28725"; c.lineWidth=.85; c.stroke()
                    }
                }
            }
            Rectangle {x:bird.riding?67:68+bird.glance;y:bird.riding?28:27;width:bird.riding?4:5;height:bird.riding?5:6;radius:3;color:"#15192b";visible:!bird.blink}
            Rectangle {visible:bird.blink;x:58;y:27;width:17;height:11;radius:5;color:bird.dark?"#61637b":"#afb3c8"
                Rectangle {x:1;y:5;width:15;height:2.6;color:"#202039";radius:2}
            }
            Canvas {
                id:wing; width:200;height:200;scale:.5;transformOrigin:Item.TopLeft
                // Ease the recovery stroke and fold the wing on the way up.
                readonly property real strokePhase:bird.flying?bird.clock*.47:0
                readonly property real lift:Math.sin(strokePhase+.22*Math.cos(strokePhase))
                readonly property real fold:Math.max(0,Math.cos(strokePhase))
                transform:[
                    Scale {origin.x:54;origin.y:55;xScale:bird.slap>0?1+.68*bird.slap:bird.flying?1.29-.30*wing.fold:bird.gripping?.64:1;yScale:bird.flying?1.03-.20*wing.fold:1},
                    Rotation {origin.x:54;origin.y:55;angle:bird.slap>0?-157*bird.slap:bird.flying?38+wing.lift*65:bird.tucked?-25:bird.gripping?-58:bird.walking?Math.cos(bird.clock*.55)*6:0}
                ]
                onPaint:{
                    const c=getContext("2d");c.reset();c.scale(2,2)
                    let grad=c.createLinearGradient(55,48,34,79)
                    grad.addColorStop(0,bird.dark?"#9796ae":"#dcdeed")
                    grad.addColorStop(1,bird.dark?"#43435c":"#8486a1")
                    c.beginPath();c.moveTo(56,48);c.bezierCurveTo(43,42,31,58,14,73)
                    c.quadraticCurveTo(10,78,30,75); c.quadraticCurveTo(31,82,52,74)
                    c.bezierCurveTo(69,68,67,51,56,48)
                    c.fillStyle=grad;c.fill();c.strokeStyle="#27253d";c.lineWidth=1.38;c.stroke()
                    c.lineWidth=.96;c.strokeStyle="#45465d"
                    for(let i=0;i<3;i++){
                        c.beginPath();c.moveTo(32+i*7,60-i*2);c.quadraticCurveTo(34+i*7,71-i*2,45+i*7,67-i*2);c.stroke()
                    }
                }
            }
        }
    }
}
