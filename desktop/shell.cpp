#include <QtGui/qguiapplication_platform.h>
#include <QGuiApplication>
#include <QQuickView>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickImageProvider>
#include <QScreen>
#include <QTimer>
#include <QFile>
#include <QDir>
#include <QProcess>
#include <QPainter>
#include <QPainterPath>
#include <QRandomGenerator>
#include <QIcon>
#include <QSocketNotifier>
#include <QElapsedTimer>
#include <QLocalServer>
#include <QLocalSocket>
#include <QStandardPaths>
#include <QDebug>
#include <QThread>
#include <unistd.h>
#include <cmath>
#include <algorithm>
#include <QVariantAnimation>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <X11/Xlib.h>
#include <X11/extensions/XInput2.h>
#include <X11/extensions/XTest.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/extensions/Xcomposite.h>
#include <X11/extensions/Xrender.h>
#undef Bool
#undef Status
#include "art.h"

#include "pad-motion.h"


using Id=unsigned long;
static Display *xd;
static Window root;
static Atom atom(const char *name){
 static QHash<QByteArray,Atom> cache;
 if(!cache.contains(name))cache[name]=XInternAtom(xd,name,False);
 return cache.value(name);
}
static QList<Id> props(Id id,const char* name){
 Atom type;int fmt;Id n,tail;unsigned char *buf=nullptr;QList<Id> list;
 if(XGetWindowProperty(xd,id,atom(name),0,4096,False,AnyPropertyType,&type,&fmt,&n,&tail,&buf)==Success&&fmt==32)
  for(Id i=0;i<n;i++)list<<reinterpret_cast<Id*>(buf)[i];
 if(buf)XFree(buf);return list;
}
static QString title(Id id){
 XTextProperty t{};QString s;
 if(XGetTextProperty(xd,id,&t,atom("_NET_WM_NAME"))&&t.value){
  s=QString::fromUtf8((char*)t.value,t.nitems);XFree(t.value);
 }
 if(s.isEmpty()){char *raw=nullptr;if(XFetchName(xd,id,&raw)&&raw){s=QString::fromLocal8Bit(raw);XFree(raw);}}
 return s.simplified().left(120);
}
static void sendEventX(Id id,const char *name,long a=0,long b=0,long c=0,long d=0,long e=0){
 XEvent ev{}; ev.xclient.type=ClientMessage; ev.xclient.window=id;
 ev.xclient.message_type=atom(name);ev.xclient.format=32;
 auto &v=ev.xclient.data.l;v[0]=a;v[1]=b;v[2]=c;v[3]=d;v[4]=e;
 XSendEvent(xd,root,False,SubstructureRedirectMask|SubstructureNotifyMask,&ev);XFlush(xd);
}
static QImage preview(Id id){
 Window base=0,parent=0,*kids=nullptr; unsigned int count=0;
 for(int i=0;i<6;i++){
   if(!XQueryTree(xd,id,&base,&parent,&kids,&count))return {};
   if(kids)XFree(kids);
   if(!parent||parent==root)break;
   id=parent;
 }
 XWindowAttributes a{};
 if(!XGetWindowAttributes(xd,id,&a)||a.map_state!=IsViewable||a.width<3||a.height<3||!XGetSelectionOwner(xd,atom("_NET_WM_CM_S0")))return {};
 auto *srcF=XRenderFindVisualFormat(xd,a.visual);
 auto *dstF=XRenderFindStandardFormat(xd,PictStandardRGB24);
 if(!srcF||!dstF||DefaultDepth(xd,0)!=24)return {};
 int width=512,height=288;QSize sz=QSize(a.width,a.height).scaled(width,height,Qt::KeepAspectRatio);
 width=sz.width();height=sz.height();
 if(width<1||height<1)return {};
 Pixmap s=XCompositeNameWindowPixmap(xd,id);
 Pixmap d=XCreatePixmap(xd,root,width,height,24);
 Picture source=XRenderCreatePicture(xd,s,srcF,0,nullptr),dst=XRenderCreatePicture(xd,d,dstF,0,nullptr);
 XTransform t{};t.matrix[0][0]=XDoubleToFixed(double(a.width)/width);t.matrix[1][1]=XDoubleToFixed(double(a.height)/height);t.matrix[2][2]=XDoubleToFixed(1);
 XRenderSetPictureTransform(xd,source,&t);
 XRenderSetPictureFilter(xd,source,FilterBilinear,nullptr,0);
 XRenderComposite(xd,PictOpSrc,source,None,dst,0,0,0,0,0,0,width,height);
 XImage *img=XGetImage(xd,d,0,0,width,height,AllPlanes,ZPixmap);QImage result;
 if(img){if(img->bits_per_pixel==32)result=QImage((uchar*)img->data,width,height,img->bytes_per_line,QImage::Format_RGB32).copy();XDestroyImage(img);}
 XRenderFreePicture(xd,source);XRenderFreePicture(xd,dst);XFreePixmap(xd,s);XFreePixmap(xd,d);
 return result;
}

