 // Opt-in fallback for legacy clients. No grabs on root, menus or other windows.
 Q_PROPERTY(bool wheelMode READ wheelMode NOTIFY compatibility)
 QSet<Id> wheels;
 bool wheelMode()const{return wheels.contains(active);}
 QTimer momentum,hold;
 QElapsedTimer clock;
 Id dest=0;int dev=-1,touchId=-1,cx=0,cy=0;
 double startX=0,startY=0,lastY=0,speed=0,rest=0;
 bool claimed=false;
 void choose(bool accept){
   if(touchId<0)return;
   XIAllowTouchEvents(xd,dev,touchId,dest,accept?XIAcceptTouch:XIRejectTouch);
   XFlush(xd);hold.stop();claimed=accept;
   if(!accept)touchId=-1;
 }
 void stopWheel(){
   if(!claimed)choose(false);
   touchId=-1;hold.stop();momentum.stop();claimed=false;rest=0;speed=0;
 }
 void turn(double dy){
   rest+=dy;
   int steps=qBound(-4,int(rest/58.),4);
   if(!steps)return;
   if(!dest||dest!=active||visible||!wheels.contains(dest)||sliding){stopWheel();return;}
   Id currentTop=props(root,"_NET_ACTIVE_WINDOW").value(0);
   if(currentTop!=dest&&currentTop!=dock->winId()){stopWheel();return;}
   // Keep events over the point where the finger started. Never target a different app.
   Window r,child;int x,y,wx,wy;unsigned mask=0;
   if(!XQueryPointer(xd,root,&r,&child,&x,&y,&wx,&wy,&mask)||
      (mask&(Button2Mask|Button3Mask|ControlMask|ShiftMask|Mod1Mask|Mod4Mask))){stopWheel();return;}
   int lx=0,ly=0;Window content=0;
   if(!XTranslateCoordinates(xd,dest,root,0,0,&lx,&ly,&content)){stopWheel();return;}
   int dx=0,dy0=0;
   if(!XTranslateCoordinates(xd,root,dest,cx,cy,&dx,&dy0,&content)||dx<0||dy0<0){stopWheel();return;}
   Window top=0,probe=dest,par=0,*children=nullptr;unsigned count=0;
   for(int i=0;i<6;i++){
     if(!XQueryTree(xd,probe,&r,&par,&children,&count))break;
     if(children)XFree(children);
     if(par==root){top=probe;break;}probe=par;
   }
   XTranslateCoordinates(xd,root,root,cx,cy,&dx,&dy0,&content);
   if(!top||content!=top){stopWheel();return;}
   if(mask&Button1Mask){
     if(child!=top)return;
   }else if(x!=cx||y!=cy)XTestFakeMotionEvent(xd,-1,cx,cy,0);
   for(int n=0;n<qAbs(steps);n++){
     XTestFakeButtonEvent(xd,steps>0?5:4,True,0);
     XTestFakeButtonEvent(xd,steps>0?5:4,False,0);
   }
   rest-=steps*58.;XFlush(xd);
 }
 void initWheel(){
   hold.setSingleShot(true);
   connect(&hold,&QTimer::timeout,this,[this]{if(!claimed)choose(false);});
   momentum.setInterval(16);
   connect(&momentum,&QTimer::timeout,this,[this]{
     int dt=clock.restart();
     speed*=std::exp(-.006*dt);
     if(dt>95||std::abs(speed)<.08){stopWheel();return;}
     turn(speed*dt);
   });
 }
 void receive(XIDeviceEvent *e){
   if(!wheels.contains(e->event))return;
   if(e->evtype==XI_TouchBegin){
     if(touchId>=0||e->event!=active||visible){
        XIAllowTouchEvents(xd,e->deviceid,e->detail,e->event,XIRejectTouch);XFlush(xd);return;
     }
     stopWheel();dev=e->deviceid;touchId=e->detail;dest=e->event;
     cx=startX=e->root_x;cy=lastY=startY=e->root_y;clock.start();hold.start(340);return;
   }
   if(touchId!=e->detail||dest!=e->event)return;
   if(e->evtype==XI_TouchUpdate&&!(e->flags&XITouchPendingEnd)){
     double dx=qAbs(e->root_x-startX),dy=qAbs(e->root_y-startY);
     if(!claimed){
        if(qMax(dx,dy)<11)return;
        if(dx>dy){choose(false);return;}
        choose(true);
     }
     double delta=lastY-e->root_y;lastY=e->root_y;
     int dt=qMax(6,int(clock.restart()));
     speed=(dt>90?0.:.53*speed)+.47*qBound(-2.5,delta/dt,2.5);
     turn(delta);return;
   }
   if(!claimed){choose(false);return;}
   touchId=-1;claimed=false;
   if(clock.isValid()&&clock.elapsed()<95&&std::abs(speed)>.24){clock.restart();momentum.start();}
 }
 Q_INVOKABLE void toggleWheel(){
   if(visible||!ids.contains(active)||xiOp<0){message("请先打开需要滚动的窗口");return;}
   stopWheel();
   XIGrabModifiers mod={int(XIAnyModifier),0};
   if(wheels.contains(active)){
     XIUngrabTouchBegin(xd,XIAllMasterDevices,active,1,&mod);wheels.remove(active);message("已恢复应用原生手势");
   }else{
     unsigned char data[XIMaskLen(XI_LASTEVENT)]={};
     XISetMask(data,XI_TouchBegin);XISetMask(data,XI_TouchUpdate);XISetMask(data,XI_TouchEnd);XISetMask(data,XI_TouchOwnership);
     XIEventMask select={XIAllMasterDevices,sizeof(data),data};
     int result=XIGrabTouchBegin(xd,XIAllMasterDevices,active,False,&select,1,&mod);
     if(result!=0||mod.status!=Success){message("这个窗口无法使用辅助滚动");return;}
     wheels.insert(active);message("上下滑动 · 长按后拖选");
   }
   sendEventX(active,"_NET_ACTIVE_WINDOW",2,CurrentTime,0);
   XFlush(xd);emit compatibility();
 }
