import QtQuick
// Local origin is the simulation's launch point. The unrotated barrel faces right.
Item {
    id: prop
    required property int kind
    property bool dark:false
    property bool raised:false
    property bool iconOnly:false
    property real recoil:0
    property real follow:0
    readonly property bool lob:kind===1 || kind===3
    readonly property bool tube:kind===0
    Item {
        x:-(prop.tube?4.5:6)*prop.recoil
        visible:!prop.lob
        Rectangle {
            x:-6; y:-2.6; width:23;height:5.2;radius:1
            border.color:"#242238";border.width:.65;color:prop.tube?"#495546":"#97502e"
        }
        Rectangle {
            x:prop.tube?-5:3; y:-height/2;width:prop.tube?25:17;height:prop.tube?5.3:3.5
            border.color:"#182334";border.width:.65;radius:.6
            gradient:Gradient {
                GradientStop {position:0;color:prop.tube?"#a9b666":"#99acbf"}
                GradientStop {position:1;color:prop.tube?"#414a2c":"#233545"}
            }
        }
        Rectangle {visible:prop.tube;x:-7;y:-3.9;width:3.6;height:7.8;radius:.8;color:"#33394a";border.width:.6;border.color:"#151928"}
        Rectangle {x:18.6;y:-height/2;width:2;height:prop.tube?6.5:4.4;radius:.5;color:"#293345";border.color:"#151928";border.width:.5}
        Rectangle {x:5;y:-3.5;width:2;height:7;color:"#b37a36";radius:.4;visible:prop.tube}
    }
    Item {
        x:prop.lob?0:-(prop.tube?4.5:6)*prop.recoil
        visible:!prop.iconOnly
        rotation: prop.lob ? (prop.raised?-25:0)-prop.follow*48 : 0
        Behavior on rotation { NumberAnimation {duration:115;easing.type:Easing.OutQuad} }
        Image {
            visible:prop.lob && prop.follow===0
            width:8;height:8;x:10;y:-5;source:prop.lob?(prop.kind===1?"assets/hud/grenade.png":"assets/hud/cluster.png"):""
            mipmap:true
        }
        Rectangle {x:1;y:.1; width:prop.lob?13:10.8;height:4.6;radius:2.3;rotation:-13
            color:prop.dark?"#65637c":"#abb1ca";border.color:"#36314c";border.width:.52;antialiasing:true
            Repeater {model:2;Rectangle {x:6+index*1.8;y:1;width:.44;height:2;rotation:14;color:"#575674"}}
        }
    }
}