class Shell:public QObject {
 Q_OBJECT
 Q_PROPERTY(QVariantList apps READ apps CONSTANT)
 Q_PROPERTY(QVariantList windows READ windows NOTIFY changed)
 Q_PROPERTY(bool shown READ shown NOTIFY state)
 Q_PROPERTY(int officeSurface READ officeSurface NOTIFY compatibility)
 Q_PROPERTY(bool officeEnabled READ officeEnabled NOTIFY compatibility)
 Q_PROPERTY(bool compose READ compose CONSTANT)
 Q_PROPERTY(int thumbSerial READ version NOTIFY thumbnails)
 Q_PROPERTY(int page READ page NOTIFY state)
 Q_PROPERTY(QString note READ note NOTIFY tip)
public:
 QVariantList appList,winList;
 QMap<QString,QString> paths;
 QQuickView *home,*dock;
 Art *art;
 QTimer refresh,clear;
 QString text;
 int current=0,rev=0; Id active=0;
 bool visible=false;
 QList<Id> ids,ring;
 QHash<Id,QString> hints;
 QHash<Id,int> documents;
 int officeSurface()const{return documents.value(active,0);}
 bool officeEnabled()const{return !QFile::exists(base+"office-classic");}
 Q_INVOKABLE void chooseTouch(){
   if(!officeSurface()){toggleWheel();return;}
   if(visible||!ids.contains(active))return;
   const QString path=base+"office-classic";
   QFile pref(path);
   const QByteArray tag="PadShell office v1\n";
   if(officeEnabled()){
     if(!pref.open(QIODevice::WriteOnly|QIODevice::NewOnly)){message("无法保存触控设置");return;}
     if(pref.write(tag)!=tag.size()||!pref.flush()){
        pref.close();QFile::remove(path);message("无法保存触控设置");return;
     }
     pref.close();message("文档和表格已恢复原生手势");
   }else{
     if(!pref.open(QIODevice::ReadOnly)||pref.readAll()!=tag){message("保留已有手动设置");return;}
     pref.close();
     if(!QFile::remove(path)){message("无法更新触控设置");return;}
     message("单指滑动 · 长按拖选");
   }
   emit compatibility();
   sendEventX(active,"_NET_ACTIVE_WINDOW",2,CurrentTime,0);
 }
 QHash<Id,int> split;
 QTimer reflow;
#include "input.inc"
#include "compat.inc"

