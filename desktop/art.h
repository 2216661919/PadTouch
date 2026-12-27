#pragma once
// Images are generated once per scene and kept in texture memory by Qt Quick.
class Art:public QQuickImageProvider {
public:
 QMap<unsigned long,QImage> thumbs;
 Art():QQuickImageProvider(QQuickImageProvider::Image){}
 QImage requestImage(const QString& id,QSize *out,const QSize&) override{
  QImage img;
  if(id=="landscape")img=landscape();
  else if(id.startsWith("snap/"))img=thumbs.value(id.section('/',1,1).toULong());
  else img=icon(id);
  if(out)*out=img.size();return img;
 }
 static QImage landscape(){
  int w=1920,h=1280;
  QImage im(w,h,QImage::Format_RGB32);QPainter p(&im);p.setRenderHint(QPainter::Antialiasing);
  QLinearGradient sky(0,0,0,1280);sky.setColorAt(0,QColor("#142445"));sky.setColorAt(.36,QColor("#496698"));
  sky.setColorAt(.58,QColor("#cb9796"));sky.setColorAt(.68,QColor("#f3caa1"));sky.setColorAt(1,QColor("#203f65"));p.fillRect(im.rect(),sky);
  QRadialGradient sun(1450,721,760);sun.setColorAt(0,QColor(255,209,145,180));sun.setColorAt(.42,QColor(255,171,126,81));sun.setColorAt(1,Qt::transparent);
  p.fillRect(im.rect(),sun);
  QRandomGenerator rng(837);
  p.setPen(Qt::NoPen);
  for(int i=0;i<118;i++){p.setBrush(QColor(238,245,255,rng.bounded(42,150)));qreal r=.45+rng.generateDouble()*1.6;p.drawEllipse(QPointF(rng.bounded(w),rng.bounded(460)),r,r);}
  p.setBrush(QColor("#fff1d4"));p.drawEllipse(QPointF(1463,685),70,70);
  QLinearGradient lake(0,790,0,1280);lake.setColorAt(0,QColor("#edb696"));lake.setColorAt(.34,QColor("#9e8293"));lake.setColorAt(1,QColor("#213450"));
  p.fillRect(QRect(0,790,w,490),lake);
  for(int i=0;i<1760;i++){
   double x=rng.bounded(w),y=790+rng.bounded(490),sz=rng.bounded(12,105);
   p.fillRect(QRectF(x,y,sz,1.1),QColor(255,214,173,rng.bounded(3,28)));
   if(i<380){double v=y-790,u=(rng.generateDouble()-.5)*(80+.6*v);p.fillRect(QRectF(1463+u,y,2+sz*.48,1.8),QColor(255,228,172,rng.bounded(25,135)));}
  }
  auto ridge=[&](QList<QPointF> pts,int base,QColor color,int rough){
   QPainterPath path;path.moveTo(pts.first().x(),base);path.lineTo(pts.first());
   std::function<void(QPointF,QPointF)> step=[&](QPointF a,QPointF b){
    if(b.x()-a.x()<4){path.lineTo(b);return;}
    QPointF mid=(a+b)/2;mid.ry()+=(rng.generateDouble()-.5)*rough*std::pow((b.x()-a.x())/140,.76);step(a,mid);step(mid,b);
   };
   for(int i=1;i<pts.size();i++)step(pts[i-1],pts[i]);
   path.lineTo(pts.last().x(),base);path.closeSubpath();p.fillPath(path,color);
  };
  ridge({{0,520},{320,652},{505,590},{680,677},{852,625},{965,671},{1030,638},{1160,716},{1375,768},{1585,733},{1690,655},{1840,621},{1920,522}},790,QColor("#9b8294"),42);
  ridge({{0,445},{125,431},{218,522},{285,494},{504,633},{625,595},{825,704},{930,701},{1180,790},{1360,811}},812,QColor("#5e668a"),34);
  ridge({{1290,836},{1460,791},{1594,784},{1712,716},{1768,732},{1920,612}},839,QColor("#686280"),38);
  ridge({{0,531},{265,649},{345,643},{680,792},{802,798},{990,863},{1250,875}},879,QColor("#38496c"),37);
  ridge({{1190,925},{1370,898},{1590,823},{1655,831},{1920,693}},935,QColor("#343f61"),38);
  ridge({{0,650},{202,727},{290,750},{472,865},{615,878},{865,953},{1090,968}},970,QColor("#192e4d"),39);
  ridge({{978,1290},{1102,1215},{1270,1155},{1480,1114},{1640,1029},{1788,1003},{1920,938}},1290,QColor("#122440"),42);
  ridge({{0,812},{166,925},{415,1000},{654,1145},{922,1216},{1034,1295}},1298,QColor("#0e203b"),48);
  for(int i=0;i<145;i++){
   int x=rng.bounded(0,460);int y=798+int(.48*x)+rng.bounded(12,48),hei=rng.bounded(22,112);
   p.setPen(QPen(QColor("#0e203b"),2));p.drawLine(x,y,x,y+hei);
   p.setPen(Qt::NoPen);p.setBrush(QColor("#0e203b"));
   for(int j=1;j<8;j++){double r=hei*.020*j;p.drawPolygon(QPolygonF({QPointF(x,y+hei*.108*(j-1)),QPointF(x-r,y+hei*.14*j),QPointF(x+r,y+hei*.14*j)}));}
  }
  return im;
 }
 static QImage icon(QString k){
  QImage im(192,192,QImage::Format_ARGB32_Premultiplied);im.fill(Qt::transparent);QPainter p(&im);p.scale(2,2);p.setRenderHint(QPainter::Antialiasing);
  const QMap<QString,QString> system={{"base","libreoffice-base"},{"math","libreoffice-math"},{"draw","libreoffice-draw"},{"wallet","kwalletmanager"},{"about","org.xfce.about"},{"rename","org.xfce.filemanager"},{"office","libreoffice-main"}};
  if(system.contains(k)){
    QImage sym(qEnvironmentVariable("PREFIX")+"/share/icons/hicolor/128x128/apps/"+system.value(k)+".png");
    if(!sym.isNull()){
      p.setBrush(QColor("#f2f6ff"));p.setPen(Qt::NoPen);p.drawRoundedRect(QRectF(1,1,94,94),23,23);
      p.setRenderHint(QPainter::SmoothPixmapTransform);p.drawImage(QRectF(13,13,70,70),sym);
      return im;
    }
  }
  QStringList keys={"codex","files","browser","code","terminal","writer","calc","slides","archive","settings","work","office","transfer"};
  QStringList colors={"8056fa-2447da","65cafa-1775e9","fc8c38-da2772","5f8aff-4a38cd","404869-111934","47c6ff-1265ec","50ddad-069568","ffb850-f15733","a0b0cc-526580","51e2cc-078b9d","fd8056-c22652","849dbc-3d558e","24d6bb-087f90"};
  auto pair=colors.value(keys.indexOf(k),colors.last()).split('-');
  QLinearGradient grad(26,2,77,96);grad.setColorAt(0,QColor("#"+pair.first()));grad.setColorAt(1,QColor("#"+pair.last()));p.setPen(Qt::NoPen);p.setBrush(grad);
  p.drawRoundedRect(QRectF(1,1,94,94),23,23);
  auto line=[&](QColor c,double n=5){p.setBrush(Qt::NoBrush);p.setPen(QPen(c,n,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));};
  auto fill=[&](QColor c){p.setPen(Qt::NoPen);p.setBrush(c);};
  auto box=[&](double x,double y,double w,double h,double r){p.drawRoundedRect(QRectF(x,y,w,h),r,r);};
  QColor white("#ffffff");

  if(k=="codex"||k=="terminal"||k=="code"){
   if(k=="codex"){fill(QColor(255,255,255,51));box(10,14,76,68,19);line(white,6);p.drawPolyline(QPolygonF({{26,33},{41,48},{26,63}}));p.drawLine(49,63,70,63);}
   if(k=="terminal"){line(QColor("#91fee8"),5);p.drawPolyline(QPolygonF({{21,30},{40,48},{21,66}}));line(white);p.drawLine(46,66,74,66);}
   if(k=="code"){line(white,5.8);p.drawPolyline(QPolygonF({{31,32},{15,48},{31,64}}));p.drawPolyline(QPolygonF({{65,32},{81,48},{65,64}}));line(QColor("#b8d8ff"));p.drawLine(55,24,41,72);}
  }else if(k=="transfer"){
   fill(QColor("#92f3e8"));box(13,19,33,24,7);box(13,26,70,47,9);
   fill(white);box(13,32,70,45,9);
   line(QColor("#088890"),4.4);
   p.drawPolyline(QPolygonF({{29,48},{64,48},{56,40}}));
   p.drawPolyline(QPolygonF({{66,61},{31,61},{39,69}}));
  }else if(k=="files"){
   fill(QColor("#b7ecff"));box(13,24,34,28,7);box(13,30,70,42,8);fill(white);box(13,37,70,37,8);
  }else if(k=="browser"){
   fill(QColor("#ffcf78"));p.drawEllipse(15,15,66,66);fill(QColor("#7a3fda"));p.drawEllipse(25,25,46,46);fill(white);
   p.drawPolygon(QPolygonF({{63,29},{52,53},{33,66},{43,42}}));fill(QColor("#f36b57"));p.drawPolygon(QPolygonF({{63,29},{52,53},{43,42}}));
  }else if(k=="settings"){
   line(white,7);p.drawEllipse(25,25,46,46);p.translate(48,48);
   for(int k=0;k<8;k++){p.drawLine(0,-24,0,-30);p.rotate(45);}fill(white);p.drawEllipse(-9,-9,18,18);
  }else if(k=="work"){
   line(white,6);p.drawPolyline(QPolygonF({{21,36},{74,36},{58,21}}));p.drawPolyline(QPolygonF({{75,60},{22,60},{38,75}}));
  }else if(k=="archive"){
   fill(QColor("#ffe8c1"));box(20,21,56,57,7);fill(QColor("#e68839"));box(43,22,9,43,1);fill(white);box(38,44,19,18,5);
  }else if(k=="slides"){
   fill(white);box(17,21,62,45,7);line(white);p.drawLine(48,64,48,77);p.drawLine(32,78,64,78);fill(QColor("#ff8356"));p.drawPolygon(QPolygonF({{40,32},{40,55},{60,44}}));
  }else{
   fill(white);box(22,15,52,66,7);line(QColor("#"+pair.last()),4);
   for(int j=0;j<4;j++)p.drawLine(32,32+11*j,(j==3&&k!="calc")?52:64,32+11*j);if(k=="calc")p.drawLine(45,32,45,65);
  }
  return im;
 }
};
