import QtQuick
import QtQuick.Controls

Item {
    id: menu
    required property var host
    property bool options: false
    property bool animateScene: true
    readonly property bool live: visible && animateScene && !options && !host.configuring && host.activeNow
    readonly property bool ready: host.screen === "start"
    property int choice: 0
    function activate(i) {
        if (!ready || options) return
        if (i === 2) options = true
        else host.configure(i === 1)
    }
    function handle(k) {
        if (options) {
            if (k === Qt.Key_Escape) options = false
            return
        }
        if (k === Qt.Key_Up || k === Qt.Key_Backtab) choice = (choice+2)%3
        if (k === Qt.Key_Down || k === Qt.Key_Tab) choice = (choice+1)%3
        if (k === Qt.Key_Return || k === Qt.Key_Enter || k === Qt.Key_Space) activate(choice)
    }
    onVisibleChanged: if (visible) choice=0
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0; color: "#72dbf1" }
            GradientStop { position: 0.63; color: "#ffefc3" }
            GradientStop { position: 0.68; color: "#37bdd1" }
            GradientStop { position: 0.8; color: "#9fcf47" }
            GradientStop { position: 1; color: "#4d982d" }
        }
    }
    // Every interactive and animated element follows the painted composition.
    Item {
        id: art
        width: 1672; height: 941
        anchors.centerIn: parent
        scale: Math.min(menu.width/width,menu.height/height)
        clip: true
        Image { anchors.fill: parent; source: "assets/menu.png"; mipmap: true }
        Repeater {
            model: 3
            Canvas {
                required property int index
                width: 25; height: 10; y: 96+index*16
                onPaint: {
                    let c=getContext("2d")
                    c.strokeStyle="#477a8c"; c.lineWidth=2
                    c.beginPath(); c.moveTo(1,2); c.quadraticCurveTo(9,1,12,7)
                    c.quadraticCurveTo(16,1,24,2); c.stroke()
                }
                NumberAnimation on x {
                    to: 1880 + index*32; duration: 35000; loops: Animation.Infinite
                    running: menu.live
                    from: -130 + index*32
                }
            }
        }
        Repeater {
            model: 22
            Rectangle {
                required property int index
                x: (index%2? 1360 : 15)+(index*71)%225
                y: 631+(index*23)%66
                width: 6+(index*17)%24; height: 2; radius: 1
                opacity: 0; color: "white"
                SequentialAnimation on opacity {
                    running: menu.live; loops: Animation.Infinite
                    PauseAnimation { duration: 160+(index*311)%2400 }
                    NumberAnimation { to: 0.85; duration: 230 }
                    NumberAnimation { to: 0; duration: 480 }
                }
            }
        }
        MenuBird {dark:false;live:menu.live}
        MenuBird {dark:true;live:menu.live}
        Rectangle {
            x: 18; y: 826; width: 25; height: 8; radius: 6; color: "#ffda8d"; opacity: 0
            SequentialAnimation on opacity {
                running: menu.live; loops: Animation.Infinite
                PauseAnimation { duration: 2650 }
                NumberAnimation { to: 0.9; duration: 105 }
                NumberAnimation { to: 0; duration: 240 }
            }
        }
        Repeater {
            model: 3
            Rectangle {
                required property int index
                x: index===2 ? 1564 : 641
                y: [494,610,831][index]
                width: index===2 ? 89 : 389; height: index===2 ? 89 : 98
                radius: height/2
                color: hit.pressed ? "#3b071a2a" : hit.containsMouse ? "#26ffffff" : "transparent"
                border.width: menu.choice===index && !menu.options ? 3:0
                border.color: "#fff4ce"
                Accessible.role: Accessible.Button
                Accessible.name: ["Play","Practice","Settings"][index]
                Accessible.onPressAction: menu.activate(index)
                MouseArea {
                    id: hit
                    anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                    enabled: menu.ready && !menu.options
                    onClicked: menu.activate(index)
                }
            }
        }
    }
    Rectangle {
        visible: !menu.ready || host.message.length>0
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom; anchors.bottomMargin: 15
        width: Math.min(menu.width*0.74,550); height: feedback.implicitHeight+20
        color: "#ed102b45"; radius: 12
        Text {
            id: feedback; anchors.centerIn: parent; width: parent.width-24
            horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap
            color: "white"; font.pixelSize: 15; textFormat: Text.PlainText
            text: menu.ready ? host.message : "Gathering the flock…"
        }
    }
}
