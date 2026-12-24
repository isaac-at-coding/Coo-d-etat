import QtQuick
import QtQuick.Controls

Item {
    id: hud
    required property var game
    required property var world
    readonly property var s: game.st
    readonly property int wind: s.wind || 0
    readonly property int strength: Math.min(4,Math.ceil(Math.abs(wind)/3))
    readonly property color navy: "#ee102d49"
    readonly property color gold: "#ffcb51"
    readonly property int slot: Math.max(26,Math.min(50,(width-126)/game.weapons.length))
    readonly property bool live: game.screen==="play"
    MouseArea {
        anchors.fill: parent
        id: pointer
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        hoverEnabled: game.targeting
        cursorShape: game.targeting ? Qt.CrossCursor : Qt.ArrowCursor
        onClicked: function(m) {
            if (!game.targeting) return
            if(m.button===Qt.RightButton) { game.choose(0); return }
            const x=Math.round((m.x-world.x)/world.scale)
            if(x>=0 && x<world.width) game.dropX=x
        }
        enabled: hud.live && !game.paused
        property real startX
        property real startY
        onPressed: function(m) {
            startX=(width/2-world.x+m.x)/world.scale
            startY=(height/2-world.y+m.y)/world.scale
        }
        onPositionChanged: function(m) {
            if(game.targeting || !pressed || world.scale*world.width<=width) return
            game.panX=startX-m.x/world.scale
            game.panY=startY-m.y/world.scale
            game.manual=true
        }
        onDoubleClicked: if(!game.targeting) { game.manual=false; game.zoom=1.55 }
        onWheel: function(e){game.changeZoom(e.angleDelta.y>0?.15:-.15)}
    }
    Item {
        visible: game.targeting && !game.paused
        anchors.fill: parent
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter; y:61
            radius:15; height:32; color:hud.navy; width:instruction.width+30
            Text { id:instruction; anchors.centerIn:parent; color:hud.gold; font.bold:true; font.pixelSize:14
                text:(game.reverseDrop?"←":"→")+"   Switch direction (R)     •     Click to drop     •     Esc to cancel" }
            MouseArea {anchors.fill:parent; cursorShape:Qt.PointingHandCursor; onClicked:game.reverseDrop=!game.reverseDrop}
        }
        Item {
            visible:pointer.containsMouse
            x:pointer.mouseX; y:pointer.mouseY
            Rectangle { x:-15;y:-15;width:30;height:30;radius:15;color:"#40ffbc23";border.width:2;border.color:"white" }
            Repeater {
                model:5
                Rectangle { x:(index-2)*22*world.scale-3;y:-3;width:6;height:6;radius:3;color:hud.gold;border.color:hud.navy }
            }
            Text {anchors.horizontalCenter:parent.horizontalCenter;y:-50;font.bold:true;font.pixelSize:28;color:hud.gold;style:Text.Outline;styleColor:hud.navy;text:game.reverseDrop?"←":"→"}
        }
    }
    Rectangle {
        visible: hud.live && !!hud.s.charging
        anchors.horizontalCenter:parent.horizontalCenter; y:62
        width:188; height:24; radius:12; color:hud.navy
        Rectangle {
            x:5; y:5; height:14; radius:7; width:Math.max(0,178*(hud.s.charge||0)/100)
            color:width>143?"#ff754e":width>75?hud.gold:"#64e5b2"
            Behavior on width {NumberAnimation {duration:34}}
        }
        Text {anchors.centerIn:parent;text:(hud.s.charge||0)+"%";font.bold:true;color:"white";style:Text.Outline;styleColor:"#17334a"}
    }
    // Lay out tags in screen pixels. Lift only labels whose rectangles intersect.
    Rectangle {
        readonly property var pickup:game.fr?.pickup
        visible:!!pickup && hud.live
        anchors.horizontalCenter:parent.horizontalCenter
        y:game.targeting?100:62
        height:30;width:message.implicitWidth+26;radius:15;color:hud.navy
        opacity:pickup?Math.min(1,(50-pickup.age)/10):0
        Text {
            id:message
            anchors.centerIn:parent
            readonly property var reward:parent.pickup
            text:reward?(game.names[reward.bird]||"")+"   "+["+25 health","+1 Airdroppings","+1 Fowlitzer   (B)","Mine!   Move!"][reward.reward]:""
            color:reward?.reward===3?"#ff9577":"#91efd6";font.bold:true;font.pixelSize:14
        }
    }
    Rectangle {
        visible:hud.live && hud.width>620
        x:14;y:58;height:25;width:hazard.width+20;radius:12;color:hud.navy
        Text {
            id:hazard;anchors.centerIn:parent
            readonly property int remaining:Math.ceil(-game.elapsed/30)
            readonly property int seconds:10-Math.floor((game.fr?.tick||0)%300/30)
            readonly property string eventName:["Rising tide","Crumbling cliffs","Earthquake"][game.curEnv]
            font.bold:true;font.pixelSize:12;color:remaining<=10?"#ffc86a":"#e5f6fc"
            text:(remaining>0?"Sudden death  "+Math.floor(remaining/60)+":"+game.pad2(remaining%60):eventName)+
                 (hud.s.weather?"    •    "+(hud.s.weather===1?"Lightning":"Heat")+"  "+seconds+"s":"")
        }
    }
    Rectangle {
        anchors.centerIn:parent;color:hud.navy;radius:18;width:alertText.width+38;height:52
        visible:hud.live && game.elapsed>=0 && game.elapsed<75
        opacity:Math.min(1,(75-game.elapsed)/18)
        Text {id:alertText;anchors.centerIn:parent;font.bold:true;font.pixelSize:19;color:hud.gold;text:"SUDDEN DEATH    •    "+hazard.eventName}
    }
    Rectangle {
        visible:hud.live && game.networkDuel && !!game.fr?.waiting
        anchors.fill:parent;z:30;color:"#88152e46"
        MouseArea {anchors.fill:parent}
        Rectangle {
            anchors.centerIn:parent;color:hud.navy;radius:24;width:Math.min(518,hud.width-16);height:222
            Column {
                anchors.centerIn:parent;spacing:15;width:parent.width-48
                Text {text:"Logos Delivery";font.pixelSize:23;font.bold:true;color:hud.gold}
                Text {text:game.fr?.waiting||"";color:"white";width:parent.width;wrapMode:Text.Wrap}
                Rectangle {
                    visible:!!game.info?.invite && !game.fr?.closed;width:parent.width;height:40;radius:9;color:"#e6f1f6"
                    TextInput {
                        id:invite;anchors.fill:parent;anchors.margins:9;readOnly:true;selectByMouse:true
                        text:game.info?.invite||"";font.pixelSize:14;color:hud.navy;clip:true
                    }
                }
                Row {
                    spacing:24
                    Text {visible:!!game.info?.invite && !game.fr?.closed;text:"Copy invite";color:hud.gold;font.bold:true
                        MouseArea {anchors.fill:parent;cursorShape:Qt.PointingHandCursor;onClicked:{invite.selectAll();invite.copy()}}}
                    Text {text:game.fr?.closed?"Main menu":"Leave";color:"white";font.bold:true
                        MouseArea {anchors.fill:parent;cursorShape:Qt.PointingHandCursor;onClicked:game.giveUp()}}
                }
            }
        }
    }
    FontMetrics { id: metrics; font.bold:true; font.pixelSize:hud.width<950?10:11 }
    // Keep one measurement per bird across camera and physics updates.
    property var labelWidths: []
    function labelWidth(i,label) {
        const size=metrics.font.pixelSize
        const cached=labelWidths[i]
        if(cached && cached.size===size && cached.label===label) return cached.width
        const widthPx=Math.ceil(metrics.advanceWidth(label))+16
        labelWidths[i]={size:size,label:label,width:widthPx}
        return widthPx
    }
    readonly property var tags: {
        const birds=game.fr ? game.fr.pigeons || [] : []
        const result=[]
        for (let i=0; i<birds.length; ++i) {
            const p=birds[i], cx=world.x+p.x*world.scale
            const label=(game.names[i]||"")+"  "+p.hp+(p.sheltered?"  •  Sheltered":"")
            const w=labelWidth(i,label)
            const x=Math.max(2,Math.min(width-w-2,cx-w/2))
            let y=world.y+(p.y-30)*world.scale-21
            const show=p.alive && !p.inRocket && cx>=0 && cx<=width
            if(show) {
                for(let j=0;j<result.length;++j) {
                    const b=result[j]
                    if(b.show && x < b.x+b.w+3 && b.x < x+w+3 && Math.abs(y-b.y)<21){
                        y=b.y-22; j=-1
                    }
                }
            }
            result.push({x:x,y:y,w:w,label:label,show:show,team:p.team})
        }
        return result
    }
    Repeater {
        model: hud.tags.length
        Rectangle {
            readonly property var modelData: hud.tags[index] || ({x:0,y:0,w:0,show:false,label:""})
            required property int index
            readonly property bool current: index===hud.s.activePigeon
            visible: modelData.show
            // Aiming steeply, the crosshair is behind the own name.
            opacity: current && game.myTurn && Math.abs(Math.sin((game.fr?.pigeons?.[index]?.aim||0)*Math.PI/180))>.7 ? .3 : 1
            Behavior on opacity { NumberAnimation {duration:120} }
            x:modelData.x; y:modelData.y
            width:modelData.w; height:18; radius:9
            color: modelData.team===0 ? "#09657c":"#914729"
            border.width: current?2:1; border.color: current?hud.gold:"#88ffffff"
            Text {
                id: tag; anchors.centerIn: parent
                text: modelData.label
                font:metrics.font; color: "white"
            }
            // Nothing to show yet: the player at the other end is making up their mind.
            Rectangle {
                visible: parent.current && game.rivalThinking
                x:parent.width+4; width:32; height:18; radius:9; color:hud.navy; border.color:"#88ffffff"
                Row {
                    anchors.centerIn:parent; spacing:3
                    Repeater {
                        model:3
                        Rectangle {
                            id:dot
                            required property int index
                            width:4; height:4; radius:2; color:"white"
                            SequentialAnimation on opacity {
                                running:game.rivalThinking && hud.live; loops:Animation.Infinite
                                PauseAnimation { duration:dot.index*180 }
                                NumberAnimation { to:.2; duration:260 }
                                NumberAnimation { to:1; duration:260 }
                                PauseAnimation { duration:(2-dot.index)*180 }
                            }
                        }
                    }
                }
            }
            Text {
                visible: parent.current; anchors.horizontalCenter: parent.horizontalCenter; y:-28
                text:"▼"; color:hud.gold; style:Text.Outline; styleColor:"#142c45"; font.pixelSize:23
                SequentialAnimation on y {
                    running: index===hud.s.activePigeon && hud.live && !game.paused; loops:Animation.Infinite
                    NumberAnimation {from:-32;to:-26;duration:450;easing.type:Easing.InOutSine}
                    NumberAnimation {from:-26;to:-32;duration:450;easing.type:Easing.InOutSine}
                }
            }
        }
    }
    Banter { anchors.fill:parent; game:hud.game; world:hud.world; tags:hud.tags }
    component ControlChip: Rectangle {
        id: chip
        property string label
        property string hint: label
        property bool muted:false
        ToolTip.visible:area.containsMouse
        ToolTip.delay:450
        ToolTip.text:hint
        Rectangle {visible:chip.muted; anchors.centerIn:parent; width:25; height:3; rotation:-45; color:"#ff916e"; z:2}
        signal tapped()
        height: 36; width: 36; radius: 18
        color: area.containsMouse? "#275379":hud.navy
        border.color: "#90ffffff"
        property alias down: area.pressed
        Text { anchors.centerIn: parent; color:"white"; text:chip.label; font.bold:true; font.pixelSize:chip.label==="SFX"?12:18 }
        MouseArea {
            id:area; anchors.fill:parent; hoverEnabled:true
            cursorShape:Qt.PointingHandCursor
            onClicked:chip.tapped()
        }
    }
    Rectangle {
        x:14; y:14; width:105; height:38; radius:19; color:hud.navy
        Canvas {
            width:49; height:36; x:3; y:1
            property real wave: 0
            onWaveChanged: requestPaint()
            Connections { target:hud; function onWindChanged(){ feather.requestPaint() } }
            id: feather
            NumberAnimation on wave {
                running: hud.live && !game.paused && hud.strength>0
                loops: Animation.Infinite; from:0; to:6.283
                duration: 1500-hud.strength*257
            }
            onPaint: {
                const c=getContext("2d"); c.reset()
                c.translate(hud.wind>0?9:40,12)
                if(hud.wind>0)c.scale(-1,1)
                c.lineWidth=3; c.strokeStyle="#dca46c"; c.beginPath();c.moveTo(2,-7);c.lineTo(-4,20);c.stroke()
                c.rotate(-.43+.135*hud.strength+.043*hud.strength*Math.sin(wave))
                c.fillStyle="#fff7dc"; c.beginPath(); c.moveTo(0,0)
                c.bezierCurveTo(-9,-10,-23,-8,-35,2);c.quadraticCurveTo(-27,8,-20,7)
                c.lineTo(-15,4);c.lineTo(-17,7);c.quadraticCurveTo(-7,7,0,0);c.fill()
                c.strokeStyle="#7e9fb1"; c.lineWidth=1;c.beginPath();c.moveTo(0,0);c.lineTo(-30,2);c.stroke()
            }
        }
        Text { x:54; anchors.verticalCenter:parent.verticalCenter; color:"white"; font.bold:true; font.pixelSize:15
            text:hud.wind===0?"Calm":(hud.wind<0?"← ":"→ ")+Math.abs(hud.wind) }
    }
    Rectangle {
        anchors.horizontalCenter:parent.horizontalCenter; y:14
        width: turn.implicitWidth+34; height:38; radius:19; color:hud.navy
        Text {
            id:turn; anchors.centerIn:parent; font.bold:true; font.pixelSize:hud.width<620?11:15
            color:hud.s.turnSec<=5?hud.gold:"white"
            text:hud.s.phase===4?"RETREAT    "+hud.s.turnSec+"s":hud.s.phase===3?"Verifying match…":game.rivalThinking?"RIVAL TURN":(game.localDuel?(hud.s.activeTeam===1?"THE JUNTA":"THE ESTABLISHMENT"):game.rivalTurn?"RIVAL TURN":"YOUR TURN")+"    "+(hud.s.turnSec||0)+"s"
        }
    }
    Row {
        anchors.right:parent.right; anchors.rightMargin:14; y:14; spacing:5
        visible:hud.live
        ControlChip { label:"♫"; muted:!game.music; hint:game.music?"Mute music":"Enable music"; onTapped:game.music=!game.music }
        ControlChip { label:"SFX"; muted:!game.sounds; hint:game.sounds?"Mute effects":"Enable effects"; onTapped:game.sounds=!game.sounds }
        ControlChip { label:"−"; hint:"Zoom out"; visible:hud.width>600; onTapped:game.changeZoom(-.25) }
        ControlChip { label:game.manual?"◎":"⌖"; hint:"Overview / follow"; onTapped:{game.zoom=game.manual||game.zoom===1?1.55:1; game.manual=false} }
        ControlChip { label:"+"; hint:"Zoom in"; visible:hud.width>600; onTapped:game.changeZoom(.25) }
    }
    Rectangle {
        visible:hud.live
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom:parent.bottom; anchors.bottomMargin:16
        width:game.weapons.length*hud.slot+12; height:hud.slot+12; radius:16; color:hud.navy; border.color:"#88ffffff"
        Row {
            anchors.centerIn:parent
            Repeater {
                model:game.weapons
                Item {
                    required property int index
                    required property var modelData
                    width:hud.slot; height:width
                    readonly property int ammo:modelData.ammoKey?((game.planning?game.fr.next.ammo:hud.s)[modelData.ammoKey]||0):-1
                    readonly property bool picked: game.planning?game.planItem===index:game.selected===index
                    opacity:ammo===0 || (!game.planning && ((index===4 && hud.s.planted) || (hud.s.secondShot && !picked))) ? .4:1
                    Rectangle {
                        anchors.fill:parent; anchors.margins:2; radius:10
                        color:parent.picked?"#f6b137":hit.containsMouse?"#416884":"#254560"
                        border.color:parent.picked?"#fff1a9":"#50718b"
                        Loader {
                            active:index===0
                            anchors.centerIn:parent
                            rotation:-32;scale:parent.width/36
                            sourceComponent:Item {HandItem {kind:0;x:-7;iconOnly:true}}
                        }
                        Loader {active:index===5 || (index>=7 && index<=9);anchors.centerIn:parent;width:parent.width*.76;height:width;sourceComponent:ToolIcon {slot:index} }
                        Image { anchors.centerIn:parent; width:parent.width*.73; height:width; mipmap:true; source:modelData.icon }
                        Text { x:3; y:1; text:index===9?"X":index===10?"B":index+1; font.pixelSize:11; font.bold:true; color:"white"; style:Text.Outline;styleColor:"#102739" }
                        Text { anchors.right:parent.right;anchors.bottom:parent.bottom;anchors.margins:3
                            text:parent.parent.ammo; visible:parent.parent.ammo>=0; font.pixelSize:11; color:"white";font.bold:true;style:Text.Outline;styleColor:"#102739" }
                    }
                    MouseArea {
                        id:hit; anchors.fill:parent; hoverEnabled:true
                        cursorShape:Qt.PointingHandCursor
                        onClicked:game.choose(index)
                    }
                    Rectangle {
                        visible:hit.containsMouse && !parent.picked && !game.paused && game.myTurn && !hud.s.charging
                        anchors.bottom:parent.top; anchors.bottomMargin:36; anchors.horizontalCenter:parent.horizontalCenter
                        color:hud.navy; radius:8; width:hintText.implicitWidth+12; height:20
                        Text { id:hintText; anchors.centerIn:parent; text:index===10 && !hud.s.fowlitzerAmmo?"FOWLITZER  •  Crates only":modelData.name; color:hud.gold; font.pixelSize:11; font.bold:true }
                    }
                }
            }
        }
        Rectangle {
            visible: !(game.networkDuel && game.rivalTurn && game.nothingToWind)
            anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom:parent.top; anchors.bottomMargin:5
            width: selection.implicitWidth+20; height:23; radius:11; color:hud.navy
            Text {
                id:selection; anchors.centerIn:parent; color:"white";font.bold:true;font.pixelSize:11
                text:game.finishHeld?"HOLD TO END THE TURN":!game.mayFinish && !game.myTurn && !game.nothingToWind && !hud.s.charging && hud.s.phase!==3 && hud.s.turns<5?(game.kFast?"FAST-FORWARD":"Hold Space to fast-forward"):hud.s.phase===4?"MOVE OR FLAP"+(game.mayFinish?"   •   E ends the turn":""):hud.s.secondShot?"SHOTGUN   •   One shot left":game.selected===4 && hud.s.planted?"MINE PLANTED   •   Choose another item":game.selected===9?"WING SLAP   •   Face a nearby bird and press Space":game.selected===10?"FOWLITZER   •   Fires backwards":game.selected===7?(hud.s.hookX>=0?"HOOK   •   A/D swing   W/S reel   Space release":"HOOK   •   Aim at terrain and press Space"):game.selected===8?"PECK   •   Hold Space   •   "+(hud.s.peckLeft||0)+" left":game.weapons[game.selected].name+([1,3].includes(game.selected)?"    "+hud.s.fuseSec+"s":"")
            }
        }
    }
    ControlChip {
        visible:hud.live; label:"?"; hint:"Quick guide (H)"
        anchors.right:parent.right; anchors.bottom:parent.bottom; anchors.margins:18
        onTapped:{game.guide=true;game.paused=true}
    }
    // What time does next: the own turn can be ended, everything else wound forward.
    ControlChip {
        id: clock
        visible:hud.live && !game.fr?.waiting && !hud.s.charging && hud.s.phase!==3
        anchors.right:parent.right; anchors.bottom:parent.bottom; anchors.rightMargin:18; anchors.bottomMargin:62
        label:game.mayFinish?"E":"»"
        hint:game.mayFinish?"End turn (hold E)":"Fast-forward (hold Space)"
        border.color:game.kFast && !game.mayFinish?hud.gold:"#90ffffff"
        opacity:game.mayFinish || !game.nothingToWind?1:.45
        onDownChanged:{ if(game.mayFinish || !down) game.finishKey(down); game.kFast=down && !game.mayFinish }
        Rectangle {
            anchors.centerIn:parent; z:-1; radius:width/2; height:width
            width:game.finishHeld?52:36; color:hud.gold
            Behavior on width { NumberAnimation {duration:game.finishHeld?600:90} }
        }
    }
    Rectangle {
        visible:game.paused && hud.live; anchors.fill:parent; color:"#88102742"
        MouseArea { anchors.fill:parent; onClicked:game.paused=false }
        Rectangle {
            anchors.centerIn:parent; width:Math.min(445,hud.width-24); height:sheet.implicitHeight+44
            color:"#122f4c";radius:22; border.color:"#709dbd"
            MouseArea {anchors.fill:parent}
            Column {
                id:sheet; anchors.centerIn:parent; width:parent.width-48; spacing:12
                Text {text:game.guide?"Quick guide":game.networkDuel?"Online match":"Paused";font.pixelSize:25;font.bold:true;color:"#fff6d9"}
                Text {visible:game.networkDuel;text:"The turn timer keeps running online.";color:hud.gold;font.pixelSize:15}
                Repeater {
                    model:game.guide?["Walk|A / D   or   ← / →","Aim|W / S   or   ↑ / ↓","Flap|Z   or   Enter","Choose item|1–9   or   click","Cycle   /   fuse|Q   /   F","Charge and release|Space","Fast-forward   •   while watching|hold Space","End turn|hold E   •   tap in retreat","Hook|8   •   Space attach / release","Reel   /   swing|W S   /   A D","Peck|9   •   hold Space","Wing Slap|X   •   Space","Fowlitzer|B   •   crate only, fires backwards","Mine|5   •   one per turn","Pan   /   zoom|Drag   /   scroll","Overview   /   follow|0   /   C","Pause menu|P   /   Esc"]:[]
                    Item {
                        required property string modelData
                        width:sheet.width; height:16
                        Text { text:modelData.split("|")[0]; color:"white"; font.pixelSize:14 }
                        Text { anchors.right:parent.right; text:modelData.split("|")[1]; color:hud.gold;font.bold:true;font.pixelSize:14 }
                    }
                }
                MenuAction {
                    width:parent.width
                    primary:true
                    label:"Resume"
                    onTapped:game.paused=false
                }
                MenuAction {
                    visible:!game.guide
                    width:parent.width
                    label:"Surrender"
                    onTapped:{game.paused=false;game.giveUp()}
                }
            }
        }
    }
}
