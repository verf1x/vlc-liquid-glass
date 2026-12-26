// Local VLC 3 Qt interface customisation, GPL-2.0-or-later
#pragma once
#include <QGraphicsEffect>
#include <QToolButton>
#include <QMenuBar>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QFontDatabase>
#include <QRegularExpression>
#include <QScopedValueRollback>
#include <QPointer>
#include <QTimer>
#undef msleep
#include <QThread>
#include <QHBoxLayout>
#include <QWindow>
#include <QFile>
#include <QMouseEvent>
#include <QMainWindow>
#include <QAbstractButton>
#include <QStyleFactory>
#include <QProxyStyle>
#include <QSlider>
#include <QSizeGrip>
#include <QElapsedTimer>
#include <QLabel>
#include <QDialog>
#include <QDialogButtonBox>
#include <QWidgetAction>
#include <QBackingStore>
#include <QAbstractItemView>
#include <QMessageBox>
#include <QFrame>
#include <QKeyEvent>
#include <vlc_vout.h>
#include <vlc_image.h>
#include <vlc_picture.h>
#include <cmath>

namespace Glass {
class IconStyle final: public QProxyStyle {
public:
    explicit IconStyle(const QString &name):QProxyStyle(QStyleFactory::create(name)){setObjectName(name);}
    QIcon standardIcon(StandardPixmap key,const QStyleOption *option=nullptr,const QWidget *widget=nullptr) const override {
        switch(key){
            #include "iconmap.hpp"
            default:return QProxyStyle::standardIcon(key,option,widget);
        }
    }
};
class CaptionButton final: public QToolButton {
    int role;
    QWidget *owner;
public:
    CaptionButton(QWidget *parent,QWidget *mw,int kind):QToolButton(parent),role(kind),owner(mw){}
    void paintEvent(QPaintEvent *ev) override {
        QToolButton::paintEvent(ev);
        const bool restore=owner->isMaximized()||owner->isFullScreen();
        const auto glyph=role==0?QStyle::SP_TitleBarMinButton:role==2?QStyle::SP_TitleBarCloseButton:
                         restore?QStyle::SP_TitleBarNormalButton:QStyle::SP_TitleBarMaxButton;
        const int size=role==1?14:18;
        QPainter p(this);
        style()->standardIcon(glyph,nullptr,this).paint(&p,QRect((width()-size)/2,(height()-size)/2,size,size));
    }
};

class MediaBadge final: public QWidget {
public:
    QString title;
    explicit MediaBadge(QWidget *parent):QWidget(parent){}
    static QFont titleFont(){QFont f("Inter",10,QFont::DemiBold);return f;}
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);p.setRenderHints(QPainter::Antialiasing|QPainter::TextAntialiasing);
        QLinearGradient g(0,0,0,height());
        g.setColorAt(0,QColor(35,34,40,204));g.setColorAt(1,QColor(20,19,23,214));
        p.setBrush(g);p.setPen(QPen(QColor(255,255,255,58),1));
        p.drawRoundedRect(QRectF(rect()).adjusted(.5,.5,-.5,-.5),17,17);
        p.setBrush(QColor(255,255,255,26));p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(18,17),10.,10.);
        p.setBrush(Qt::white);
        p.setPen(QPen(Qt::white,1.35,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.drawPolygon(QPolygonF()<<QPointF(16.5,13.7)<<QPointF(21.5,17)<<QPointF(16.5,20.3));
        p.setFont(titleFont());p.setPen(Qt::white);
        p.drawText(rect().adjusted(35,0,-15,0),Qt::AlignVCenter|Qt::AlignLeft|Qt::TextSingleLine,
                   p.fontMetrics().elidedText(title,Qt::ElideMiddle,width()-50));
    }
};
static QImage live;
static QPointer<QWidget> player;
static double frameAspect=0.;
// A separable binomial blur on a reduced strip from the top of the video.
// Cache the strip independently from the sharp label, icons and lens.
static QImage headerBlur(const QImage &frame){
    if(frame.isNull())return {};
    static qint64 key=0;
    static QImage cached;
    if(key==frame.cacheKey())return cached;
    auto layer=frame.copy(0,0,frame.width(),qMax(1,frame.height()/6))
        .scaled(96,12,Qt::IgnoreAspectRatio,Qt::SmoothTransformation).convertToFormat(QImage::Format_RGB32);
    constexpr int kernel[]={1,6,15,20,15,6,1};
    for(int pass=0;pass<4;++pass){
        auto src=layer.copy();
        for(int y=0;y<layer.height();++y){
            auto row=reinterpret_cast<QRgb*>(layer.scanLine(y));
            for(int x=0;x<layer.width();++x){
                int r=0,g=0,b=0;
                for(int i=-3;i<=3;++i){
                    const bool vertical=pass%2;
                    auto c=src.pixel(qBound(0,x+(vertical?0:i),src.width()-1),qBound(0,y+(vertical?i:0),src.height()-1));
                    r+=qRed(c)*kernel[i+3];g+=qGreen(c)*kernel[i+3];b+=qBlue(c)*kernel[i+3];
                }
                r/=64;g/=64;b/=64;
                int gray=qGray(r,g,b);
                row[x]=pass==3?qRgb((gray+r)/2,(gray+g)/2,(gray+b)/2):qRgb(r,g,b);
            }
        }
    }
    key=frame.cacheKey();cached=layer;return cached;
}
static void paintHeader(QPainter &paint,const QRect &bounds,const QImage &soft){
    // Apply opacity to the material only. Source-over on an opaque RGB
    // frame would otherwise leave the entire strip opaque.
    paint.save();
    if(!soft.isNull()){
        paint.setRenderHint(QPainter::SmoothPixmapTransform);
        paint.setOpacity(.77);
        paint.drawImage(bounds,soft);
        paint.setOpacity(1.);
    }
    QLinearGradient graphite(0,0,0,bounds.height());
    graphite.setColorAt(0,QColor(19,19,23,soft.isNull()?205:139));
    graphite.setColorAt(1,QColor(9,9,13,soft.isNull()?216:157));
    paint.fillRect(bounds,graphite);
    paint.restore();
}
class Sampler: public QThread {
public:
    vout_thread_t *output=nullptr;
    QImage next;
    double aspect=0.;
    void run() override {
        picture_t *src=nullptr;
        if(!vout_GetSnapshot(output,nullptr,&src,nullptr,nullptr,130000) && src){
            auto &format=src->format;
            aspect=double(format.i_visible_width)/qMax(1u,format.i_visible_height);
            if(format.i_sar_den && format.i_sar_num)aspect*=double(format.i_sar_num)/format.i_sar_den;
            image_handler_t *handler=image_HandlerCreate(output);
            if(handler){
                video_format_t fmt;
                video_format_Init(&fmt,VLC_CODEC_RGB32);
                fmt.i_width=fmt.i_visible_width=360;
                fmt.i_height=fmt.i_visible_height=202;
                fmt.i_sar_num=fmt.i_sar_den=1;
                fmt.i_rmask=0xff0000;fmt.i_gmask=0xff00;fmt.i_bmask=0xff;
                video_format_FixRgb(&fmt);
                picture_t *out=image_Convert(handler,src,&src->format,&fmt);
                if(out){
                    if(out->p[0].p_pixels && out->p[0].i_pitch>=1440 && out->p[0].i_lines>=202)
                        next=QImage(out->p[0].p_pixels,360,202,out->p[0].i_pitch,QImage::Format_RGB32)
                            .scaled(48,27,Qt::IgnoreAspectRatio,Qt::SmoothTransformation)
                            .scaled(360,202,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
                    picture_Release(out);
                }
                video_format_Clean(&fmt);
                image_HandlerDelete(handler);
            }
            picture_Release(src);
        }
        vlc_object_release(output);
    }
    ~Sampler(){wait();}
};

// Render the original Qt widgets, including hover states, into a refracting surface.
class Surface final: public QGraphicsEffect {
    QWidget *panel;
    QTimer clock;
    QElapsedTimer elapsed;
    QPointF pos;
    double strength=0;
    bool top;
    bool combo=false,buttons=false,wide=false;
    bool layoutChanged=true;
    bool pendingFrame=true;
    qint64 frameKey=0;
    void present(){
        if(!wide||buttons||!panel->isWindow()){update();return;}
        // A translucent popup has a separate native backing store. Qt can
        // repaint only the changed action, cutting off a moving lens. Compose
        // the complete popup in its own coordinates before presenting it.
        auto handle=panel->windowHandle();
        auto store=panel->backingStore();
        if(!handle||!handle->isExposed()||!store||store->size()!=panel->size()||
           panel->testAttribute(Qt::WA_WState_InPaintEvent)){
            pendingFrame=true;panel->update();return;
        }
        pendingFrame=false;frameKey=live.cacheKey();
        const QRegion area(panel->rect());
        // Render into an independent pixmap: Qt uses the backing store as
        // the paint redirection target for menu text and embedded controls.
        const QPixmap composed=panel->grab(panel->rect());
        if(composed.isNull()||!panel->isVisible())return;
        store->beginPaint(area);
        {
            QPainter canvas(store->paintDevice());
            canvas.setCompositionMode(QPainter::CompositionMode_Source);
            canvas.drawPixmap(panel->rect(),composed);
        }
        store->endPaint();
        store->flush(area,handle);
    }
    QSizeF span;
    double gleam=0;
    QRectF rowAt(QPoint local) const {
        QRect r;
        if(auto menu=qobject_cast<QMenu*>(panel)){
            auto a=menu->activeAction();
            if(!a)a=menu->actionAt(local);
            if(!a||!a->isEnabled()||a->isSeparator()||!a->isVisible())return {};
            if(auto embedded=qobject_cast<QWidgetAction*>(a)){
                auto b=qobject_cast<QAbstractButton*>(panel->childAt(local));
                if(!embedded->defaultWidget()||!b||!b->isEnabled())return {};
                r=QRect(b->mapTo(panel,QPoint()),b->size());
            }else{
                r=menu->actionGeometry(a);
                if(!r.isValid())return {};
                // Qt may keep the old action width after a popup resize.
                // Preserve column boundaries only for actual multi-column menus.
                bool columns=false;
                for(auto other:menu->actions()){
                    if(other==a||other->isSeparator()||!other->isVisible())continue;
                    auto cell=menu->actionGeometry(other);
                    if(cell.isValid() && (cell.left()>r.right()||cell.right()<r.left())){
                        columns=true;break;
                    }
                }
                if(columns)r.adjust(-3,0,3,0);
                else {r.setLeft(4);r.setRight(menu->width()-5);}
            }
        }else if(combo){
            auto view=qobject_cast<QAbstractItemView*>(panel);
            if(!view)view=panel->findChild<QAbstractItemView*>();
            if(!view)return {};
            auto vp=view->viewport();
            auto index=view->currentIndex();
            if(!index.isValid())index=view->indexAt(vp->mapFrom(panel,local));
            if(!(index.flags()&Qt::ItemIsEnabled))return {};
            r=view->visualRect(index).intersected(vp->rect());
            if(r.height()<10)return {};
            r.translate(vp->mapTo(panel,QPoint()));
            r.setLeft(5);r.setRight(panel->width()-6);
        }else{
            auto b=qobject_cast<QAbstractButton*>(panel->childAt(local));
            if(!b||!b->isEnabled()||QApplication::activePopupWidget())return {};
            r=QRect(b->mapTo(panel,QPoint()),b->size());
        }
        return QRectF(r.intersected(panel->rect())).adjusted(1,1,-1,-1);
    }
    bool eventFilter(QObject *obj,QEvent *event) override {
        if(obj==panel){
            switch(event->type()){
            case QEvent::Hide:
                clock.stop();strength=0;span=QSizeF();break;
            case QEvent::Show:
                elapsed.restart();clock.start(8);layoutChanged=pendingFrame=true;break;
            case QEvent::Resize:case QEvent::ScreenChangeInternal:
                layoutChanged=pendingFrame=true;break;
            default:break;
            }
        }
        return QGraphicsEffect::eventFilter(obj,event);
    }
    QPoint localPoint(QPoint cursor) const {
        QWidget *host=panel->window();
        if(panel->property("floatingGlass").toBool() && host->parentWidget() && host->windowHandle()){
            // These native child hosts move through QWindow, not QWidget.
            return host->parentWidget()->mapFromGlobal(cursor)-host->windowHandle()->position()
                   -panel->mapTo(host,QPoint());
        }
        return panel->mapFromGlobal(cursor);
    }
    void follow(QPoint cursor){
        const double dt=qMin(64.,elapsed.nsecsElapsed()*1e-6);
        elapsed.restart();
        if(!panel->isVisible()){strength=0;return;}
        const QPoint local=localPoint(cursor);
        auto popup=QApplication::activePopupWidget();
        const QRectF target=wide?rowAt(local):QRectF();
        const bool inside=wide?target.isValid():panel->rect().contains(local) && (!popup || popup==panel->window());
        const bool redraw=wide&&!buttons&&(pendingFrame||live.cacheKey()!=frameKey);
        if(!inside && !strength){if(redraw)present();return;}
        QPointF goal(local.x()+.5,local.y()+.5);
        if(wide)goal=target.center();
        else if(panel->inherits("ControlsWidget") || panel->height()<=50)
            goal.setY(panel->height()*.5);
        double light=wide?qBound(target.left(),double(local.x()),target.right()):0.;
        if(!strength){pos=goal;span=target.size();gleam=light;}
        if(inside && strength==1 && pos==goal && (!wide||(!layoutChanged&&span==target.size() && gleam==light))){
            if(redraw)present();
            return;
        }
        if(inside){
            double step=1.-std::exp(-dt/(wide?35.:14.));
            pos+=(goal-pos)*step;
            if(wide){
                if(buttons)span+=(target.size()-span)*step;
                else {
                    // Only animate movement between rows. Width is a layout value.
                    span=target.size();pos.setX(goal.x());
                    if(layoutChanged){pos=goal;gleam=light;}
                }
                layoutChanged=false;
                if(std::abs(span.width()-target.width())+std::abs(span.height()-target.height())<.1)span=target.size();
                gleam+=(light-gleam)*step;
                if(std::abs(light-gleam)<.2)gleam=light;
            }
            if((pos-goal).manhattanLength()<.08)pos=goal;
        }
        strength+=(double(inside)-strength)*(1.-std::exp(-dt/(inside?24.:36.)));
        if(strength<.005)strength=0;
        if(strength>.995)strength=1;
        int interval=strength>0 && (!inside || strength<1 || pos!=goal || gleam!=light)?8:16;
        if(clock.interval()!=interval)clock.setInterval(interval);
        present();
    }
public:
    Surface(QWidget *p,bool head):QGraphicsEffect(p),panel(p),top(head){
        if(p->inherits("InputControlsWidget") || p->objectName()=="levelPanel")return;
        combo=p->property("glassPane").toString()=="combo" || p->property("glassPane").toString()=="popup";
        buttons=p->inherits("QDialogButtonBox");
        wide=buttons || combo || qobject_cast<QMenu*>(p);
        if(wide)p->installEventFilter(this);
        clock.setTimerType(Qt::PreciseTimer);
        elapsed.start();
        connect(&clock,&QTimer::timeout,this,[this]{follow(QCursor::pos());});
        if(!wide||p->isVisible())clock.start(16);
    }
    void draw(QPainter *p) override {
        QPoint offset;
        QPixmap pix=sourcePixmap(Qt::LogicalCoordinates,&offset,NoPad);
        if(pix.isNull())return;
        double d=pix.devicePixelRatio();
        QImage img(pix.size(),QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        int w=img.width(),h=img.height();
        const bool menu=wide&&!buttons;
        if(auto popup=qobject_cast<QMenu*>(panel)){
            for(auto a:popup->actions()){
                auto embedded=qobject_cast<QWidgetAction*>(a);
                if(!embedded||!a->isVisible())continue;
                auto child=embedded->defaultWidget();
                if(!child || child->window()!=popup)continue;
                QRectF rect(child->mapTo(popup,QPoint())-offset,child->size());
                QPainterPath corners;corners.addRect(rect);corners.addRoundedRect(rect,11,11);
                QPainter cut(&pix);cut.setRenderHint(QPainter::Antialiasing);
                cut.setCompositionMode(QPainter::CompositionMode_Clear);cut.fillPath(corners,Qt::black);
            }
        }
        bool floating=panel->property("floatingGlass").toBool();
        double radius=floating?qMin(32.*d,qMin(w,h)*.5):qMin(qMin(w,h)*.46,(menu?20.:9.)*d);
        const bool caption=panel->objectName()=="glassCaption";
        const bool strip=top&&(floating||caption);
        const bool dock=panel->inherits("ControlsWidget");
        const bool rail=panel->inherits("InputControlsWidget");
        if(strip)radius=0;
        QPainter paint(&img);
        paint.setRenderHint(QPainter::Antialiasing);
        QRectF box(.5,.5,w-1,h-1);
        QLinearGradient base(0,0,0,h);
        base.setColorAt(0,QColor(51,51,52,floating?192:255));base.setColorAt(1,QColor(25,25,26,floating?160:255));
        if(menu){
            base.setColorAt(0,QColor(56,56,61,216));
            base.setColorAt(1,QColor(22,22,25,204));
        }
        paint.setBrush(base);paint.setPen(Qt::NoPen);
        if(strip){
            const auto soft=caption?panel->window()->property("glassHeader").value<QImage>():headerBlur(live);
            paintHeader(paint,img.rect(),soft);
        }
        else if(!buttons)paint.drawRoundedRect(box,radius,radius);
        if((floating||menu)&&!strip&&!live.isNull()){
            paint.end();
            QRectF crop(0,top?0:160,360,42);
            auto parent=menu?player.data():panel->window()->parentWidget();
            if(frameAspect>0 && parent){
                const QRect viewport=parent->contentsRect();
                QSizeF frame=QSizeF(frameAspect,1.).scaled(viewport.size(),Qt::KeepAspectRatio);
                if(frame.isEmpty())return;
                QPointF origin=QPointF(parent->mapToGlobal(viewport.topLeft()))+
                    QPointF((viewport.width()-frame.width())*.5,(viewport.height()-frame.height())*.5);
                QPointF at=QPointF(panel->mapToGlobal(QPoint()))-origin;
                crop=QRectF(at.x()*360/frame.width(),at.y()*202/frame.height(),
                            panel->width()*360/frame.width(),panel->height()*202/frame.height());
                if(menu){
                    // Extend the blurred edge into letterboxing and detached menus.
                    crop.setSize(crop.size().boundedTo(QSizeF(360,202)));
                    crop.moveLeft(qBound(0.,crop.left(),360.-crop.width()));
                    crop.moveTop(qBound(0.,crop.top(),202.-crop.height()));
                }
            }
            for(int y=0;y<h;y++){
                QRgb *line=(QRgb*)img.scanLine(y);
                double t=(y+.5)/h;
                double edge=std::exp(-qMin(t,1-t)*(menu?qMax(13.,h/(5.*d)):13.));
                double v=crop.y()+crop.height()*(t+(menu?qMin(.15,10.*d/h):.15)*edge*(t<.5?1:-1));
                auto src=(const QRgb*)live.constScanLine(qBound(0,int(v),201));
                double mixY=qBound(0.,.5+qMin(v,202.-v)/12.,1.);
                for(int x=0;x<w;x++){
                    if(!qAlpha(line[x]))continue;
                    double u=(x+.5)/w-.5;
                    double bend=qMax(0.,1.-qMin(x,w-x)/(18.*d));
                    int column=int(crop.center().x()+u*crop.width()*(1-.06*edge-.06*bend*bend));
                    auto color=src[qBound(0,column,359)];
                    double coverage=mixY*qBound(0.,.5+qMin(column,360-column)/14.,1.);
                    double gain=.71-.00097*qGray(color);
                    gain*=coverage*(menu?.78:1.);
                    int glint=14+int(19*edge+8*bend*bend+10*(1-coverage));
                    int alpha=menu?qAlpha(line[x]):qAlpha(line[x])*186/192;
                    line[x]=qPremultiply(qRgba(glint+gain*qRed(color),glint+gain*qGreen(color),glint+gain*qBlue(color),alpha));
                }
            }
            paint.begin(&img);
        }
        paint.setRenderHint(QPainter::Antialiasing);
        if(menu){
            QLinearGradient bevel(0,0,w,h);
            bevel.setColorAt(0,QColor(255,255,255,34));
            bevel.setColorAt(.32,QColor(255,255,255,5));
            bevel.setColorAt(.74,QColor(0,0,0,10));
            bevel.setColorAt(1,QColor(255,255,255,18));
            paint.setBrush(bevel);paint.setPen(Qt::NoPen);
            paint.drawRoundedRect(box,radius,radius);
        }
        if(dock){
            for(auto b:panel->findChildren<QWidget*>()){
                const bool sound=b->inherits("SoundWidget");
                auto button=qobject_cast<QToolButton*>(b);
                if((!sound&&!button)||!b->isVisibleTo(panel)||b->inherits("PlayButton"))continue;
                QPoint pt=b->mapTo(panel,QPoint());
                double side=qMin(b->width(),b->height())*d;
                QRectF disc(pt.x()*d+.5,pt.y()*d+.5,side-1,side-1);
                bool on=button&&(button->isChecked()||button->isDown());
                QLinearGradient fill(disc.topLeft(),disc.bottomLeft());
                fill.setColorAt(0,on?QColor(255,176,112,112):QColor(255,255,255,34));
                fill.setColorAt(1,on?QColor(239,149,91,68):QColor(255,255,255,13));
                paint.setBrush(fill);
                paint.setPen(QPen(QColor(255,255,255,26),.8*d));
                paint.drawEllipse(disc);
            }
            if(w>=490*d && h<65*d){
                paint.setPen(QPen(QColor(255,255,255,48),d,Qt::SolidLine,Qt::RoundCap));
                for(double x:{w*.5-82*d,w*.5+82*d})
                    paint.drawLine(QPointF(x,h*.5-7*d),QPointF(x,h*.5+7*d));
            }
        }
        if(rail){
            paint.setPen(Qt::NoPen);
            paint.setBrush(QColor(12,10,19,44));
            paint.drawRoundedRect(box,radius,radius);
        }
        // Smooth (verf1x/smooth, liquid-glass a5b6ae9): bend + prism.
        // Warp the whole foreground strip, including gaps, never the hit targets.
        if(strength>0 && w>2 && h>2 && (!wide||!span.isEmpty())){
            double ry=qMin(30.*d,qMin(w,h)*.47),rx=ry;
            if(wide){rx=qMin(w*.5,span.width()*d*.5);ry=qMin(h*.5,span.height()*d*.5);}
            if(dock){
                const double unit=qMax(27,panel->property("lensButtonSize").toInt());
                // Ease into the larger central play button without snapping.
                double t=qBound(0.,1.-std::abs(pos.x()-panel->width()*.5)/(unit+5.),1.);
                const double diameter=unit+4.+8.*t*t*(3.-2.*t);
                ry=qMin(h*.47,diameter*d*.5);
                rx=qMin(w*.48,ry*1.12);
            }
            const double cx=qBound(rx,(pos.x()-offset.x())*d,w-rx);
            const double cy=dock?h*.5:qBound(ry,(pos.y()-offset.y())*d,h-ry);
            const QRectF lens(cx-rx,cy-ry,2*rx,2*ry);
            const QRect roi=lens.toAlignedRect()&img.rect();
            QImage src=pix.copy(roi).toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
            QImage warped=src.copy();
            const int xmax=src.width()-1,ymax=src.height()-1;
            const double lightX=(gleam-offset.x())*d;
            for(int y=0;y<=ymax;++y){
                QRgb *out=reinterpret_cast<QRgb*>(warped.scanLine(y));
                const double dy=roi.y()+y+.5-cy;
                for(int x=0;x<=xmax;++x){
                    const double dx=roi.x()+x+.5-cx;
                    // A long meniscus should bend glyphs locally, never stretch
                    // the distance between a label and its shortcut.
                    const double bend=wide?dx-qBound(-qMax(0.,rx-ry),dx,qMax(0.,rx-ry)):dx;
                    const double k=wide?(bend*bend+dy*dy)/(ry*ry):dx*dx/(rx*rx)+dy*dy/(ry*ry);
                    if(k>=1.)continue;
                    const double nearX=roi.x()+x+.5-lightX;
                    const double focus=wide?qMax(0.,1.-nearX*nearX/(6.25*ry*ry)):0.;
                    const double power=strength*(1.-k)*(wide?.068+.10*k+.14*focus*focus:dock?.47+.57*k:.30+.39*k);
                    const double split=strength*(wide?.14+.26*focus:dock?.74:.43)*k*(1.-k);
                    double rgb[3],alpha[3],coverage=0;
                    for(int c=0;c<3;c++){
                        const double pull=power+(1-c)*split;
                        const double u=qBound(0.,x-(bend+nearX*.45*focus*focus)*pull,double(xmax));
                        const double v=qBound(0.,y-dy*pull,double(ymax));
                        const int a=int(u),b=int(v),next=qMin(a+1,xmax);
                        const QRgb *r0=reinterpret_cast<const QRgb*>(src.constScanLine(b));
                        const QRgb *r1=reinterpret_cast<const QRgb*>(src.constScanLine(qMin(b+1,ymax)));
                        auto sample=[&](int bit){
                            auto row=[&](const QRgb *r){
                                return ((r[a]>>bit)&255)*(1.-(u-a))+((r[next]>>bit)&255)*(u-a);
                            };
                            return row(r0)*(1.-(v-b))+row(r1)*(v-b);
                        };
                        rgb[c]=sample(8*c);
                        alpha[c]=sample(24);
                        coverage=qMax(coverage,alpha[c]);
                    }
                    auto band=[&](int c){return qRound(qMin(coverage,rgb[c]+.47*(coverage-alpha[c])));};
                    out[x]=qRgba(band(2),band(1),band(0),qRound(coverage));
                }
            }
            paint.save();
            if(!strip){QPainterPath clip;clip.addRoundedRect(box,radius,radius);paint.setClipPath(clip);}
            paint.setOpacity(strength);
            QLinearGradient shine(0,lens.top(),0,lens.bottom());
            shine.setColorAt(0,QColor(255,255,255,33));
            shine.setColorAt(.38,QColor(255,255,255,14));
            shine.setColorAt(.71,QColor(255,255,255,7));
            shine.setColorAt(1,QColor(255,255,255,23));
            if(wide){
                shine.setColorAt(0,QColor(255,255,255,94));
                shine.setColorAt(.38,QColor(248,248,255,39));
                shine.setColorAt(.71,QColor(230,232,245,21));
                shine.setColorAt(1,QColor(255,255,255,63));
            }
            paint.setPen(QPen(QColor(255,255,255,wide?109:56),(wide?.9:.55)*d));
            double corner=ry;
            paint.setBrush(shine);paint.drawRoundedRect(lens,corner,corner);
            if(wide){
                QRadialGradient glint(QPointF((gleam-offset.x())*d,lens.top()),qMin(rx,62.*d));
                glint.setColorAt(0,QColor(255,255,255,58));glint.setColorAt(1,QColor(255,255,255,0));
                paint.setPen(Qt::NoPen);paint.setBrush(glint);paint.drawRoundedRect(lens,corner,corner);
            }
            paint.restore();
            paint.save();
            paint.setClipRegion(QRegion(img.rect())-roi);
            paint.drawPixmap(0,0,w,h,pix);
            paint.restore();
            paint.drawImage(roi,warped,warped.rect());
        }else paint.drawPixmap(0,0,w,h,pix);
        paint.setBrush(Qt::NoBrush);
        QLinearGradient rim(0,0,0,h);
        rim.setColorAt(0,QColor(255,255,255,125));rim.setColorAt(.52,QColor(255,255,255,30));rim.setColorAt(1,QColor(255,255,255,80));
        paint.setPen(QPen(QBrush(rim),d));
        if(!strip&&!buttons)paint.drawRoundedRect(box,radius,radius);
        if(caption&&!panel->window()->isMaximized()){
            QPainterPath corners;corners.addRect(QRectF(-1,-1,w+2,h+2));
            corners.addRoundedRect(QRectF(0,0,w,h+20*d),19*d,19*d);
            paint.setCompositionMode(QPainter::CompositionMode_Clear);paint.fillPath(corners,Qt::black);
        }
        if(menu){
            // Erase only the corners after composing every child, including
            // opaque QWidgetAction content and item-view scrollbars.
            QPainterPath outside;outside.addRect(QRectF(-1,-1,w+2,h+2));
            outside.addRoundedRect(QRectF(0,0,w,h),radius,radius);
            paint.setCompositionMode(QPainter::CompositionMode_Clear);
            paint.fillPath(outside,Qt::black);
        }
        paint.end();
        img.setDevicePixelRatio(d);p->drawImage(offset,img);
    }
};
