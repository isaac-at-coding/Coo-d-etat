import QtQuick

Item {
    id: button
    required property string label
    property bool primary: false
    signal tapped()
    height: 50
    opacity: enabled ? 1 : 0.62
    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.onPressAction: if (enabled) tapped()

    Rectangle {
        anchors.fill: parent
        anchors.topMargin: 3
        radius: height/2
        color: button.primary ? "#7a220a" : "#005184"
    }
    Rectangle {
        width: parent.width
        height: parent.height-3
        y: hit.pressed ? 3 : 0
        radius: height/2
        gradient: Gradient {
            GradientStop {position:0; color:button.primary ? "#ff9415" : "#31dcff"}
            GradientStop {position:.35; color:button.primary ? "#d04a00" : "#0097cc"}
            GradientStop {position:1; color:button.primary ? "#8b2100" : "#00518b"}
        }
        Rectangle {
            anchors.fill: parent
            anchors.margins: 3
            radius: height/2
            gradient: Gradient {
                GradientStop {position:0; color:button.primary ? "#cf6000" : "#00b4e2"}
                GradientStop {position:1; color:button.primary ? "#a83600" : "#0072aa"}
            }
        }
        Rectangle {
            x: height+parent.height*.46; y:1
            width:parent.width*.76; height:1.6; radius:1
            color:button.primary ? "#ffbf45" : "#70eaff"
        }
        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: hit.pressed ? "#25102742" : hit.containsMouse ? "#20ffffff" : "transparent"
        }
        TextMetrics { id: capital; font.family: "Rockwell"; font.bold: true; font.pixelSize: 100; text: "H" }
        Repeater {
            model: 2
            Text {
                anchors.centerIn: parent
                // The capitals stand in the middle of the button, whatever room the font leaves above and below them.
                anchors.verticalCenterOffset:(index===0 ? 2 : 0)+Math.round(height/2-baselineOffset+capital.tightBoundingRect.height*fontInfo.pixelSize/200)
                width: parent.width-30
                horizontalAlignment: Text.AlignHCenter
                text: button.label
                textFormat: Text.PlainText
                color: index===1 ? "#fffdfb" : button.primary ? "#721909" : "#00396a"
                font.family: "Rockwell"
                font.bold: true
                font.pixelSize: Math.round(button.height*.56)
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: 13
                elide: Text.ElideRight
                style: Text.Outline
                styleColor: Qt.rgba(color.r, color.g, color.b, index===1 ? 0.38 : 0.46)
            }
        }
    }
    MouseArea {
        id: hit
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: button.tapped()
    }
}
