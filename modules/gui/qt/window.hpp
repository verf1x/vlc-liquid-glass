#include <QLabel>
#include <QDialog>
#include <qt_windows.h>
// Included from qt.cpp, in the same translation unit as glass.hpp
// Installed before VLC constructs its first dialog. Native video surfaces and
// the three overlay hosts must keep their own backing stores.
constexpr int headerHeight=40;
static QWidget *captionButtons(QWidget *strip,QWidget *owner,bool compact=false){
    auto group=new QWidget(strip);
    group->setObjectName("windowButtons");
    auto row=new QHBoxLayout(group);row->setContentsMargins(1,0,1,0);row->setSpacing(6);
    auto add=[&](int role,QString tip){
        auto b=new CaptionButton(group,owner,role);
        b->setAccessibleName(tip);b->setToolTip(tip);b->setFixedSize(28,28);
        b->setFocusPolicy(Qt::NoFocus);row->addWidget(b);
        return b;
    };
    if(!compact){
        QObject::connect(add(0,qtr("Minimize")),&QToolButton::clicked,owner,&QWidget::showMinimized);
        QObject::connect(add(1,qtr("Maximize")),&QToolButton::clicked,owner,[owner]{
            if(owner->isMaximized())owner->showNormal();else owner->showMaximized();
        });
    }
    auto close=add(2,qtr("Close"));close->setObjectName("glassClose");
    QObject::connect(close,&QToolButton::clicked,owner,&QWidget::close);
    group->setFixedSize(compact?30:98,28);
    return group;
}
class Panes final:public QObject {
    static void reveal(QWidget *w){
        const auto opacity=w->property("glassRestoreOpacity");
        if(!opacity.isValid())return;
        w->setProperty("glassRestoreOpacity",QVariant());
        w->setWindowOpacity(opacity.toDouble());
    }
    static void firstFrame(QWidget *w,int tries=0){
        if(!w->property("glassRestoreOpacity").isValid())return;
        if(!w->isVisible()||w->isMinimized()){reveal(w);return;}
        if(w->layout())w->layout()->activate();
        auto handle=w->windowHandle();
        auto store=w->backingStore();
        if(!handle || !handle->isExposed() || !store || store->size()!=w->size()){
            if(tries<5){
                w->update();
                QTimer::singleShot(8,w,[w,tries]{firstFrame(w,tries+1);});
            }else {reveal(w);w->update();}
            return;
        }
        // Frame metrics from an early native handle can survive a flag change.
        // Compare physical pixels on the window's current monitor.
        HWND hwnd=reinterpret_cast<HWND>(w->winId());
        RECT rect;
        const auto pixels=w->size()*handle->devicePixelRatio();
        if(!w->isMaximized() && !w->isFullScreen() && GetWindowRect(hwnd,&rect) &&
           (rect.right-rect.left!=pixels.width() || rect.bottom-rect.top!=pixels.height())){
            SetWindowPos(hwnd,nullptr,0,0,pixels.width(),pixels.height(),
                         SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOOWNERZORDER);
        }
        if(w->isVisible() && store==w->backingStore() && store->size()==w->size()){
            const QRegion area(w->rect());
            w->repaint();
            store->flush(area,handle);
        }
        reveal(w);
    }
    static void prepare(QWidget *w){
        if(!w->isWindow() || w->property("glassPane").isValid())return;
        const bool menu=qobject_cast<QMenu*>(w);
        const bool combo=w->inherits("QComboBoxPrivateContainer") ||
            (w->windowType()==Qt::Popup && w->parentWidget() && w->parentWidget()->inherits("QComboBox"));
        const bool tip=w->inherits("QTipLabel");
        const bool popup=!menu&&!combo&&w->windowType()==Qt::Popup;
        const bool dialog=qobject_cast<QDialog*>(w)||dynamic_cast<QVLCFrame*>(w)||w->inherits("PlaylistDialog");
        if(!(menu||combo||popup||tip||dialog))return;
        if(dialog&&!w->layout())return;
        if(w->isVisible() && dialog)return;
        w->setProperty("glassPane",dialog?"dialog":menu?"menu":combo?"combo":popup?"popup":"tip");
        if(!w->isVisible())w->setWindowFlags(w->windowFlags()|Qt::FramelessWindowHint|Qt::NoDropShadowWindowHint);
        w->setAttribute(Qt::WA_TranslucentBackground);
        w->setAttribute(Qt::WA_OpaquePaintEvent,false);
        w->setAutoFillBackground(false);
        if(menu){
            auto m=static_cast<QMenu*>(w);
            connect(m,&QMenu::aboutToShow,m,[m]{
                int label=0,key=0;
                for(auto action:m->actions()){
                    if(!action->isVisible()||action->isSeparator())continue;
                    auto parts=action->text().split('\t');
                    label=qMax(label,m->fontMetrics().horizontalAdvance(parts.first().remove('&')));
                    auto shortcut=parts.size()>1?parts.last():action->shortcut().toString(QKeySequence::NativeText);
                    key=qMax(key,m->fontMetrics().horizontalAdvance(shortcut));
                }
                if(key)m->setMinimumWidth(label+key+114);
            });
            w->setAttribute(Qt::WA_StyledBackground,false);
            if(!w->graphicsEffect())w->setGraphicsEffect(new Surface(w,false));
        }
        if(combo||popup){
            auto frame=qobject_cast<QFrame*>(w);
            if(frame)frame->setFrameShape(QFrame::NoFrame);
            w->setContentsMargins(6,6,6,6);
            if(!w->graphicsEffect())w->setGraphicsEffect(new Surface(w,false));
        }
        if(!dialog)return;
        auto title=new QWidget(w);title->setObjectName("glassCaption");
        auto l=new QHBoxLayout(title);l->setContentsMargins(17,6,9,6);l->setSpacing(6);
        auto label=new QLabel(w->windowTitle(),title);
        label->setTextFormat(Qt::PlainText);
        label->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        label->setAttribute(Qt::WA_TransparentForMouseEvents);
        connect(w,&QWidget::windowTitleChanged,label,&QLabel::setText);
        l->addWidget(label,1);
        bool fixed=w->minimumSize()==w->maximumSize()||w->layout()->sizeConstraint()==QLayout::SetFixedSize||qobject_cast<QMessageBox*>(w);
        l->addWidget(captionButtons(title,w,fixed));
        if(!fixed){
            if(auto dlg=qobject_cast<QDialog*>(w))dlg->setSizeGripEnabled(false);
            auto grip=new QSizeGrip(w);
            grip->setObjectName("glassGrip");grip->resize(14,14);
            grip->move(w->width()-19,w->height()-19);
        }
        title->setGraphicsEffect(new Surface(title,true));
        w->setContentsMargins(9,headerHeight,9,10);
        title->setGeometry(0,0,w->width(),headerHeight);
        title->raise();
    }
    static void paintPane(QWidget *w,bool dialog){
        QPainter p(w);
        // The caption supplies its own translucent material. Keep the dialog
        // body out of that area so its opacity doesn't accumulate underneath.
        if(dialog)p.setClipRect(w->rect().adjusted(0,headerHeight,0,0));
        p.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
        const double radius=w->isMaximized()?0.:(dialog?19.:11.);
        QRectF box=QRectF(w->rect()).adjusted(.6,.6,-.6,-.6);
        QPainterPath edge;edge.addRoundedRect(box,radius,radius);
        QLinearGradient g(0,0,w->width()*.26,w->height());
        g.setColorAt(0,QColor(51,51,56,231));
        g.setColorAt(.38,QColor(32,32,36,224));
        g.setColorAt(1,QColor(21,21,24,235));
        p.fillPath(edge,g);
        auto tint=w->property("glassTint").value<QImage>();
        if(!tint.isNull()){
            p.save();p.setClipPath(edge,Qt::IntersectClip);
            p.setOpacity(.14);p.drawImage(w->rect(),tint);p.restore();
        }
        QLinearGradient rim(0,0,0,w->height());
        rim.setColorAt(0,QColor(255,255,255,108));rim.setColorAt(.45,QColor(255,255,255,33));
        rim.setColorAt(1,QColor(255,255,255,62));p.strokePath(edge,QPen(rim,1));
    }
public:
    explicit Panes(QObject *app):QObject(app){app->installEventFilter(this);}
    bool eventFilter(QObject *obj,QEvent *e) override {
        if(!obj->isWidgetType())return false;
        auto w=static_cast<QWidget*>(obj);
        // Qt on Windows caches whether a window has a native frame at HWND
        // creation, before Polish. Changing that later leaves negative margins.
        if(e->type()==QEvent::WindowTitleChange && w->isWindow() &&
           !w->testAttribute(Qt::WA_WState_Created) && !w->isVisible() &&
           !(w->windowFlags()&Qt::FramelessWindowHint) &&
           (qobject_cast<QDialog*>(w)||dynamic_cast<QVLCFrame*>(w)||w->inherits("PlaylistDialog"))){
            w->setWindowFlags(w->windowFlags()|Qt::FramelessWindowHint|Qt::NoDropShadowWindowHint);
            w->setAttribute(Qt::WA_TranslucentBackground);
        }
        if(e->type()==QEvent::Polish && qobject_cast<QAbstractItemView*>(w) &&
           w->window()->inherits("QComboBoxPrivateContainer")){
            w->setStyleSheet("QAbstractItemView {selection-background-color:transparent; selection-color:white; background:transparent; border:none;outline:none;}"
                             "QAbstractItemView::item:selected {background:transparent;color:white;}");
        }
        if(e->type()==QEvent::Show && w->inherits("QDialogButtonBox") && !w->graphicsEffect())
            w->setGraphicsEffect(new Surface(w,false));
        if(e->type()==QEvent::Paint && w->objectName()=="glassGrip"){
            QPainter p(w);p.setRenderHint(QPainter::Antialiasing);
            p.setPen(QPen(QColor(255,255,255,85),1.2,Qt::SolidLine,Qt::RoundCap));
            p.drawLine(4,11,11,4);p.drawLine(8,11,11,8);
            return true;
        }
        if(e->type()==QEvent::Polish||e->type()==QEvent::PolishRequest||e->type()==QEvent::LayoutRequest||
           (e->type()==QEvent::Show && w->windowType()==Qt::Popup))
            prepare(w);
        if(e->type()==QEvent::Show && w->inherits("PlaylistWidget")){
            bool embedded=w->window()->inherits("MainInterface");
            w->setContentsMargins(8,embedded?46:6,8,8);
        }
        if(!w->isWindow())return false;
        if(e->type()==QEvent::Hide)reveal(w);
        if(e->type()==QEvent::Show && w->property("glassPane").toString()=="dialog" &&
           !e->spontaneous() && !w->property("glassRestoreOpacity").isValid()){
            if(auto handle=w->windowHandle()){
                auto flags=w->windowFlags()|Qt::FramelessWindowHint|Qt::NoDropShadowWindowHint;
                if(handle->flags()!=flags)handle->setFlags(flags);
            }
            w->setProperty("glassHeader",headerBlur(live));
            w->setProperty("glassTint",live.isNull()?QImage():live.scaled(14,9,Qt::IgnoreAspectRatio,Qt::SmoothTransformation));
            w->setProperty("glassRestoreOpacity",w->windowOpacity());
            w->setWindowOpacity(0);
            QTimer::singleShot(0,w,[w]{firstFrame(w);});
        }
        if(e->type()==QEvent::Resize){
            if(w->property("glassPane").toString()=="dialog"){
                auto title=w->findChild<QWidget*>("glassCaption",Qt::FindDirectChildrenOnly);
                if(title)title->setGeometry(0,0,w->width(),headerHeight);
                auto grip=w->findChild<QSizeGrip*>("glassGrip",Qt::FindDirectChildrenOnly);
                if(grip)grip->move(w->width()-19,w->height()-19);
            }
        }
        if(e->type()==QEvent::Paint){
            auto kind=w->property("glassPane").toString();
            if(kind=="dialog")paintPane(w,true);
        }
        return false;
    }
};

