import QtQuick
Rectangle {
    id:bar
    readonly property bool mini:height<58 || width<890
    color:"#111d31"
    Rectangle {height:1;width:parent.width;color:"#3effffff"}
    Glide {anchors.fill:parent;onTapped:bridge.toggle(1)}
    Row {
        id:nav
        spacing:10;anchors.left:parent.left;anchors.leftMargin:bar.mini?10:26;anchors.verticalCenter:parent.verticalCenter
        Key {title:"桌面";size:bar.mini?14:17;selected:bridge.shown&&bridge.page===0;height:bar.mini?38:48;onHit:bridge.toggle(0)}
        Key {title:"多任务  "+bridge.windows.length;size:bar.mini?14:17;selected:bridge.shown&&bridge.page===1;height:bar.mini?38:48;onHit:bridge.toggle(1)}
    }
    Rectangle {
        anchors.verticalCenter:parent.verticalCenter
        x:nav.x+nav.width+14
        height:bar.mini?37:47
        width:bar.mini?92:122
        visible:x+width+4<(pins.visible?pins.x:bar.width-130)
        radius:height/2
        border.color:"#38d0e1ff"
        color:keyboard.pressed?"#566e97":bridge.typing?"#d7e9ff":"#202e46"
        Text {anchors.centerIn:parent;color:bridge.typing?"#142542":"#f2f6ff";font.pixelSize:bar.mini?14:16
           text:(bridge.typing?"收起":"键盘")+" · "+(bridge.automatic?"自动":"手动")}
        MouseArea {id:keyboard;anchors.fill:parent
            onClicked:bridge.keyboard()
            onPressAndHold:bridge.switchMode()}
    }
    Row {
        id:pins;visible:bar.width>=660;anchors.centerIn:parent;spacing:bar.mini?5:13
        Repeater {
            model:bridge.apps.slice(0,bar.width<870?4:bar.width<1220?5:bar.width<1460?7:9)
                .map(function(item){return item.key})
            delegate: Item {
                id:tile
                required property string modelData
                property bool running:bridge.windows.some(function(it){return it.key===modelData})
                width:bar.mini?43:59;height:bar.height
                Image {scale:hold.pressed&&!hold.dragging ? .91 : 1; Behavior on scale {NumberAnimation{duration:90}}
                    anchors.centerIn:parent;anchors.verticalCenterOffset:-2;width:bar.mini?34:47;height:width;mipmap:true;source:"image://art/"+tile.modelData}
                Rectangle {anchors.horizontalCenter:parent.horizontalCenter;anchors.bottom:parent.bottom;anchors.bottomMargin:bar.mini?1:4;width:11;height:3;radius:2;color:"#a9d5ff";visible:tile.running}

                Glide {
                    id:hold;anchors.fill:parent
                    onTapped:bridge.launch(tile.modelData)
                    onHeld:bridge.launch(tile.modelData,true)
                }
            }
        }
    }
    Key {
        anchors.verticalCenter:parent.verticalCenter
        x:pins.x+pins.width+24
        visible:!bridge.shown&&bar.width>1330
        height:bar.mini?36:46;size:bar.mini?14:16
        title:bridge.officeSurface?(bridge.officeEnabled?"文档触控 · 开":"文档触控 · 关"):(bridge.wheelMode?"辅助滚动 · 开":"辅助滚动")
        selected:bridge.officeSurface?bridge.officeEnabled:bridge.wheelMode
        onHit:bridge.chooseTouch()
    }
    Item {
        anchors.right:parent.right;anchors.rightMargin:18;height:parent.height;width:pins.visible?Math.min(272,(bar.width-pins.width)/2-(bar.width>1330?200:38)):Math.min(120,Math.max(0,bar.width-nav.width-42))
        // Press feedback belongs to the persistent bar. No continuous timer,
        // no wakeup in idle and no extra recognizer in the event path.
        Rectangle {
            anchors.centerIn:parent
            width:parent.width;height:bar.mini?34:44;radius:height/2
            visible:handle.pressed
            color:"#2628aaf9"
            border.width:1;border.color:"#606ac9ff"
        }
        Text {
            anchors.centerIn:parent;font.pixelSize:bar.mini?14:16;color:handle.pressed?"#ffffff":"#bccde3";width:parent.width;elide:Text.ElideRight;horizontalAlignment:Text.AlignHCenter
            text:bridge.note?bridge.note:bar.mini?"上滑多任务":(!bridge.shown&&bridge.officeEnabled&&bridge.officeSurface ? (bridge.officeSurface===2?"长按拖选   ·   双击编辑":"单指阅读   ·   长按拖选") : "左右滑切换   ·   上滑多任务")
        }
        Glide {id:handle;anchors.fill:parent;liftHandle:true;onTapped:bridge.toggle(1)}
    }
}
