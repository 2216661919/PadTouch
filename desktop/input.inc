 // Accept keyboard hints only. No keys, filenames, field contents or window titles.
 Q_PROPERTY(bool automatic READ automatic NOTIFY keyboardMode)
 Q_PROPERTY(bool typing READ typing NOTIFY keyboardMode)
 Q_PROPERTY(bool moving READ moving NOTIFY slideChanged)
 Q_PROPERTY(bool lifting READ lifting NOTIFY slideChanged)
 Q_PROPERTY(double offset READ offset NOTIFY progress)
 Q_PROPERTY(QVariantList stack READ stack NOTIFY slideChanged)
 QString base=QDir::homePath()+"/.local/share/padtouch-preview/";
 QString manual=base+"manual-ime";
 bool autoShow=!QFile::exists(manual),isTyping=false,sliding=false,up=false;
 bool automatic()const{return autoShow;}
 bool typing()const{return isTyping;}
 int xiOp=-1,fd=-1;
 QElapsedTimer finger,debounce,hidePending,showPending,closeTap;
 int closeTicket=0;
 Id autoImeFor=0;
 QMap<int,int> heights;
 void observe(){
   int tmp,maj=2,min=2;
   if(XQueryExtension(xd,"XInputExtension",&xiOp,&tmp,&tmp)&&
      XIQueryVersion(xd,&maj,&min)==Success&&(maj>2||(maj==2&&min>=2))){
     unsigned char data[XIMaskLen(XI_LASTEVENT)]={};
     XISetMask(data,XI_RawTouchBegin);XISetMask(data,XI_RawTouchEnd);
     XIEventMask e={XIAllMasterDevices,sizeof(data),data};
     XISelectEvents(xd,root,&e,1);XFlush(xd);
   }else xiOp=-1;
   sockaddr_un a{};a.sun_family=AF_UNIX;
   auto path=(base+"touch.sock").toUtf8();
   if(path.size()>=sizeof(a.sun_path))return;
   strcpy(a.sun_path,path.constData());
   fd=::socket(AF_UNIX,SOCK_DGRAM|SOCK_CLOEXEC|SOCK_NONBLOCK,0);
   if(fd<0)return;
   ::unlink(a.sun_path);
   if(::bind(fd,(sockaddr*)&a,sizeof(a))<0){::close(fd);fd=-1;return;}
   ::chmod(a.sun_path,0600);
   auto *rx=new QSocketNotifier(fd,QSocketNotifier::Read,this);
   connect(rx,&QSocketNotifier::activated,this,[this]{
     char buf[16];ssize_t n;
     while((n=recv(fd,buf,sizeof(buf),0))>0){
       if(n>4&&n<=14&&!memcmp(buf,"blur",4)){
         bool valid=false;
         const Id id=QByteArray(buf+4,n-4).toULong(&valid);
         drain();
         if(valid&&id&&autoImeFor==id&&active==id&&autoShow&&!visible&&!sliding&&
            (xiOp<0||(finger.isValid()&&finger.elapsed()<550))&&
            props(root,"_NET_ACTIVE_WINDOW").value(0)==id){
            if(tracing)qInfo()<<"blur-input"<<hints.value(id);
            leaveInput();
         }
         continue;
       }
       if(n==3&&!memcmp(buf,"end",3)){
         drain();
         if(!visible&&autoShow&&isTyping&&!sliding&&hints.value(active)=="studio"&&
             (xiOp<0||(finger.isValid()&&finger.elapsed()<600))){
            const Id owner=active;
            int waitMs=debounce.isValid()?qMax(35,(quickIme?410:830)-int(debounce.elapsed())):35;
            QTimer::singleShot(waitMs,this,[this,owner]{
              if(!visible&&autoShow&&isTyping&&!sliding&&owner==active&&
                hints.value(owner)=="studio"&&props(root,"_NET_ACTIVE_WINDOW").value(0)==owner)keyboard();
            });
         }
         continue;
       }
       const bool late=n==8&&!memcmp(buf,"ime-late",8);
       if(!late&&(n!=3||memcmp(buf,"ime",3)))continue;
       QTimer::singleShot(quickIme?5:22,this,[this,late]{
         drain();
         if(closeTap.isValid()&&closeTap.elapsed()<1350){if(tracing)qInfo()<<"skip-close-hint";return;}
         if(late&&(hints.value(active)!="native"||props(root,"_NET_ACTIVE_WINDOW").value(0)!=active))return;
         if(!visible&&autoShow&&!sliding&&(xiOp<0||(finger.isValid()&&finger.elapsed()<(late?1280:500)))){
           if(isTyping&&active==autoImeFor)++closeTicket;
           if(!isTyping){
             keyboard();
             if(showPending.isValid()&&showPending.elapsed()<200)autoImeFor=active;
           }
         }
       });
     }
   });
 }
 void screenChanged(QRect box){
   int w=box.width(),h=box.height();
   int &full=heights[w];
   full=qMax(full,h);
   // A Pad 7 Ultra display is about 3:2. Use the observed open height after rotation.
   if(w>=1450)full=qMax(full,int(w*.61));
   else if(w>=970&&w<1250)full=qMax(full,int(w*1.40));
   bool reduced=h<full*.81;
   if(reduced!=isTyping){
     isTyping=reduced;
     if(!reduced){autoImeFor=0;debounce.invalidate();hidePending.invalidate();showPending.invalidate();++closeTicket;}
     else showPending.invalidate();
     emit keyboardMode();
   }
 }
 // Always address only the current Android profile. Run one request at a time.
 bool quickIme=QFileInfo("/system/bin/cmd").isExecutable()&&!QFile::exists(base+"classic-ime");
 bool imeRequest=false;
 void sendKeyboard(bool fast){
   if(imeRequest)return;
   imeRequest=true;
   auto *p=new QProcess(this);
   QStringList args;
   if(fast){
     p->setProgram("/system/bin/cmd");
     args={"activity","broadcast","--user",QString::number(::getuid()/100000)};
   }else{
     p->setProgram(qEnvironmentVariable("PREFIX")+"/bin/am");
     args={"broadcast"};
   }
   // Resolve at launch, including a shell manually restarted from Termux.
   const QString imeHost=qEnvironmentVariable("PAD_X11_CLIENT")=="io.padwork.x11"
       ? QStringLiteral("io.padwork.x11") : QStringLiteral("com.termux.x11");
   args<< "-a"<<"com.termux.x11.ACTION_CUSTOM"<<"-p"<<imeHost<<"--es"<<"what"<<"backButton";
   p->setArguments(args);
   auto env=QProcessEnvironment::systemEnvironment();
   env.remove("LD_LIBRARY_PATH");env.remove("LD_PRELOAD");env.remove("CLASSPATH");
   p->setProcessEnvironment(env);
   p->setStandardInputFile(QProcess::nullDevice());
   p->setStandardOutputFile(QProcess::nullDevice());p->setStandardErrorFile(QProcess::nullDevice());
   const bool previous=isTyping;
   auto finish=[this,p,previous,fast](bool ok){
      if(p->property("ended").toBool())return;
      p->setProperty("ended",true);imeRequest=false;
      p->deleteLater();
      if(tracing)qInfo()<<"ime-sent"<<fast<<ok<<"dt"<<debounce.elapsed();
      if(ok)return;
      if(fast){
         quickIme=false;
         if(isTyping==previous&&debounce.isValid()&&debounce.elapsed()<350){
            sendKeyboard(false);return;
         }
      }
      message("请用返回手势切换键盘");
   };
   connect(p,&QProcess::errorOccurred,this,[finish](QProcess::ProcessError e){
      if(e==QProcess::FailedToStart)finish(false);
   });
   connect(p,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,
        [finish](int rc,QProcess::ExitStatus how){finish(how==QProcess::NormalExit&&rc==0);});
   QTimer::singleShot(2200,p,[p]{if(p->state()!=QProcess::NotRunning)p->kill();});
   p->start();
 }
 Q_INVOKABLE void keyboard(){
   if(imeRequest||(debounce.isValid()&&debounce.elapsed()<(quickIme?385:800)))return;
   if(!visible&&ids.contains(active)&&props(root,"_NET_ACTIVE_WINDOW").value(0)==dock->winId())sendEventX(active,"_NET_ACTIVE_WINDOW",2,CurrentTime,0);
   ++closeTicket;
   autoImeFor=0;
   if(isTyping){hidePending.start();showPending.invalidate();}else{showPending.start();hidePending.invalidate();}
   debounce.start();
   if(tracing)qInfo()<<"ime-action"<<quickIme<<isTyping<<"touch_ms"<<(finger.isValid()?finger.elapsed():-1);
   sendKeyboard(quickIme);
 }
 // X11 only offers a toggle. Issue it once, only against a measured reduced screen.
 void finishInput(int ticket,int checks){
   if(ticket!=closeTicket||!autoShow||checks<=0)return;
   if(hidePending.isValid()&&hidePending.elapsed()<1300)return;
   const QRect g=rootRect();
   if(!g.isValid())return;
   const bool down=g.height()<.81*heights.value(g.width(),g.height());
   if(!isTyping||!down){
     if(!isTyping&&(down||(showPending.isValid()&&showPending.elapsed()<750)))
        QTimer::singleShot(53,this,[this,ticket,checks]{finishInput(ticket,checks-1);});
     return;
   }
   if(imeRequest||(debounce.isValid()&&debounce.elapsed()<(quickIme?405:840))){
      QTimer::singleShot(42,this,[this,ticket,checks]{finishInput(ticket,checks-1);});return;
   }
   if(tracing)qInfo()<<"dismiss-input";
   keyboard();
 }
 void leaveInput(){
   if(!autoShow||(!isTyping&&(!showPending.isValid()||showPending.elapsed()>750)))return;
   int ticket=++closeTicket;
   QTimer::singleShot(20,this,[this,ticket]{finishInput(ticket,27);});
 }
 Q_INVOKABLE void switchMode(){
   ++closeTicket;
   if(autoShow){QFile f(manual);if(!f.open(QIODevice::WriteOnly))return;}
   else if(!QFile::remove(manual))return;
   autoShow=!autoShow;emit keyboardMode();message(autoShow?"点输入框自动弹出":"键盘已改为手动");
 }
 bool moving()const{return sliding;}
 bool lifting()const{return up;}
 double pos=0;
 double offset()const{return pos;}
 QVariantList cards;
 QVariantList stack()const{return cards;}
 QVariantAnimation animator;
 QTimer safety;
 qint64 lastTick=0;
 void checkResume(){
   timespec ts{};clock_gettime(CLOCK_BOOTTIME,&ts);
   qint64 now=ts.tv_sec*1000LL+ts.tv_nsec/1000000;
   if(lastTick&&now-lastTick>2700){
     abortMotion();finger.invalidate();debounce.invalidate();
     QTimer::singleShot(125,this,[this]{layout();scan();dock->raise();dock->requestUpdate();if(visible)home->requestUpdate();});
   }
   lastTick=now;
 }
 qint64 presentationNow() const {
   timespec ts{};clock_gettime(CLOCK_MONOTONIC,&ts);
   return ts.tv_sec*1000000000LL+ts.tv_nsec;
 }
 qint64 pressedAt=0;
 PadMotion motion;
 bool caught=false;
 Q_INVOKABLE int markContact(){
    pressedAt=presentationNow();
    caught=false;
    if(sliding&&(settling||animator.state()==QAbstractAnimation::Running)){
      animator.stop();settling=false;caught=true;firstFrame=false;
      safety.start(4000);
      motion.reset(pressedAt/1e6,pos);
      if(tracing)qInfo()<<"regrip"<<pos<<up;
      return up?2:1;
    }
    motion.reset(pressedAt/1e6);
    // Fill only the current preview in the time between finger down and drag slop.
    if(!lightSwitch||visible||sliding||!active||!ids.contains(active))return 0;
    const Id owner=active;
    QTimer::singleShot(0,this,[this,owner]{
      if(active==owner&&!visible&&!sliding&&ids.contains(owner))rememberPreview(owner,1400);
    });
    return 0;
 }
 Q_INVOKABLE void holdMotion(){
   if(sliding&&!settling&&animator.state()!=QAbstractAnimation::Running)safety.start(4000);
 }
 QElapsedTimer settleClock;
 bool settling=false,firstFrame=false;
 QElapsedTimer startClock;
 double settleTo=0,settleFrom=0,slope=0;
 int releaseMs=160;
 // Use the display clock during snap animations in the shared renderer.
 // The normal timer animation remains the fallback for software rendering.
 const bool alignFrames=(qEnvironmentVariable("QSG_RHI_BACKEND")=="vulkan" &&
                         qEnvironmentVariable("QSG_RENDER_LOOP")=="basic") ||
                        qEnvironmentVariableIsSet("PAD_FRAME_TEST");
 void doneMotion(){
   settling=false;safety.stop();
     if(!sliding)return;
     if(tracing)qInfo()<<"settled"<<pos<<"us"<<startClock.nsecsElapsed()/1000<<"end_ns"<<presentationNow();
     int dir=pos<-.5?1:pos>.5?-1:0;
     int target=cards.value(1+dir).toMap().value("wid").toInt();
     bool deck=up&&dir==1;
     sliding=false;emit slideChanged();
     if(deck)landDeck();
     else if(dir&&ids.contains(target))activate(target);
     else if(visible){home->raise();dock->raise();}
     else stowDeck();

 }
 void renderStep(){
   if(!settling||!sliding)return;
   double t=qBound(0.,settleClock.nsecsElapsed()/(releaseMs*1000000.),1.);
   double u=1.-t;
   double blend=t*t*(3.-2.*t)+slope*t*u*u;
   pos=settleFrom+(settleTo-settleFrom)*blend;
   emit progress();
   if(t>=1.){
      settling=false;
      const int generation=rev;
      QTimer::singleShot(0,this,[this,generation]{if(sliding&&generation==rev)doneMotion();});
   }else home->requestUpdate();
 }
 void initAnimation(){
   safety.setSingleShot(true);
   connect(&safety,&QTimer::timeout,this,[this]{
      if(settling&&sliding){pos=settleTo;emit progress();doneMotion();}
      else abortMotion();
   });
   animator.setEasingCurve(QEasingCurve::OutCubic);
   connect(&animator,&QVariantAnimation::valueChanged,this,[this](QVariant v){pos=v.toDouble();emit progress();});
   connect(&animator,&QVariantAnimation::finished,this,[this]{doneMotion();});
   connect(home,&QQuickWindow::afterAnimating,this,[this]{renderStep();});
   if(tracing)connect(home,&QQuickWindow::frameSwapped,this,[this]{
     if(firstFrame&&sliding){qInfo()<<"first_us"<<startClock.nsecsElapsed()/1000;firstFrame=false;}
   },Qt::QueuedConnection);
 }
 Q_INVOKABLE void abortMotion(){
   if(!sliding)return;
   safety.stop();animator.stop();settling=false;firstFrame=false;sliding=false;emit slideChanged();
   if(!visible)stowDeck();
 }
 Q_INVOKABLE bool startMotion(bool vertical){
   QElapsedTimer phase;phase.start();const qint64 gestureNs=presentationNow();
   abortMotion();preheat.stop();waitingImages.clear();startClock.start();firstFrame=true;
   ++rev;
   if(refresh.isActive()||ring.isEmpty()){refresh.stop();scan(false);}
   if(ring.isEmpty()||(!vertical&&ring.size()<2))return false;
   const qint64 scanned=phase.nsecsElapsed()/1000;
   int idx=qMax(0,ring.indexOf(active));cards.clear();
   QSet<Id> seen;
   for(int j=-1;j<=1;j++){
     int tier=j+1;
     Id id=vertical?Id(winList.value(tier).toMap().value("wid").toUInt()):ring.at((idx+j+ring.size())%ring.size());
     if(!id){cards<<QVariantMap();continue;}
     QVariantMap card;
     for(auto v:winList)if(v.toMap().value("wid").toUInt()==id){card=v.toMap();break;}
     if(!seen.contains(id)&&!card.value("mini").toBool()){
       rememberPreview(id,lightSwitch?(id==active?1750:12000):0);
       seen.insert(id);
     }
     if(!vertical&&art->thumbs.contains(id))card["shot"]=snapshot(id);
     cards<<card;
   }
   const qint64 previews=phase.nsecsElapsed()/1000;
   up=vertical;pos=0;sliding=true;emit slideChanged();emit progress();
   const qint64 rebound=phase.nsecsElapsed()/1000;
   showSlide();safety.start(4000);
   if(tracing)qInfo()<<"parts_us"<<scanned<<previews-scanned<<rebound-previews<<phase.nsecsElapsed()/1000-rebound;
   if(tracing)qInfo()<<"prepare_us"<<phase.nsecsElapsed()/1000<<"vertical"<<vertical<<"begin_ns"<<gestureNs<<"down_ns"<<pressedAt;
   return true;
 }
 Q_INVOKABLE void track(double n){
   if(!sliding||settling||animator.state()==QAbstractAnimation::Running)return;
   const double next=qBound(-1.,n,up?0.:1.);
   motion.sample(presentationNow()/1e6,next);
   if(pos!=next){pos=next;emit progress();}
   safety.start(4000);
 }
 Q_INVOKABLE void finishMotion(bool cancel){
   if(!sliding||settling||animator.state()==QAbstractAnimation::Running)return;
   safety.stop();
   if(tracing)qInfo()<<"release"<<pos<<"us"<<startClock.nsecsElapsed()/1000<<"lift_ns"<<presentationNow();
   const double velocity=motion.velocity(presentationNow()/1e6);
   const double target=motion.target(up,cancel,caught,velocity);
   if(tracing)qInfo()<<"decide"<<motion.last<<motion.peak<<velocity<<target<<caught;
   if(std::abs(target-pos)<.002){pos=target;doneMotion();return;}
   int settle=qBound(105,int(128+122*std::abs(pos-target)-qMin(80.,std::abs(velocity)*38)),248);
   if(alignFrames){
     settleTo=target;settleFrom=pos;releaseMs=settle;
     const double d=target-pos;
     if(std::abs(d)<.002){pos=target;doneMotion();return;}
     const double tangent=velocity*(settle*.001)/d;
     slope=qBound(1.18,tangent>0?tangent:2.25,2.78);
     settling=true;settleClock.start();safety.start(settle+350);home->requestUpdate();
     return;
   }
   animator.setDuration(settle);
   animator.setStartValue(pos);animator.setEndValue(target);animator.start();
 }