 QElapsedTimer thumbEpoch;
 QHash<Id,qint64> stampByWindow;
 QHash<Id,int> painted;
 int imageSequence=0;
 int version()const{return imageSequence;}
 Q_INVOKABLE QString snapshot(int wid)const{
   Id app=Id(wid);
   if(!art->thumbs.contains(app))return {};
   return QString("image://art/snap/%1/%2").arg(app).arg(painted.value(app));
 }
 QTimer preheat;
 QList<Id> waitingImages;
 bool compose() const {return !qEnvironmentVariableIsSet("PAD_UNCACHED_LAYER");}
 const bool tracing=qEnvironmentVariableIsSet("PAD_PROFILE");
 const bool lightSwitch=!qEnvironmentVariableIsSet("PAD_NO_CACHE");
 void rememberPreview(Id id,qint64 ttl=0){
   const auto now=thumbEpoch.elapsed();
   if(ttl>0&&art->thumbs.contains(id)&&stampByWindow.contains(id)&&now-stampByWindow.value(id)<ttl)return;
   QImage image=preview(id);
   if(!image.isNull()){
     art->thumbs[id]=image;stampByWindow[id]=thumbEpoch.elapsed();
     painted[id]=++imageSequence;emit thumbnails();
   }
 }
 void warm(){
   if(!lightSwitch||sliding||(visible&&current!=1)||isTyping||waitingImages.isEmpty())return;
   Id id=waitingImages.takeFirst();
   if(ids.contains(id))rememberPreview(id,visible?9000:(id==active?460:2400));
   if(!waitingImages.isEmpty())preheat.start(110);
 }
 void prepareThumbs(Id former){
   if(!lightSwitch||sliding||visible||isTyping)return;
   waitingImages.clear();
   auto include=[&](Id w){if(w&&ids.contains(w)&&!waitingImages.contains(w))waitingImages.append(w);};
   include(former);include(active);
   if(ring.size()>1){
     int i=qMax(0,ring.indexOf(active));
     include(ring.at((i+1)%ring.size()));include(ring.at((i+ring.size()-1)%ring.size()));
   }
   preheat.start(340);
 }
 Shell(QQuickView *h,QQuickView *b,Art *art):home(h),dock(b),art(art){
  add("files","文件","thunar");
  add("browser","Firefox","firefox");
  add("code","代码编辑","geany");
  add("terminal","终端","xfce4-terminal");
  add("writer","文档","libreoffice-writer");
  add("calc","表格","libreoffice-calc");
  add("slides","演示","libreoffice-impress");
  const QString shared=qEnvironmentVariable("PADTOUCH_SHARE");
  if(!shared.isEmpty() && QDir::isAbsolutePath(shared) && QFileInfo(shared).isDir()){
    paths["transfer"]=shared;
    appList<<QVariantMap{{"key","transfer"},{"label","安卓互传"}};
  }
  add("archive","压缩管理","org.gnome.FileRoller");
  add("settings","桌面设置","xfce-settings-manager");
  add("office","办公中心","libreoffice-startcenter");
  add("draw","绘图","libreoffice-draw");
  add("math","公式","libreoffice-math");
  add("base","数据库","libreoffice-base");
  add("rename","批量重命名","thunar-bulk-rename");
  add("wallet","密码管理","org.kde.kwalletmanager");
  add("about","关于 Xfce","xfce4-about");
  QSet<QString> used;
  for(auto v:paths)used.insert(QFileInfo(v).fileName());
  auto dirs=QStringList{QDir::homePath()+"/.local/share/applications",qEnvironmentVariable("PREFIX")+"/share/applications"};
  for(QString dir:dirs)for(QString file:QDir(dir).entryList({"*.desktop"},QDir::Files)){
   if(file=="PadShell.desktop"||used.contains(file)||file.startsWith("org.gnome.Vte.")||
        QStringList{"xfce4-file-manager.desktop","xfce4-mail-reader.desktop","xfce4-terminal-emulator.desktop","xfce4-web-browser.desktop"}.contains(file))continue; used.insert(file);
   QFile f(dir+"/"+file);if(!f.open(QIODevice::ReadOnly))continue;
   QString name,cn,exec,type,hidden,cat;bool group=false;
   for(const auto& line:QString::fromUtf8(f.read(131072)).split('\n')){
    if(line.startsWith('[')){if(group)break;group=line.trimmed()=="[Desktop Entry]";continue;}
    if(!group)continue;
    QString v=line.section('=',1).trimmed();
    if(line.startsWith("Name="))name=v;
    if(line.startsWith("Name[zh_CN]="))cn=v;
    if(line.startsWith("Exec="))exec=v;
    if(line.startsWith("Type="))type=v;
    if(line.startsWith("Categories="))cat=v;
    if((line.startsWith("Hidden=")||line.startsWith("NoDisplay="))&&v=="true")hidden=v;
   }
   if(type!="Application"||exec.isEmpty()||!hidden.isEmpty()||name.isEmpty()||cat.contains("Settings")||file.contains("logout")||file.startsWith("gtk3-"))continue;
   add("other"+QString::number(appList.size()),cn.isEmpty()?name:cn,file.chopped(8),dir+"/"+file);
  }
  clear.setSingleShot(true);connect(&clear,&QTimer::timeout,this,[this]{text="";emit tip();});
  reflow.setSingleShot(true);
  connect(&reflow,&QTimer::timeout,this,[this]{
    fitScreen();
    for(auto w:split.keys()){
      if(!ids.contains(w)){split.remove(w);continue;}
      auto state=props(w,"_NET_WM_STATE");
      if(state.contains(atom("_NET_WM_STATE_MAXIMIZED_VERT"))||state.contains(atom("_NET_WM_STATE_FULLSCREEN"))){split.remove(w);continue;}
      if(!state.contains(atom("_NET_WM_STATE_HIDDEN")))tile(w,split.value(w));
    }
  });
  refresh.setSingleShot(true);connect(&refresh,&QTimer::timeout,this,[this]{
    if(sliding){refresh.start(130);return;}
    scan(visible&&current==1);
  });
  thumbEpoch.start();preheat.setSingleShot(true);connect(&preheat,&QTimer::timeout,this,[this]{warm();});
  observe();initAnimation();initWheel();
  parkTimeout.setSingleShot(true);
  connect(&parkTimeout,&QTimer::timeout,this,[this]{
     if(parked&&!sliding&&!visible){home->hide();parked=false;home->setPosition(0,0);}
  });
  connect(home,&QQuickWindow::frameSwapped,this,[this]{
     // Show the first complete frame on the GUI thread. The threaded
     // renderer still queues the signal to this object's thread.
     if(!(waitingReveal && parked && sliding))return;
     presentDeck();
     if(auto *x11=qGuiApp->nativeInterface<QNativeInterface::QX11Application>())
        XFlush(x11->display());
  },Qt::AutoConnection);
  // Qt's first screen can keep the X server's temporary boot resolution.
  // Follow the root itself as well as QScreen, without polling while idle.
  relayout.setSingleShot(true);
  connect(&relayout,&QTimer::timeout,this,[this]{syncViewport();});
  XSelectInput(xd,root,PropertyChangeMask|SubstructureNotifyMask|StructureNotifyMask);
  auto *watch=new QSocketNotifier(ConnectionNumber(xd),QSocketNotifier::Read,this);
  connect(watch,&QSocketNotifier::activated,this,[this]{drain();});
  auto *timer=new QTimer(this);connect(timer,&QTimer::timeout,this,[this]{checkResume();if(XEventsQueued(xd,QueuedAlready))drain();});timer->start(850);
  XFlush(xd);
 }
 void add(QString key,QString label,QString app,QString explicitFile={}){
  if(!explicitFile.isEmpty()){
    if(QFileInfo(explicitFile).isFile()){paths[key]=explicitFile;appList<<QVariantMap{{"key",key},{"label",label}};}
    return;
  }
  auto file=qEnvironmentVariable("PREFIX")+"/share/applications/"+app+".desktop";
  if(!QFileInfo::exists(file))return;
  paths[key]=file;appList<<QVariantMap{{"key",key},{"label",label}};
 }
 void drain(){
  while(XPending(xd)){
   XEvent ev;XNextEvent(xd,&ev);
   if(ev.type==ConfigureNotify&&ev.xconfigure.window==root){
     if(!relayout.isActive())relayout.start(24);
     continue;
   }
   if(ev.type==GenericEvent&&ev.xcookie.extension==xiOp){
     if(XGetEventData(xd,&ev.xcookie)){
       if(ev.xcookie.evtype==XI_RawTouchEnd||ev.xcookie.evtype==XI_RawTouchBegin)finger.start();
       if(ev.xcookie.evtype==XI_RawTouchBegin){
         closeTap.invalidate();
         if(momentum.isActive())stopWheel();
         preheat.stop();
       }
       if(ev.xcookie.evtype==XI_RawTouchEnd&&lightSwitch&&!sliding&&!visible&&!isTyping&&active){
          stampByWindow.remove(active);
          waitingImages={active};preheat.start(385);
       }
       if(ev.xcookie.evtype>=XI_TouchBegin&&ev.xcookie.evtype<=XI_TouchEnd)receive((XIDeviceEvent*)ev.xcookie.data);
       XFreeEventData(xd,&ev.xcookie);
     }
     continue;
   }
   if(ev.type==PropertyNotify){
    Atom k=ev.xproperty.atom;
    if(k!=atom("_NET_ACTIVE_WINDOW")&&k!=atom("_NET_CLIENT_LIST")&&k!=atom("_NET_CURRENT_DESKTOP")&&k!=atom("_NET_WM_NAME")&&k!=atom("_NET_WM_STATE")&&k!=atom("_PAD_OFFICE_TOUCH"))continue;
   }else if(ev.type!=MapNotify&&ev.type!=UnmapNotify&&ev.type!=DestroyNotify)continue;
   if(!refresh.isActive())refresh.start(100);
  }
 }
 void scan(bool shots=false){
  auto clients=props(root,"_NET_CLIENT_LIST_STACKING");
  Id now=props(root,"_NET_ACTIVE_WINDOW").value(0);
  Id previousActive=active;
  QList<Id> next;QVariantList list;QHash<Id,QString> keys;
  for(auto it=clients.crbegin();it!=clients.crend();++it){
   Id w=*it;if(w==dock->winId()||w==home->winId())continue;
   auto kind=props(w,"_NET_WM_WINDOW_TYPE");
   if(!kind.empty()&&!kind.contains(atom("_NET_WM_WINDOW_TYPE_NORMAL"))&&!kind.contains(atom("_NET_WM_WINDOW_TYPE_DIALOG")))continue;
   auto st=props(w,"_NET_WM_STATE");
   if(st.contains(atom("_NET_WM_STATE_SKIP_TASKBAR")))continue;
   QString cap=title(w);if(cap.isEmpty())continue;
   XClassHint cls{};QString klass;
   if(XGetClassHint(xd,w,&cls)){
    if(cls.res_class){klass=QString::fromUtf8(cls.res_class).toLower();XFree(cls.res_class);}
    if(cls.res_name)XFree(cls.res_name);
   }
   QString key="other";
   if(klass=="padstudio"||cap=="随行项目")key="studio";
   else if(klass=="chatgpt"||klass=="com.openai.chatgpt"||klass=="openai-chatgpt")key="native";
   else if(klass=="tk"&&cap.contains("Codex"))key="codex";
   else if(klass.contains("thunar"))key="files";
   else if(klass.contains("geany"))key="code";
   else if(klass.contains("firefox"))key="browser";
   else if(klass.contains("terminal"))key="terminal";
   else if(klass.contains("libreoffice"))key=klass.contains("calc")?"calc":klass.contains("impress")?"slides":"writer";
   else if(klass.contains("settings"))key="settings";
   else if(klass.contains("roller"))key="archive";
   if(!hints.contains(w))XSelectInput(xd,w,PropertyChangeMask);
   if(key=="writer"||key=="calc"){
     int mode=props(w,"_PAD_OFFICE_TOUCH").value(0);
     if(mode==1||mode==2)documents[w]=mode;else documents.remove(w);
   }else documents.remove(w);
   next<<w;keys[w]=key;
   if(shots&&next.size()<=16&&!st.contains(atom("_NET_WM_STATE_HIDDEN"))){
      if(!lightSwitch||next.size()<=3)rememberPreview(w,lightSwitch?(w==now?550:5200):0);
   }
   list<<QVariantMap{{"wid",int(w)},{"label",cap},{"key",key},{"active",now==w},{"mini",st.contains(atom("_NET_WM_STATE_HIDDEN"))}};
  }
  for(Id w:ids)if(!next.contains(w)){
    art->thumbs.remove(w);stampByWindow.remove(w);painted.remove(w);split.remove(w);wheels.remove(w);documents.remove(w);
    autoPortrait.remove(w);visitedPortrait.remove(w);
    if(!cards.isEmpty()&&!sliding){cards.clear();emit slideChanged();}
  }
  if(next.contains(now))active=now;
  if(previousActive && !next.contains(previousActive) && ids.contains(previousActive))leaveInput();
  if(next.size()>=3 && next.contains(active)){
    int from=next.indexOf(active);
    if(from!=1)list.move(from,1);
  }else if(next.size()==2&&next.indexOf(active)==1)list.move(1,0);
  emit compatibility();
  ring.removeIf([&](auto w){return !next.contains(w);});
  for(auto w:next)if(!ring.contains(w))ring<<w;
  bool windowSetChanged=ids.size()!=next.size();
  ids=next;hints=keys;
  if(windowSetChanged||active!=previousActive){
    prepareThumbs(previousActive);
    if(portraitLayout())QTimer::singleShot(110,this,[this]{fitClipped(active);});
    if(isTyping||lifted)adjustInputSpace();
  }
  if(winList!=list){winList=list;emit changed();}
 }
 QVariantList apps()const{return appList;}
 QVariantList windows()const{return winList;}
 bool shown()const{return visible;}
 int page()const{return current;}
 QString note()const{return text;}
 void message(QString s){text=s;emit tip();clear.start(1650);}
 // XFWM owns the pre-maximize geometry. Borrow only the vertical state
 // while the on-screen keyboard is occupying the bottom of the viewport.
 Id lifted=0,liftedPid=0;
 int imeLayoutEpoch=0;
 bool maximizeForInput(Id w){
  if(!w||!ids.contains(w)||split.contains(w)||visible||sliding)return false;
  if(props(root,"_NET_ACTIVE_WINDOW").value(0)!=w)return false;
  QString tag=hints.value(w);
  if(tag!="terminal"&&tag!="code"&&tag!="files"&&tag!="writer"&&tag!="calc"&&tag!="browser")return false;
  auto kind=props(w,"_NET_WM_WINDOW_TYPE");
  if(!kind.isEmpty()&&!kind.contains(atom("_NET_WM_WINDOW_TYPE_NORMAL")))return false;
  auto st=props(w,"_NET_WM_STATE");
  for(const char* name:{"_NET_WM_STATE_FULLSCREEN","_NET_WM_STATE_HIDDEN","_NET_WM_STATE_MAXIMIZED_VERT","_NET_WM_STATE_MAXIMIZED_HORZ"})
   if(st.contains(atom(name)))return false;
  Id pid=props(w,"_NET_WM_PID").value(0);
  if(!pid)return false;
  XWindowAttributes a{};Window child{};int x,y;
  if(!XGetWindowAttributes(xd,w,&a)||a.map_state!=IsViewable||a.width<320||
     !XTranslateCoordinates(xd,w,root,0,0,&x,&y,&child))return false;
  if(y+a.height<=home->height()+3)return false;
  lifted=w;liftedPid=pid;
  if(tracing)qInfo()<<"fit-input"<<tag<<y<<a.height<<home->height();
  sendEventX(w,"_NET_WM_STATE",1,atom("_NET_WM_STATE_MAXIMIZED_VERT"),0,2);
  return true;
 }
 void releaseInputSpace(){
  const Id w=lifted,pid=liftedPid;
  lifted=0;liftedPid=0;
  if(!w||!pid||!ids.contains(w)||props(w,"_NET_WM_PID").value(0)!=pid)return;
  auto st=props(w,"_NET_WM_STATE");
  if(!st.contains(atom("_NET_WM_STATE_MAXIMIZED_VERT"))||st.contains(atom("_NET_WM_STATE_MAXIMIZED_HORZ"))
    ||st.contains(atom("_NET_WM_STATE_FULLSCREEN")))return;
  if(tracing)qInfo()<<"restore-input"<<hints.value(w);
  sendEventX(w,"_NET_WM_STATE",0,atom("_NET_WM_STATE_MAXIMIZED_VERT"),0,2);
 }
 void adjustInputSpace(){
  const int ticket=++imeLayoutEpoch;
  QTimer::singleShot(55,this,[this,ticket]{
    if(ticket!=imeLayoutEpoch)return;
    if(lifted&&(!isTyping||active!=lifted))releaseInputSpace();
    if(isTyping&&!lifted)maximizeForInput(active);
  });
 }
 // XFWM remembers the floating geometry. Borrow both axes only for a
 // clipped, resizable, normal app on the narrow side of a rotated display.
 QHash<Id,Id> autoPortrait;
 QSet<Id> visitedPortrait;
 QRect lastWide;
 int layoutGeneration=0;
 void releasePortrait(){
  const auto saved=autoPortrait;autoPortrait.clear();visitedPortrait.clear();
  for(Id w:saved.keys()){
   if(!ids.contains(w)||props(w,"_NET_WM_PID").value(0)!=saved.value(w))continue;
   const auto st=props(w,"_NET_WM_STATE");
   if(st.contains(atom("_NET_WM_STATE_FULLSCREEN"))||!st.contains(atom("_NET_WM_STATE_MAXIMIZED_HORZ"))
      ||!st.contains(atom("_NET_WM_STATE_MAXIMIZED_VERT")))continue;
   if(tracing)qInfo()<<"rotation-restore"<<hints.value(w);
   sendEventX(w,"_NET_WM_STATE",0,atom("_NET_WM_STATE_MAXIMIZED_HORZ"),atom("_NET_WM_STATE_MAXIMIZED_VERT"),2);
  }
 }
 bool portraitLayout()const{
   const int width=home->width();
   return width>=720&&heights.value(width)>width*1.14;
 }
 void fitClipped(Id w){
   if(!portraitLayout()||!w||!ids.contains(w)||w==lifted||split.contains(w)||visitedPortrait.contains(w))return;
   if(!QStringList{"studio","native","files","code","terminal","browser","writer","calc","slides"}.contains(hints.value(w)))return;
   const auto type=props(w,"_NET_WM_WINDOW_TYPE");
   if(!type.isEmpty()&&!type.contains(atom("_NET_WM_WINDOW_TYPE_NORMAL")))return;
   const auto st=props(w,"_NET_WM_STATE");
   if(st.contains(atom("_NET_WM_STATE_HIDDEN"))||st.contains(atom("_NET_WM_STATE_FULLSCREEN")))return;
   const Id pid=props(w,"_NET_WM_PID").value(0);
   Window child{};int x,y;XWindowAttributes a{};
   if(!pid||!XGetWindowAttributes(xd,w,&a)||a.map_state!=IsViewable||a.width<320||
      XGetTransientForHint(xd,w,&child)||!XTranslateCoordinates(xd,w,root,0,0,&x,&y,&child))return;
   visitedPortrait.insert(w);
   if(st.contains(atom("_NET_WM_STATE_MAXIMIZED_VERT"))||st.contains(atom("_NET_WM_STATE_MAXIMIZED_HORZ")))return;
   const auto ex=props(w,"_NET_FRAME_EXTENTS");
   if(x-int(ex.value(0))>=-6&&x+a.width+int(ex.value(1))<=home->width()+6)return;
   const auto allowed=props(w,"_NET_WM_ALLOWED_ACTIONS");
   if(!allowed.contains(atom("_NET_WM_ACTION_MAXIMIZE_HORZ"))||!allowed.contains(atom("_NET_WM_ACTION_MAXIMIZE_VERT")))return;
   if(tracing)qInfo()<<"rotation-fit"<<hints.value(w)<<x<<a.width<<home->width();
   autoPortrait[w]=pid;
   sendEventX(w,"_NET_WM_STATE",1,atom("_NET_WM_STATE_MAXIMIZED_HORZ"),atom("_NET_WM_STATE_MAXIMIZED_VERT"),2);
 }
 void publishDock(int bh,int width){
   Id strut[12]={0,0,0,Id(bh),0,0,0,0,0,0,0,Id(width-1)};
   for(const char *p:{"_NET_WM_STRUT","_NET_WM_STRUT_PARTIAL"})
     XChangeProperty(xd,dock->winId(),atom(p),XA_CARDINAL,32,PropModeReplace,(unsigned char*)strut,QString(p).endsWith("PARTIAL")?12:4);
   XFlush(xd);
 }
 void checkDock(int pass=0){
   if(!dock->isVisible())return;
   const QRect g=rootRect();const int height=dock->height();
   if(!g.isValid()||g.width()!=dock->width()||g.height()!=dock->y()+height)return;
   const auto wa=props(root,"_NET_WORKAREA");
   if(wa.size()<4||int(wa[2])!=g.width())return;
   bool obstructed=int(wa[1]+wa[3])>dock->y()+1;
   // An Xfwm work-area update can arrive without the corresponding
   // client reflow. Verify a resizable window's actual outer edge too.
   if(!obstructed)for(Id w:ids){
     const auto state=props(w,"_NET_WM_STATE");
     if(!state.contains(atom("_NET_WM_STATE_MAXIMIZED_VERT"))||
        state.contains(atom("_NET_WM_STATE_FULLSCREEN"))||state.contains(atom("_NET_WM_STATE_HIDDEN")))continue;
     Window child;int x,y;XWindowAttributes a{};
     if(!XGetWindowAttributes(xd,w,&a)||a.map_state!=IsViewable||
        !XTranslateCoordinates(xd,w,root,0,0,&x,&y,&child))continue;
     const int bottom=int(props(w,"_NET_FRAME_EXTENTS").value(3));
     if(y+a.height+bottom<=dock->y()+3)continue;
     XSizeHints hints{};long supplied=0;
     if(XGetWMNormalHints(xd,w,&hints,&supplied)&&(hints.flags&PMinSize)&&y+hints.min_height+bottom>dock->y())continue;
     obstructed=true;break;
   }
   if(!obstructed)return;
   if(tracing)qInfo()<<"reserve-bottom"<<height<<pass;
   // XFWM can retain the previous strut after RandR. Change it by one
   // pixel, then reassert the requested extent once the panel has moved.
   const int token=layoutGeneration;
   publishDock(height-1,g.width());
   QTimer::singleShot(28,this,[this,token,pass]{
     if(layoutGeneration!=token)return;
     publishDock(dock->height(),dock->width());
     if(!pass)QTimer::singleShot(215,this,[this,token]{if(token==layoutGeneration)checkDock(1);});
   });
 }
 void placeHiddenPanel(){
   // Xfce's old auto-hidden dock can become a floating toolbar after
   // rotation. Identify both its hidden landscape geometry and its live
   // 3 px reveal strip. Leave other panels and preferences untouched.
   if(!portraitLayout()||!lastWide.isValid()||lastWide.width()<=home->width()
      ||home->height()<=lastWide.height()+90)return;
   Id stale=0,trigger=0,pid=0,owner=0;int width=0,edge=0;
   for(Id w:props(root,"_NET_CLIENT_LIST")){
     if(w==dock->winId()||!props(w,"_NET_WM_WINDOW_TYPE").contains(atom("_NET_WM_WINDOW_TYPE_DOCK")))continue;
     XClassHint c{};
     if(!XGetClassHint(xd,w,&c))continue;
     const bool panel=c.res_class&&QString::fromUtf8(c.res_class).toLower()=="xfce4-panel";
     if(c.res_name)XFree(c.res_name);
     if(c.res_class)XFree(c.res_class);
     XWindowAttributes a{};Window child;int x,y;
     if(!panel||!XGetWindowAttributes(xd,w,&a)||a.map_state!=IsViewable||a.width>home->width()*.73||
        !XTranslateCoordinates(xd,w,root,0,0,&x,&y,&child))continue;
     // The old dock may still be flush against the wide edge (e.g.
     // 1019 + 49 == 1068) or already hidden beyond it. Both positions
     // are stale only if the matching reveal strip moved to portrait.
     const bool wasDocked=qAbs(y+a.height-lastWide.height())<=3;
     const bool wasHidden=y>=lastWide.height() && y<lastWide.height()+160;
     if(a.height>=24&&a.height<96&&(wasDocked||wasHidden)&&qAbs(x*2+a.width-lastWide.width())<=3){
       stale=w;pid=props(w,"_NET_WM_PID").value(0);width=a.width;
     }
     if(a.height<=6&&y+a.height==home->height()+dock->height()&&qAbs(x*2+a.width-home->width())<=3){
       trigger=w;owner=props(w,"_NET_WM_PID").value(0);edge=a.width;
     }
   }
   if(stale&&trigger&&pid&&pid==owner&&width==edge){
      if(tracing)qInfo()<<"rotate-panel"<<width;
      XMoveWindow(xd,stale,(home->width()-width)/2,home->height()+dock->height()+70);
      XFlush(xd);
   }
 }
 void fitScreen(){
   if(!portraitLayout())releasePortrait();
   else{
     for(Id w:ids)fitClipped(w);
     placeHiddenPanel();
     // The reveal strip may be configured later than the root window.
     if(!isTyping){
       const int token=layoutGeneration;
       QTimer::singleShot(480,this,[this,token]{
         if(token==layoutGeneration&&!isTyping)placeHiddenPanel();
       });
     }
   }
   checkDock();
 }
 QTimer relayout;
 QRect rootRect() const {
  QScreen *screen=QGuiApplication::primaryScreen();
  const qreal scale=screen?qMax(qreal(1),screen->devicePixelRatio()):1;
  Window rr;int x,y; unsigned int w,h,b,d;
  if(XGetGeometry(xd,root,&rr,&x,&y,&w,&h,&b,&d)&&w>=320&&h>=180)
     return QRect(0,0,qRound(w/scale),qRound(h/scale));
  return screen?screen->geometry():QRect();
 }
 void syncViewport(){
  const QRect box=rootRect();
  if(!box.isValid())return;
  screenChanged(box);
  const int bh=box.height()<650||isTyping?44:72;
  if(home->size()==QSize(box.width(),box.height()-bh)&&dock->size()==QSize(box.width(),bh)
     &&dock->y()==box.height()-bh&&dock->x()==0)return;
  layout(box);
 }
 void layout(){layout(rootRect());}
 void layout(QRect rect){
  if(!rect.isValid())return;
  if(sliding&&home->width()!=rect.width())abortMotion();
  if(parked){
     parkTimeout.stop();waitingReveal=false;parked=false;
     if(!visible&&!sliding)home->hide();
  }
  if(tracing)qInfo()<<"viewport"<<rect.width()<<rect.height();
  screenChanged(rect);
  ++layoutGeneration;
  if(!isTyping&&rect.width()>=1450&&rect.height()>=775)lastWide=rect;
  int bh=rect.height()<650||isTyping?44:72;
  home->setGeometry(0,0,rect.width(),rect.height()-bh);
  dock->setGeometry(0,rect.height()-bh,rect.width(),bh);
  publishDock(bh,rect.width());
  XSync(xd,False);
  reflow.start(160);
  adjustInputSpace();
 }
 const bool reuseSurface=!qEnvironmentVariableIsSet("PAD_COLD_WINDOW")
     &&qEnvironmentVariable("QSG_RHI_BACKEND")=="vulkan";
 bool parked=false,waitingReveal=false;
 QTimer parkTimeout;
 void stowDeck(){
  waitingReveal=false;parkTimeout.stop();
  if(!reuseSurface||isTyping||!home->isVisible()){
     home->hide();
     if(parked)home->setPosition(0,0);
     parked=false;return;
  }
  // Keep a just-used swap chain briefly, wholly outside the root. Do not
  // leave an input-only overlay on top of the user's next application.
  parked=true;
  home->setPosition(-home->width()-72,0);
  parkTimeout.start(13500);
 }
 void presentDeck(){
  waitingReveal=false;parkTimeout.stop();
  if(parked){home->setPosition(0,0);parked=false;}
  else home->show();
  home->raise();dock->raise();
 }
 void showSlide(){
  if(!parked){presentDeck();return;}
  parkTimeout.stop();waitingReveal=true;home->requestUpdate();
  const int epoch=rev;
  QTimer::singleShot(27,this,[this,epoch]{
     if(epoch==rev&&waitingReveal&&sliding)presentDeck();
  });
 }
 void focusDeck(){
  presentDeck();
  QTimer::singleShot(25,this,[this]{if(visible){XSetInputFocus(xd,home->winId(),RevertToPointerRoot,CurrentTime);XFlush(xd);}});
 }
 void stageOthers(){
  preheat.stop();
  waitingImages.clear();
  for(int j=3;j<qMin<int>(winList.size(),16);++j){
    const auto item=winList.at(j).toMap();
    if(!item.value("mini").toBool())waitingImages<<item.value("wid").toUInt();
  }
  if(!waitingImages.isEmpty())preheat.start(330);
 }
 void landDeck(){
  // The three on-screen windows have already been sampled. Complete the gesture
  // before doing any extra X11 readbacks for offscreen thumbnails.
  leaveInput();
  current=1;visible=true;emit landed();emit state();focusDeck();
  stageOthers();
 }
 Q_INVOKABLE void showPage(int p){
  syncViewport();
  if(!visible)leaveInput();
  abortMotion();
  if(p==1){++rev;scan(true);}else scan(false);
  current=p;visible=true;emit state();
  if(p==1)stageOthers();
  focusDeck();
 }
 Q_INVOKABLE void dismiss(){abortMotion();visible=false;stowDeck();emit state();if(ids.contains(active))sendEventX(active,"_NET_ACTIVE_WINDOW",2,CurrentTime,0);}
 Q_INVOKABLE void toggle(int p){if(visible&&current==p)dismiss();else showPage(p);}
 Q_INVOKABLE void flip(int dir){
  scan();if(ids.isEmpty()){showPage(0);return;}
  int i=ring.indexOf(active);
  activate(ring.at((i+dir+ring.size())%ring.size()));
 }
 Q_INVOKABLE void activate(int w){
  if(!ids.contains(w))return;
  Id was=active;
  if(was!=Id(w))leaveInput();
  active=w;dismiss();emit compatibility();
  Id dest=props(w,"_NET_WM_DESKTOP").value(0,0xffffffff);
  if(dest!=0xffffffff&&dest!=props(root,"_NET_CURRENT_DESKTOP").value(0))sendEventX(root,"_NET_CURRENT_DESKTOP",dest,CurrentTime);
  XMapRaised(xd,w);sendEventX(w,"_NET_ACTIVE_WINDOW",2,CurrentTime,active);
  active=w;
  if(portraitLayout())QTimer::singleShot(90,this,[this,w]{fitClipped(w);});
  if(was!=w){prepareThumbs(was);if(isTyping||lifted)adjustInputSpace();}
 }
 Q_INVOKABLE void launch(QString key,bool fresh=false){
  if(!paths.contains(key)){message("应用入口还未安装");return;}
  if(!fresh&&key!="work"&&key!="office"){
   for(Id w:ids)if(hints.value(w)==key){activate(w);return;}
  }
  QProcess proc;proc.setWorkingDirectory(QDir::homePath());
  if(key=="work"||key=="transfer"){proc.setProgram("thunar");proc.setArguments({paths[key]});}
  else {proc.setProgram("gio");proc.setArguments({"launch",paths[key]});}
  auto env=QProcessEnvironment::systemEnvironment();
  for(auto k:{"QSG_RHI_BACKEND","VK_DRIVER_FILES","VK_ICD_FILENAMES","QSG_INFO","LD_LIBRARY_PATH","QT_QUICK_BACKEND","QT_QPA_PLATFORM","QSG_RENDER_LOOP","WRAPPER_SURFACE_FORMAT","PAD_BENCH"})env.remove(k);
  env.insert("DISPLAY",qEnvironmentVariable("DISPLAY"));
  env.remove("GDK_CORE_DEVICE_EVENTS");
  env.insert("MOZ_USE_XINPUT2","1");
  if(QStringList{"terminal","code","files","work","transfer","archive","settings","rename"}.contains(key)){
    env.insert("PADTOUCH_SOCKET",base+"touch.sock");
    QString mods=env.value("GTK_MODULES");
    env.insert("GTK_MODULES",(mods.isEmpty()?QString():mods+":")+QCoreApplication::applicationDirPath()+"/libpadtouch.so");
  }
  proc.setProcessEnvironment(env);
  if(!proc.startDetached()){message("应用启动失败");return;}
  leaveInput();dismiss();message("正在打开");
 }
 Q_INVOKABLE int swipeOwner(int w,const QString &caption){
  if(!visible||current!=1||sliding||!ids.contains(w)||caption!=title(w))return -1;
  return int(props(w,"_NET_WM_PID").value(0));
 }
 Q_INVOKABLE void closeFromSwipe(int w,int owner,const QString &caption){
  if(owner<0||swipeOwner(w,caption)!=owner){message("窗口已变化，请重新选择");return;}
  askClose(w);
 }
 Q_INVOKABLE void askClose(int w){
  if(!visible||current!=1||sliding||!ids.contains(w))return;
  if(!props(root,"_NET_CLIENT_LIST").contains(Id(w)))return;
  if(!props(w,"WM_PROTOCOLS").contains(atom("WM_DELETE_WINDOW"))){
    message("请回到应用内退出");return;
  }
  // Reactivating a file name field can emit an IME hint. The close button
  // belongs to the overview. Wait for the next actual input touch.
  closeTap.start();
  activate(w);
  sendEventX(w,"_NET_CLOSE_WINDOW",CurrentTime,2);
 }
 Q_INVOKABLE void arrange(int w,int mode){
  if(!ids.contains(w))return;
  if(mode==3){XIconifyWindow(xd,w,0);XFlush(xd);return;}
  autoPortrait.remove(w);
  if(portraitLayout())visitedPortrait.insert(w);
  if(lifted==Id(w)){lifted=0;liftedPid=0;}
  if(mode==2)split.remove(w);else split[w]=mode;
  activate(w);
  sendEventX(w,"_NET_WM_STATE",mode==2?1:0,atom("_NET_WM_STATE_MAXIMIZED_HORZ"),atom("_NET_WM_STATE_MAXIMIZED_VERT"),2);
  if(mode==2)return;
  QTimer::singleShot(125,this,[this,w,mode]{tile(w,mode);});
 }
 void tile(int w,int mode){
   if(!ids.contains(w))return;
   auto ext=props(w,"_NET_FRAME_EXTENTS"),wa=props(root,"_NET_WORKAREA");
   int width=home->width(),h=home->height(),top=wa.value(1,27);
   int l=ext.value(0),r=ext.value(1),t=ext.value(2),b=ext.value(3);
   int ww=width/2-l-r,hh=h-top-t-b;
   if(width<1150){ww=width-l-r;mode=0;}
   if(hh<130||ww<230)return;
   sendEventX(w,"_NET_MOVERESIZE_WINDOW",1|(15<<8)|(2<<12),mode?width/2:0,top,ww,hh);
 }
 Q_INVOKABLE void original(){QCoreApplication::quit();}
signals:void thumbnails();void landed();void compatibility();void slideChanged();void progress();void keyboardMode();void changed();void state();void tip();
};
