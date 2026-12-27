import QtQuick
Item {
    id: stage
    focus:true
    property int closeWid:0
    property int closeOwner:-1
    property string closeCaption:""
    function clearClose(){closeWid=0;closeOwner=-1;closeCaption=""}
    function offerClose(wid,caption){
        if(closeWid||!wid||view!==1||!bridge.shown||bridge.moving)return
        const owner=bridge.swipeOwner(wid,caption)
        if(owner<0)return
        closeCaption=caption;closeOwner=owner;closeWid=wid
    }
    onViewChanged:if(view!==1)clearClose()
    Keys.onEscapePressed:{
        if(closeWid)clearClose()
        else if(confirm.visible)confirm.visible=false
        else bridge.dismiss()
    }
    readonly property bool short: height < 710
    readonly property bool portrait: width < height * 1.14
    readonly property int cols: width < 880 ? 4 : width < 1220 ? 5 : 6
    readonly property int rows: short ? 2 : portrait ? 4 : 2
    readonly property int perPage: cols * rows
    readonly property int pages: Math.max(1, Math.ceil(bridge.apps.length / perPage))
    readonly property int edge: Math.max(35,width*.064)
    readonly property bool inLift:bridge.moving&&bridge.lifting
    readonly property real phase:inLift?Math.min(1,Math.max(0,-bridge.offset)):1
    readonly property real chromeOpacity:inLift?Math.max(0,Math.min(1,(phase-.22)*1.57)):1
    property int view: 0
    property int returnPage: 0
    property int liftEpoch: 0
    onInLiftChanged:{
        if(inLift){
            clearClose()
            returnPage=view
            enter.stop();pager.opacity=1;pager.scale=1;view=1
            pager.positionViewAtIndex(pages,ListView.Beginning)
            liftEpoch++
        }else if(bridge.shown&&bridge.page!==1&&bridge.offset>-.5){
            view=returnPage
            pager.positionViewAtIndex(view===1?pages:0,ListView.Beginning)
        }
    }
    property date now: new Date()
    property bool ready: false
    property string lastTime: ""
    Timer { interval: 10000; running: stage.visible && bridge.shown; repeat: true; onTriggered: stage.now=new Date() }
    function go(page) {
        now = new Date()
        if(page===1&&view===1&&Math.round(pager.contentX/Math.max(1,pager.width))===pages)return
        view=page
        if (page===1) pager.positionViewAtIndex(pages,ListView.Beginning)
        else pager.positionViewAtIndex(0,ListView.Beginning)
        enter.restart()
    }
    Connections {
        target: bridge
        function onLanded(){stage.view=1;pager.positionViewAtIndex(stage.pages,ListView.Beginning)}
        function onState() { if (bridge.shown) stage.go(bridge.page);else stage.clearClose() }
        function onChanged(){if(stage.closeWid&&!bridge.windows.some(w=>w.wid===stage.closeWid&&w.label===stage.closeCaption))stage.clearClose()}
    }
    Item {
    anchors.fill:parent
    visible:!bridge.moving||stage.inLift
    Image { anchors.fill: parent; source: "image://art/landscape"; fillMode: Image.PreserveAspectCrop; smooth: true }
    Rectangle {
        anchors.fill: parent; color: "#0a182c"
        opacity:stage.view===1?.69:.18
        Behavior on opacity { enabled:!stage.inLift; NumberAnimation { duration: 185 } }
    }
    Item {
        id: head;opacity:stage.chromeOpacity; anchors {left: parent.left; right:parent.right; top:parent.top;topMargin:stage.short ? 14 : Math.max(32,stage.height*.054);leftMargin:stage.edge;rightMargin:stage.edge}
        height:stage.short ? 62 : 130
        Text {
            id: clock
            visible:stage.width>=890
            anchors.left: parent.left
            text: Qt.formatTime(stage.now,"HH:mm"); color:"#fcfdff"; font.pixelSize:stage.short?46:82; font.weight:Font.DemiBold; font.letterSpacing:-2
            anchors.top:parent.top;anchors.topMargin: -font.pixelSize*.24
        }
        Text {
            anchors.left: parent.left;anchors.leftMargin:4;anchors.top:clock.bottom;anchors.topMargin:-8
            visible: clock.visible && !stage.short; color:"#e5f1ff";font.pixelSize:20
            text: Qt.formatDate(stage.now,"M 月 d 日") + "   星期" + "日一二三四五六"[stage.now.getDay()]
        }
        Rectangle {
            anchors.top:parent.top;anchors.topMargin:stage.short ? 0 : 11;anchors.horizontalCenter:parent.horizontalCenter
            anchors.horizontalCenterOffset:stage.width<890?-66:0
            scale:Math.min(1,Math.max(.65,(head.width-144)/244))
            height:60;width:244;radius:30;color:"#350e203c";border.color:"#27ffffff"
            Rectangle {
                width:116;height:50;y:5;x:stage.view===0?5:123;radius:25;color:"#eaf3ff"
                Behavior on x { NumberAnimation { duration:220; easing.type:Easing.OutCubic } }
            }
            Repeater {
                model: ["应用", "多任务"]
                delegate: Item {
                    required property int index
                    required property string modelData
                    width:116;height:58;x:5+118*index
                    Text {anchors.centerIn:parent; text:modelData;color:stage.view===index?"#1b3554":"white"; font.pixelSize:18;font.weight:Font.DemiBold}
                    MouseArea {anchors.fill:parent;onClicked:bridge.showPage(index)}
                }
            }
        }
        Row {
            anchors.top:parent.top; anchors.topMargin:stage.short?2:14; anchors.right:parent.right;spacing:12
            Key {title:"返回窗口";visible:stage.width>1070;onHit:bridge.dismiss()}
            Key {title:"切回 Xfce";onHit:confirm.visible=true}
        }
    }
    Item {
        id: strip
        anchors {left:parent.left;right:parent.right; top:head.bottom; topMargin:stage.short?4:10;bottom:parent.bottom; bottomMargin:stage.short?32:96}
        ParallelAnimation {
            id:enter
            NumberAnimation {target:pager; property:"opacity"; from:.54;to:1; duration:170;easing.type:Easing.OutCubic}
            NumberAnimation {target:pager; property:"scale"; from:.964;to:1; duration:220;easing.type:Easing.OutCubic}
        }
        ListView {
            id:pager;anchors.fill:parent;orientation:ListView.Horizontal; snapMode:ListView.SnapOneItem
            boundsBehavior:Flickable.DragOverBounds;flickDeceleration:4700; maximumFlickVelocity:5500
            clip:!stage.inLift;model:stage.pages+1;cacheBuffer:1700;reuseItems:false
            onMovementEnded:{
                let idx=Math.round(contentX/width)
                stage.view=idx===stage.pages?1:0
                if(stage.view===1)bridge.showPage(1)
            }
            onWidthChanged:Qt.callLater(function(){ if (pager.width>1)pager.positionViewAtIndex(stage.view===1?stage.pages:0,ListView.Beginning) })
            delegate: Item {
                id:pageItem
                required property int index
                width:pager.width;height:pager.height
                Loader {
                    anchors.fill:parent
                    property int pageNumber:pageItem.index
                    sourceComponent: pageItem.index<stage.pages ? appsGrid:tasks
                }
            }
        }
    }
    Component {
        id:appsGrid
        Item {
            id: grid
            property int start:parent.pageNumber * stage.perPage
            property real cellWidth:Math.min(222,(width-2*stage.edge)/stage.cols)
            property real cellHeight:Math.min(211,height/stage.rows)
            property int iconSize:Math.floor(Math.min(103,cellWidth*.58,cellHeight*.62))
            Repeater {
                model: Math.max(0,Math.min(stage.perPage,bridge.apps.length-grid.start))
                delegate: Item {
                    required property int index
                    property var item: bridge.apps[grid.start+index]
                    width:grid.cellWidth;height:grid.cellHeight
                    x:(grid.width-stage.cols*grid.cellWidth)*.5+(index%stage.cols)*width
                    y:(grid.height-stage.rows*grid.cellHeight)*.34+Math.floor(index/stage.cols)*height
                    scale: press.pressed ? .91:1
                    Behavior on scale {NumberAnimation{duration:125;easing.type:Easing.OutCubic}}
                    Column {
                        anchors.centerIn:parent;spacing:stage.short?5:12
                        Item {
                            width:grid.iconSize;height:width;anchors.horizontalCenter:parent.horizontalCenter
                            Rectangle {width:parent.width*.98;height:parent.height*.98;anchors.centerIn:parent;anchors.verticalCenterOffset:5;radius:width*.27;color:"#25091528"}
                            Image {anchors.fill:parent;source:item?"image://art/"+item.key:"";mipmap:true}
                        }
                        Text {
                            anchors.horizontalCenter:parent.horizontalCenter
                            text:item?item.label:"";textFormat:Text.PlainText;width:grid.cellWidth-8;horizontalAlignment:Text.AlignHCenter;elide:Text.ElideRight
                            color:"white";font.pixelSize:stage.short?16:20;font.weight:Font.Medium
                            style:Text.Raised;styleColor:"#660e1b36"
                        }
                    }
                    MouseArea {
                        id:press;anchors.fill:parent;anchors.margins:5
                        onClicked:bridge.launch(item.key)
                        onPressAndHold:bridge.launch(item.key,true)
                    }
                }
            }
        }
    }
    Component {
        id:tasks
        Item {
            id:overview
            readonly property int visibleCount:Math.max(1,Math.min(bridge.windows.length,width<960?2:3))
            readonly property int cardWidth:Math.min(480,Math.floor((width-stage.edge*2-22*(visibleCount-1))/visibleCount),Math.max(342,(height-110)*1.65))
            Text {anchors.centerIn:parent;visible:!bridge.windows.length;text:"还没有打开的窗口";color:"white";font.pixelSize:22}
            ListView {
                id:running
                width:Math.min(overview.width-2*stage.edge,Math.max(1,(overview.cardWidth+22)*bridge.windows.length-22))
                height:Math.min(overview.height,overview.cardWidth*(stage.portrait?1.22:.655)+134);anchors.centerIn:parent
                orientation:ListView.Horizontal;spacing:22;clip:!stage.inLift;boundsBehavior:Flickable.StopAtBounds
                model:bridge.windows
                maximumFlickVelocity:4100;flickDeceleration:2880
                Connections{target:stage;function onLiftEpochChanged(){running.cancelFlick();running.positionViewAtBeginning()}}
                delegate: Item {
                    id:shellCard
                    required property var modelData
                    required property int index
                    width:overview.cardWidth;height:running.height
                    readonly property real delta:stage.inLift?1-stage.phase:0
                    readonly property int center:running.count>=3?1:0
                    readonly property bool hero:index===center
                    z:hero?2:1
                    visible:!stage.inLift||index<3
                    readonly property real trigger:Math.min(116,Math.max(60,height*.22))
                    property real travel:flickClose.active?Math.max(0,Math.min(height*.57,-flickClose.activeTranslation.y)):0
                    Behavior on travel {enabled:!flickClose.active; NumberAnimation{duration:168;easing.type:Easing.OutCubic}}
                    Text {
                        anchors.horizontalCenter:parent.horizontalCenter;anchors.bottom:parent.bottom;anchors.bottomMargin:15
                        visible:shellCard.travel>1
                        opacity:Math.min(1,shellCard.travel/52)
                        color:shellCard.travel>=shellCard.trigger?"#ffd5b3":"#dae5f7"
                        font.pixelSize:18
                        text:shellCard.travel>=shellCard.trigger?"松手确认关闭":"继续上滑关闭"
                    }
                    Rectangle{
                    readonly property var modelData:shellCard.modelData
                    readonly property string previewUrl:{let refresh=bridge.thumbSerial;return modelData?bridge.snapshot(modelData.wid):""}
                    id:card
                    width:parent.width;height:parent.height;radius:24;color:"#f21c2d47"
                    x:shellCard.delta*(shellCard.hero?(running.count===2?(width+22)/2:0):(shellCard.index<shellCard.center?-1:1)*stage.width*.52)
                    y:shellCard.delta*(stage.height*.5-strip.y-strip.height*.5)-shellCard.travel
                    scale:1+shellCard.delta*(shellCard.hero?Math.max(.02,Math.min(2.55,stage.width*.93/width,stage.height*.97/height)-1):.33)
                    layer.enabled:stage.inLift&&bridge.compose&&shellCard.index<3
                    layer.smooth:true
                    layer.textureSize:Qt.size(Math.ceil(width*(shellCard.hero?1.45:1.05)),Math.ceil(height*(shellCard.hero?1.45:1.05)))
                    border.width:1;border.color:card.modelData.active?"#9ccef9ff":"#34ffffff"
                    Image {x:20;y:16;width:34;height:34;source:"image://art/"+card.modelData.key;mipmap:true}
                    Text {x:66;y:16;height:34;verticalAlignment:Text.AlignVCenter;width:parent.width-135;text:card.modelData.label;textFormat:Text.PlainText;elide:Text.ElideMiddle;color:"white";font.pixelSize:17}
                    Rectangle {
                        x:14;y:62;width:parent.width-28;height:Math.max(4,parent.height-140);radius:12;color:"#101e32"
                        Image {anchors.fill:parent;source:card.previewUrl||"";fillMode:Image.PreserveAspectFit;cache:false;smooth:true}
                        Image {anchors.centerIn:parent;visible:!card.previewUrl;source:"image://art/"+card.modelData.key;width:Math.min(86,parent.height*.61);height:width;mipmap:true}
                    }
                    MouseArea {
                        id:openTask
                        anchors.fill:parent;anchors.bottomMargin:74
                        property bool handled:false
                        onPressed:handled=false
                        onClicked:if(!handled&&!stage.closeWid)bridge.activate(card.modelData.wid)
                        DragHandler {
                            id:flickClose
                            target:null
                            xAxis.enabled:false
                            dragThreshold:13
                            enabled:bridge.shown&&stage.view===1&&!bridge.moving&&!confirm.visible&&!stage.closeWid&&!running.flicking&&!pager.flicking
                            onActiveChanged:if(active)openTask.handled=true
                            onGrabChanged:(transition,point)=>{
                                if(transition!==PointerDevice.UngrabExclusive||!enabled||!card.modelData)return
                                // Some Qt builds reset activeTranslation before releasing the grab.
                                const dy=point.scenePressPosition.y-point.scenePosition.y
                                const dx=Math.abs(point.scenePressPosition.x-point.scenePosition.x)
                                if(!(dy>=shellCard.trigger&&dy>dx*1.24))return
                                stage.offerClose(card.modelData.wid,card.modelData.label)
                            }
                        }
                    }
                    Rectangle {
                        id:closeSpot
                        anchors.right:parent.right;anchors.rightMargin:11;y:6;width:52;height:52;radius:26
                        color:closeTouch.pressed?"#b2443a":"#283d5771"
                        Accessible.role:Accessible.Button;Accessible.name:"关闭窗口"
                        Accessible.onPressAction:bridge.askClose(card.modelData.wid)
                        Rectangle{anchors.centerIn:parent;width:20;height:2;rotation:45;color:"#eef6ff";radius:1}
                        Rectangle{anchors.centerIn:parent;width:20;height:2;rotation:-45;color:"#eef6ff";radius:1}
                        MouseArea{id:closeTouch;anchors.fill:parent;onClicked:bridge.askClose(card.modelData.wid)}
                    }
                    Row {
                        anchors.horizontalCenter:parent.horizontalCenter;anchors.bottom:parent.bottom;anchors.bottomMargin:13;spacing:6
                        Repeater {
                            model:["靠左","靠右","最大化","最小化"]
                            delegate:Key {
                                required property int index
                                required property string modelData
                                width:(card.width-48)/4;height:50
                                title:index===3&&card.modelData.mini?"还原":modelData
                                size:16;onHit:{if(index===3&&card.modelData.mini)bridge.activate(card.modelData.wid);else bridge.arrange(card.modelData.wid,index)}
                            }
                        }
                    }
                    }
                }
            }
        }
    }
    Column {
        opacity:stage.chromeOpacity
        anchors.horizontalCenter:parent.horizontalCenter;anchors.bottom:parent.bottom;anchors.bottomMargin:stage.short?11:29;spacing:18
        Row {anchors.horizontalCenter:parent.horizontalCenter;spacing:8
            Repeater {
                model:stage.pages+1
                Rectangle {required property int index;property bool chosen:index===Math.round(pager.contentX/Math.max(1,pager.width));height:7;width:chosen?26:7;radius:4;color:chosen?"white":"#70ffffff"
                    Behavior on width {NumberAnimation{duration:165}}
                }
            }
        }
        Text {
            visible:!stage.short;anchors.horizontalCenter:parent.horizontalCenter;color:"#e5efff";font.pixelSize:16
            text:stage.view===0?"左右滑动翻页   ·   长按图标新开应用":"点预览打开   ·   左右滑动浏览   ·   上滑卡片关闭"
        }
    }
    }
    Rectangle {
        anchors.fill:parent; visible:bridge.moving&&!stage.inLift; color:"#101d32";clip:true
        gradient: Gradient {
            GradientStop {position:0;color:"#1f304c"}
            GradientStop {position:.54;color:"#30415c"}
            GradientStop {position:1;color:"#11203a"}
        }
        Repeater {
            model:3
            delegate:Item {
                id:preview
                required property int index
                readonly property var modelData:(!bridge.lifting && bridge.stack[index])||({wid:0, label:"",key:"other",shot:""})
                readonly property real shift: (index-1)+(bridge.lifting?0:bridge.offset)
                readonly property real amount: bridge.lifting?-bridge.offset:0
                readonly property real spread: bridge.lifting?(1.08-amount*.47):.89
                width:parent.width*.835;height:parent.height*.91
                x:(parent.width-width)/2+parent.width*spread*shift
                y:(parent.height-height)/2-parent.height*amount*.11
                scale:1.045-Math.min(1,Math.abs(shift))*.19-amount*.42
                visible:!!modelData.wid&&Math.abs(shift)<1.16
                opacity:1
                Rectangle {
                    layer.enabled:bridge.compose
                    layer.smooth:true
                    layer.textureSize:Qt.size(Math.ceil(width*.82),Math.ceil(height*.82))
                    anchors.fill:parent;radius:25;color:"#1f304a";border.color:"#60c7dbff"
                    Image {x:24;y:14;width:34;height:34;source:"image://art/"+preview.modelData.key;mipmap:true}
                    Text {x:70;y:14;height:34;width:parent.width-100;color:"white";verticalAlignment:Text.AlignVCenter;elide:Text.ElideMiddle;font.pixelSize:19;text:preview.modelData.label;textFormat:Text.PlainText}
                    Image {anchors.fill:parent;anchors.margins:16;anchors.topMargin:60;source:preview.modelData.shot||"";fillMode:Image.PreserveAspectFit;smooth:true;cache:false}
                    Image {anchors.centerIn:parent;visible:!!preview.modelData.wid&&!preview.modelData.shot;source:"image://art/"+preview.modelData.key;width:98;height:98;mipmap:true}
                }
            }
        }
    }
    Rectangle {
        id:closeSheet;anchors.fill:parent;visible:!!stage.closeWid;color:"#99071223"
        MouseArea{anchors.fill:parent;onClicked:stage.clearClose()}
        Rectangle {
            anchors.centerIn:parent;width:Math.min(508,parent.width-36);height:226
            color:"#192d4c";radius:26;border.color:"#43ffffff"
            MouseArea{anchors.fill:parent}
            Text {x:30;y:26;text:"关闭这个窗口？";color:"white";font.pixelSize:24;font.bold:true}
            Text {
                x:30;y:79;width:parent.width-60;text:stage.closeCaption
                textFormat:Text.PlainText;elide:Text.ElideMiddle;font.pixelSize:18;color:"#c4d6ee"
            }
            Row {
                anchors.right:parent.right;anchors.rightMargin:25;y:148;spacing:16
                Key {title:"取消";width:130;height:54;onHit:stage.clearClose()}
                Key {title:"关闭窗口";selected:true;width:142;height:54;onHit:{
                    const w=stage.closeWid, p=stage.closeOwner, name=stage.closeCaption
                    stage.clearClose()
                    if(w)bridge.closeFromSwipe(w,p,name)
                }}
            }
        }
    }
    Rectangle {
        id:confirm;anchors.fill:parent;visible:false;color:"#88071223"
        MouseArea {anchors.fill:parent;onClicked:confirm.visible=false}
        Rectangle {width:486;height:228;anchors.centerIn:parent;color:"#182b47";radius:26;border.color:"#32ffffff"
            Text {x:32;y:25;text:"切回原来的 Xfce 桌面？";font.pixelSize:24;font.bold:true;color:"white"}
            Text {x:32;y:77;text:"保留已打开的应用。以后从桌面双击「触控桌面」\n就能重新启用。";color:"#c4d6ee";font.pixelSize:16;lineHeight:1.35}
            Row {anchors.right:parent.right;anchors.rightMargin:26;y:150;spacing:14
                Key {title:"取消";onHit:confirm.visible=false}
                Key {title:"切回 Xfce";selected:true;onHit:bridge.original()}
            }
        }
    }
}
