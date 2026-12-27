#include <QQuickGraphicsDevice>
#include <QThread>

int main(int argc,char **argv){
 // Both views use the same X11 screen and Vulkan format. Keep the bottom
 // bar alive for the lifetime of the transient overview and lend its RHI.
 const bool shareVulkan=qEnvironmentVariable("QSG_RHI_BACKEND")=="vulkan";
 if(shareVulkan) {
   qputenv("QSG_RENDER_LOOP","basic");
 }
 XInitThreads();
 QGuiApplication app(argc,argv);app.setQuitOnLastWindowClosed(false);
 app.setApplicationName("PadShell");app.setFont(QFont("Noto Sans CJK SC",11));
 auto path=QDir::homePath()+"/.local/share/padtouch-preview/ui.sock";
 QLocalSocket existing;existing.connectToServer(path);
 if(existing.waitForConnected(220)){existing.write("home\n");existing.waitForBytesWritten(200);return 0;}
 QLocalServer::removeServer(path);QLocalServer server;if(!server.listen(path))return 1;
 xd=XOpenDisplay(nullptr);if(!xd)return 2;root=DefaultRootWindow(xd);XSetErrorHandler([](Display*,XErrorEvent*){return 0;});
 QQmlEngine engine;auto art=new Art;engine.addImageProvider("art",art);
 std::unique_ptr<Shell> owner;
 QQuickView barView(&engine,nullptr),mainView(&engine,nullptr);
 if(shareVulkan){
    barView.setPersistentGraphics(true);
    barView.setPersistentSceneGraph(true);
    QObject::connect(&barView,&QQuickWindow::sceneGraphInitialized,&mainView,[&]{
      auto rhi=barView.rhi();
      if(barView.thread()!=QThread::currentThread()||!rhi||mainView.rhi())return;
      if(barView.rendererInterface()->graphicsApi()!=QSGRendererInterface::Vulkan)return;
      mainView.setVulkanInstance(barView.vulkanInstance());
      mainView.setGraphicsDevice(QQuickGraphicsDevice::fromRhi(rhi));
    },Qt::DirectConnection);
 }
 mainView.setFlags(Qt::FramelessWindowHint|Qt::X11BypassWindowManagerHint|Qt::WindowStaysOnTopHint);
 barView.setFlags(Qt::FramelessWindowHint|Qt::Tool|Qt::WindowStaysOnTopHint|Qt::WindowDoesNotAcceptFocus);
 barView.setTitle("Pad Shell dock");mainView.setTitle("Pad Shell");
 owner=std::make_unique<Shell>(&mainView,&barView,art);
 Shell& shell=*owner;
 engine.rootContext()->setContextProperty("bridge",&shell);
 auto load=[](QQuickView &v,QString f){
  v.setColor(QColor("#16243b"));v.setResizeMode(QQuickView::SizeRootObjectToView);
  v.setSource(QUrl::fromLocalFile(QDir::currentPath()+"/"+f));
  return v.status()==QQuickView::Ready;
 };
 if(!load(mainView,"Home.qml")||!load(barView,"Dock.qml"))return 3;
 barView.create();mainView.create();
 Id ty=atom("_NET_WM_WINDOW_TYPE_DOCK");
 XChangeProperty(xd,barView.winId(),atom("_NET_WM_WINDOW_TYPE"),XA_ATOM,32,PropModeReplace,(unsigned char*)&ty,1);
 Id flags[]={atom("_NET_WM_STATE_ABOVE"),atom("_NET_WM_STATE_SKIP_TASKBAR"),atom("_NET_WM_STATE_SKIP_PAGER"),atom("_NET_WM_STATE_STICKY")};
 XChangeProperty(xd,barView.winId(),atom("_NET_WM_STATE"),XA_ATOM,32,PropModeReplace,(unsigned char*)flags,4);
 Id sticky=0xffffffff;
 XChangeProperty(xd,barView.winId(),atom("_NET_WM_DESKTOP"),XA_CARDINAL,32,PropModeReplace,(unsigned char*)&sticky,1);
 QObject::connect(&server,&QLocalServer::newConnection,&shell,[&]{auto* peer=server.nextPendingConnection();peer->deleteLater();shell.showPage(0);});
 auto observeScreen=[&](QScreen *screen){
   if(!screen)return;
   QObject::connect(screen,&QScreen::geometryChanged,&shell,[&]{if(!shell.relayout.isActive())shell.relayout.start(24);});
 };
 observeScreen(app.primaryScreen());
 QObject::connect(&app,&QGuiApplication::primaryScreenChanged,&shell,[&](QScreen *s){
    observeScreen(s);shell.relayout.start(24);
 });
 for(int delay:{700,1800,4000,9000,18000})QTimer::singleShot(delay,&shell,[&]{shell.syncViewport();});
 shell.layout();barView.show();
 QTimer::singleShot(320,&shell,[&]{shell.layout();shell.showPage(0);});
 bool recording=qEnvironmentVariableIsSet("PAD_BENCH");QElapsedTimer tm;tm.start();int frames=0;double last=0;
 if(recording)QObject::connect(&mainView,&QQuickWindow::frameSwapped,&app,[&]{
   double now=tm.nsecsElapsed()/1000000.0;
   if(now-last>90)qInfo()<<"burst";
   qInfo()<<"frame"<<++frames<<now;last=now;
 },Qt::QueuedConnection);
 QObject::connect(&app,&QGuiApplication::aboutToQuit,&shell,[&]{shell.releaseInputSpace();shell.releasePortrait();});
 int rc=app.exec();mainView.setSource(QUrl());barView.setSource(QUrl());return rc;
}
#include "shell.moc"