class Shell final: public QObject {
    QMainWindow *window;
    intf_thread_t *p_intf;
    QTimer clock;
    Sampler worker;
    QPointer<QMenuBar> header;
    QPointer<QAction> pressedMenu;
    QPoint pressPoint;
    bool forwardingClick=false;

    bool movePlayer(){
        // The toolbar lives in a child HWND. Hand the drag to the top-level
        // window so Windows can restore, snap and move it across monitors.
        const HWND hwnd=reinterpret_cast<HWND>(window->winId());
        POINT screen;
        if(!GetCursorPos(&screen))return false;
        ReleaseCapture();
        SendMessageW(hwnd,WM_NCLBUTTONDOWN,HTCAPTION,MAKELPARAM(screen.x,screen.y));
        return true;
    }
    #include "overlay.hpp"
    QList<QPointer<QWidget>> bars;
    bool sampling=false;
    void registerBar(QWidget *w,bool top){
        if(w->graphicsEffect())return;
        w->setGraphicsEffect(new Surface(w,top));
        bars.append(w);
    }
    void refresh(){
        for(auto w:bars)if(w && w->isVisible())w->update();
    }
public:
    Shell(QMainWindow *mw,intf_thread_t *intf):QObject(mw),window(mw),p_intf(intf){
        player=mw;
        auto original=mw->menuBar();
        original->setFixedHeight(0);
        upper.host=makeHost();
        upper.host->setObjectName("glassHeaderHost");
        auto strip=new QWidget(upper.host);
        strip->setObjectName("glassStrip");
        auto logo=new QLabel(strip);
        logo->setAttribute(Qt::WA_TransparentForMouseEvents);
        logo->setGeometry(12,9,22,22);
        logo->setPixmap(QApplication::windowIcon().pixmap(22,22));
        auto menu=new QMenuBar(strip);
        menu->setObjectName("floatingMenu");
        menu->addActions(original->actions());
        header=menu;
        windowButtons=captionButtons(strip,mw);
        menu->ensurePolished();menu->resize(1400,34);
        idealMenu=menu->actionGeometry(menu->actions().last()).right()+12;
        setup(upper,strip,true);
        lower.host=makeHost();
        auto dock=new QWidget(lower.host);dock->setObjectName("floatingDock");
        auto stack=new QVBoxLayout(dock);stack->setContentsMargins(0,0,0,0);stack->setSpacing(9);
        lower.face=dock;
        attachControls();
        badgeHost=makeHost(true);
        badge=new MediaBadge(badgeHost);
        connect(THEMIM,&MainInputManager::inputChanged,this,[this](bool){
            badgeStart=-1;titlePending=true;badgeHost->hide();
        });
        elapsed.start();
        connect(&pulse,&QTimer::timeout,this,[this]{animate();});
        mw->setMinimumSize(mw->minimumSize().expandedTo(QSize(380,224)));
        syncGeometry();
        pulse.setTimerType(Qt::PreciseTimer);
        pulse.start(10);
        for(auto bg:mw->findChildren<QWidget*>())if(bg->inherits("BackgroundWidget")){
            auto open=new QToolButton(bg);
            open->setObjectName("glassOpen");
            open->setText(qtr("Open File"));
            open->setFixedSize(176,44);open->setCursor(Qt::PointingHandCursor);
            open->setFocusPolicy(Qt::NoFocus);
            connect(open,&QToolButton::clicked,this,[this]{THEDP->simpleOpenDialog();});
            connect(&clock,&QTimer::timeout,open,[=]{
                open->move((bg->width()-176)/2,bg->height()/2+64);
                open->setVisible(bg->height()>238&&!THEMIM->getIM()->hasInput());
            });
        }
        qApp->installEventFilter(this);
        connect(&worker,&QThread::finished,this,[this]{
            sampling=false;
            if(!worker.next.isNull() && THEMIM->getIM()->hasVideo()){
                live=worker.next;frameAspect=worker.aspect;worker.next=QImage();
                refresh();
            }
        },Qt::QueuedConnection);
        connect(&clock,&QTimer::timeout,this,[this]{
            if(sampling)return;
            if(!THEMIM->getIM()->hasVideo()){
                if(!live.isNull()){live=QImage();refresh();}
                return;
            }
            if(window->isMinimized()||!window->isVisible())return;
            bool any=upper.host->isVisible()||lower.host->isVisible()||(volume.host&&volume.host->isVisible());
            const auto state=THEMIM->getIM()->playingStatus();
            if((!any&&!QApplication::activePopupWidget())||
               (state!=PLAYING_S && !(state==PAUSE_S&&live.isNull())))return;
            worker.output=THEMIM->getVout();
            if(worker.output){sampling=true;worker.start();}
        });
        clock.start(125);
        // Request focus once, after Qt has shown the window and attached its
        // native controls. Respect tray starts and any startup dialogs.
        if(mw->isVisible() && !mw->isMinimized()){
            QTimer::singleShot(0,this,[this]{
                if(!window->isVisible() || window->isMinimized() ||
                   QApplication::activeModalWidget() || QApplication::activePopupWidget())return;
                auto active=QApplication::activeWindow();
                if(active && active!=window && active->isVisible())return;
                window->raise();
                window->activateWindow();
                // A background launcher may not have foreground permission.
                // Surface the player once without retaining topmost status.
                HWND hwnd=reinterpret_cast<HWND>(window->winId());
                if(GetForegroundWindow()!=hwnd &&
                   !(GetWindowLongPtr(hwnd,GWL_EXSTYLE)&WS_EX_TOPMOST)){
                    constexpr UINT flags=SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOOWNERZORDER;
                    if(SetWindowPos(hwnd,HWND_TOPMOST,0,0,0,0,flags))
                        SetWindowPos(hwnd,HWND_NOTOPMOST,0,0,0,0,flags);
                }
            });
        }
    }
    ~Shell(){qApp->removeEventFilter(this);pulse.stop();clock.stop();worker.wait();live=QImage();}
    void toggle(){if(window->isMaximized())window->showNormal();else window->showMaximized();}
    bool eventFilter(QObject *obj,QEvent *e) override {
        if(obj==window){
            switch(e->type()){
            case QEvent::Resize: case QEvent::Show:
            case QEvent::WindowStateChange: case QEvent::ScreenChangeInternal:
                syncGeometry();break;
            case QEvent::Hide:
                upper.hide();lower.hide();volume.hide();badgeHost->hide();break;
            default:break;
            }
        }
        if(e->type()==QEvent::Show){
            if(obj->inherits("VideoWidget")||obj==window->centralWidget()){
                QTimer::singleShot(0,this,[this]{
                    for(auto f:{upper,lower,volume})
                        if(f.host&&f.host->isVisible())f.host->windowHandle()->raise();
                });
            }

        }
        const auto type=e->type();
        if(type==QEvent::WindowDeactivate || type==QEvent::UngrabMouse)
            pressedMenu.clear();
        if(forwardingClick || (type!=QEvent::MouseButtonPress &&
           type!=QEvent::MouseButtonDblClick && type!=QEvent::MouseButtonRelease &&
           type!=QEvent::MouseMove))return false;
        auto w=qobject_cast<QWidget*>(obj);
        if(!w)return false;
        auto m=static_cast<QMouseEvent*>(e);
        if(w->objectName()=="glassCaption" && type==QEvent::MouseButtonPress &&
           m->button()==Qt::LeftButton && w->window()->windowHandle())
            return w->window()->windowHandle()->startSystemMove();
        if(window->isFullScreen() || QApplication::activePopupWidget())return false;
        if(w->window()!=window && w->window()!=upper.host)return false;
        // A press on a menu label is ambiguous until release or drag.
        if(pressedMenu && w==header){
            if(type==QEvent::MouseMove && (m->buttons()&Qt::LeftButton)){
                if((m->globalPos()-pressPoint).manhattanLength()<QApplication::startDragDistance())
                    return true;
                pressedMenu.clear();
                return movePlayer();
            }
            if(type==QEvent::MouseButtonRelease && m->button()==Qt::LeftButton){
                bool click=header->actionAt(m->pos())==pressedMenu;
                pressedMenu.clear();
                if(!click)return true;
                QScopedValueRollback<bool> guard(forwardingClick,true);
                QMouseEvent press(QEvent::MouseButtonPress,m->localPos(),m->windowPos(),
                                  m->screenPos(),Qt::LeftButton,Qt::LeftButton,m->modifiers());
                QApplication::sendEvent(header,&press);
                return false;
            }
        }
        if((type!=QEvent::MouseButtonPress && type!=QEvent::MouseButtonDblClick) ||
           m->button()!=Qt::LeftButton)return false;
        if(w==header && header->actionAt(m->pos())){
            pressedMenu=header->actionAt(m->pos());
            pressPoint=m->globalPos();
            return true;
        }
        if(w==upper.host || w==upper.face || w==windowButtons || w==header ||
           w->inherits("BackgroundWidget")){
            if(type==QEvent::MouseButtonDblClick){toggle();return true;}
            return movePlayer();
        }
        return false;
    }
};
static void style(){
    QApplication::setEffectEnabled(Qt::UI_AnimateMenu,false);
    QApplication::setEffectEnabled(Qt::UI_FadeMenu,false);
    QApplication::setEffectEnabled(Qt::UI_AnimateTooltip,false);
    QApplication::setEffectEnabled(Qt::UI_FadeTooltip,false);
    QApplication::setEffectEnabled(Qt::UI_AnimateCombo,false);
    new Panes(qApp);
    for(auto name:{"Regular","SemiBold","Bold"})
        QFontDatabase::addApplicationFont(QCoreApplication::applicationDirPath()+"/fonts/Inter-"+QString::fromLatin1(name)+".ttf");
    qApp->setFont(QFont("Inter",9));
    QApplication::setStyle(new IconStyle("Fusion"));
    QFile theme(QCoreApplication::applicationDirPath()+"/graphite.qss");
    if(theme.open(QIODevice::ReadOnly)){
        auto css=QString::fromUtf8(theme.readAll());
        css.replace("url(","url(:/glass/");
        qApp->setStyleSheet(css);
    }
}
} // namespace Glass
