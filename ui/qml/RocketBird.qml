import QtQuick
Item {
    id: ride
    property bool dark:false
    property real size:32
    property real tick:0
    readonly property real pulse:Math.sin(ride.tick*1.86)+.45*Math.sin(ride.tick*.81)
    Item {
        scale:ride.size/32
        Rectangle { antialiasing:true; x:-12-width; y:-2; width:15+ride.pulse*2.2; height:4; radius:2; color:"#ff9039";rotation:Math.sin(ride.tick)*7 }
        Rectangle { antialiasing:true; x:-12-width; y:-1; width:9+ride.pulse; height:2; radius:1; color:"#ffeb70" }
        Rectangle { antialiasing:true; x:-15; y:-6; width:6; height:12; radius:1; color:"#bc3645";border.width:.65;border.color:"#282239" }
        Rectangle { antialiasing:true; x:-17; y:-4; width:36; height:8; radius:4; border.width:.7;border.color:"#142736"
            gradient:Gradient {
                GradientStop {position:0;color:"#fffceb"}
                GradientStop {position:.45;color:"#abb9c9"}
                GradientStop {position:1;color:"#515a72"}
            }
            Rectangle {antialiasing:true;x:24;width:12;height:8;radius:4;color:"#e24446";border.width:.7;border.color:"#482233"}
            Rectangle {antialiasing:true;x:9;width:3;height:8;color:"#34455b"}
        }
    }
    FlockBird {width:ride.size;height:width;x:-width/2;y:-height*.96;dark:ride.dark;riding:true;lean:13+ride.pulse*1.8;tucked:true}
}
