// Each translucent backing store has a native child HWND. All geometry is
// in client coordinates, so moving VLC never requires repositioning panels.
    struct Float {
        QWidget *host=nullptr,*face=nullptr;
        double phase=0;
        void hide(){if(host)host->hide();phase=0;}
        void place(const QPoint &at,bool wanted,int direction,double dt){
            if(!host)return;
            const bool quick=face->objectName()=="floatingDock";
            phase=qBound(0.,phase+(wanted?dt/(quick?72.:135.):-dt/230.),1.);
            if(phase<=0){host->hide();return;}
            double t=quick&&wanted?1.-std::pow(1.-phase,3.):phase*phase*(3.-2.*phase);
            QPoint p=at+QPoint(0,qRound(direction*(1.-t)*(host->height()+14)));
            auto handle=host->windowHandle();
            if(handle->position()!=p)handle->setPosition(p);
            if(!host->isVisible()){host->show();handle->raise();}
            if(qAbs(host->windowOpacity()-t)>.003)host->setWindowOpacity(t);
        }
    } upper,lower,volume;
    QWidget *badgeHost=nullptr;
    MediaBadge *badge=nullptr;
    qint64 badgeStart=-1;
    bool titlePending=true;
    void showTitle(){
        auto im=THEMIM->getIM();
        if(!im->hasInput()){badgeStart=-1;titlePending=true;}
        if(titlePending&&im->hasVideo()&&!im->getName().trimmed().isEmpty()){
            badge->title=im->getName().simplified();
            static const QRegularExpression ext("\\.(mp4|mkv|avi|m4v|mov|webm|mpeg|mpg|wmv|flv|ts|m2ts|ogv)$",QRegularExpression::CaseInsensitiveOption);
            badge->title.remove(ext);
            badge->update();badgeStart=elapsed.elapsed();titlePending=false;
        }
        qint64 age=elapsed.elapsed()-badgeStart;
        if(badgeStart<0||age>=2600||!im->hasVideo()){badgeHost->hide();badgeStart=-1;return;}
        double amount=qBound(0.,qMin(age/130.,(2600.-age)/300.),1.);
        int width=qMin(window->width()-40,QFontMetrics(MediaBadge::titleFont()).horizontalAdvance(badge->title)+54);
        badgeHost->resize(width,34);badge->resize(width,34);
        badgeHost->windowHandle()->setPosition((window->width()-width)/2,52-qRound(5*(1.-amount)));
        badgeHost->setWindowOpacity(amount);
        if(!badgeHost->isVisible()){badgeHost->show();badgeHost->windowHandle()->raise();}
    }
    QWidget *windowButtons=nullptr;
    bool immersive=false;
    bool arranging=false;
    qint64 upperUntil=0;
    void updateShape(){
        if(window->isFullScreen()||window->isMaximized()){
            window->clearMask();
            return;
        }
        QPainterPath edge;
        edge.addRoundedRect(QRectF(window->rect()),16,16);
        auto shape=QRegion(edge.toFillPolygon().toPolygon());
        if(window->mask()!=shape)window->setMask(shape);
    }
    QPointer<QWidget> sound,controls,input;
    int buttonSize=0;
    QPointer<QSlider> level;
    QTimer pulse;
    QElapsedTimer elapsed;
    QPoint lastMouse;
    qint64 lowerUntil=0,volUntil=0,lastTick=0;
    int idealMenu=0;
    QWidget *makeHost(bool passThrough=false){
        Qt::WindowFlags flags=Qt::Tool|Qt::FramelessWindowHint|Qt::NoDropShadowWindowHint|Qt::WindowDoesNotAcceptFocus;
        if(passThrough)flags|=Qt::WindowTransparentForInput;
        auto h=new QWidget(window,flags);
        h->setAttribute(Qt::WA_TranslucentBackground);
        h->setAttribute(Qt::WA_ShowWithoutActivating);
        h->setAttribute(Qt::WA_QuitOnClose,false);
        h->setWindowOpacity(0);
        h->setMouseTracking(true);
        window->winId();
        h->winId();
        h->windowHandle()->setTransientParent(nullptr);
        h->windowHandle()->setParent(window->windowHandle());
        return h;
    }
    void setup(Float &f,QWidget *panel,bool top){
        f.face=panel;
        panel->setProperty("floatingGlass",true);
        panel->setMouseTracking(true);
        registerBar(panel,top);
    }
    void fit(Float &f,QSize size){
        if(f.host->size()!=size)f.host->resize(size);
        if(f.face->size()!=size)f.face->resize(size);
    }
    void attachControls(){
        auto children=window->centralWidget()->findChildren<QWidget*>();
        for(auto w:children){
            if(w->inherits("ControlsWidget"))controls=w;
            if(w->inherits("InputControlsWidget"))input=w;
        }
        if(!controls||!input)return;
        auto layout=static_cast<QVBoxLayout*>(lower.face->layout());
        for(QWidget *w:{input.data(),controls.data()}){
            w->setProperty("floatingGlass",true);
            w->setMouseTracking(true);
            registerBar(w,false);
            layout->addWidget(w);
            w->show();
        }
        layout->setAlignment(input,Qt::AlignHCenter);
        input->setFixedHeight(26);
        input->layout()->setContentsMargins(11,0,11,0);
        buttonSize=0;
        if(volume.host){delete volume.host;volume=Float();}
        sound=nullptr;
        for(auto w:controls->findChildren<QWidget*>()){
            if(!w->inherits("SoundWidget"))continue;
            auto slider=w->findChild<QSlider*>();
            if(!slider || slider->orientation()!=Qt::Horizontal ||slider->inherits("SoundSlider"))continue;
            sound=w;level=slider;
            volume.host=makeHost();
            auto face=new QWidget(volume.host);face->setObjectName("levelPanel");
            auto column=new QVBoxLayout(face);column->setContentsMargins(4,8,4,10);column->setSpacing(5);
            auto text=new QLabel(face);text->setObjectName("levelText");text->setAlignment(Qt::AlignCenter);
            column->addWidget(text);
            slider->setOrientation(Qt::Vertical);slider->setObjectName("level");
            slider->setMaximum(var_InheritInteger(p_intf,"qt-max-volume"));
            slider->setFixedWidth(14);
            column->addWidget(slider,1,Qt::AlignHCenter);slider->show();
            auto update=[text](int n){text->setText(QString::number(n)+"%");};
            update(slider->value());
            connect(slider,&QSlider::valueChanged,text,update);
            if(auto label=w->findChild<QLabel*>())label->setAlignment(Qt::AlignCenter);
            setup(volume,face,false);fit(volume,QSize(44,125));
            break;
        }
    }
    void sizeDock(int width){
        if(!controls||!input)return;
        const int room=width-24;
        const int unit=qBound(27,room/13,36);
        if(unit!=buttonSize){
            buttonSize=unit;
            controls->setProperty("lensButtonSize",unit);
            const int pad=unit<32?7:13;
            controls->layout()->setContentsMargins(pad,6,pad,6);
            for(auto b:controls->findChildren<QToolButton*>()){
                bool play=b->inherits("PlayButton");
                int size=play?unit+10:unit;
                int icon=play?size:qRound(unit*.59);
                b->setFixedSize(size,size);
                b->setIconSize(QSize(icon,icon));
            }
            if(sound){
                sound->setFixedSize(unit,unit);
                if(auto label=sound->findChild<QLabel*>())label->setFixedSize(unit,unit);
            }
            auto lines=static_cast<QVBoxLayout*>(controls->layout());
            if(lines->count()>1){
                auto row=lines->itemAt(1)->layout();
                if(row&&row->count()==4){
                    for(int i=0;i<3;i++){
                        auto group=row->itemAt(i)->layout();
                        if(!group)continue;
                        int gap=unit<32?1:(i==0?3:7);
                        group->setSpacing(gap);
                        for(int j=0;j<group->count();j++)
                            if(auto sub=group->itemAt(j)->layout())sub->setSpacing(gap);
                    }
                }
            }
        }
        const int dockWidth=qMax(qMin(room,516),controls->sizeHint().width());
        int railWidth=qRound(dockWidth*.94);
        if(input->width()!=railWidth)input->setFixedWidth(railWidth);
        auto stack=lower.face->layout();
        fit(lower,QSize(dockWidth,stack->sizeHint().height()));
        stack->activate();
    }
    void syncGeometry(){
        if(arranging||!upper.face||!lower.face)return;
        QScopedValueRollback<bool> lock(arranging,true);
        updateShape();
        if(!window->isVisible()||window->isMinimized()){
            upper.hide();lower.hide();volume.hide();return;
        }
        auto area=window->rect();
        arrangeTop(area);
        sizeDock(area.width());
        if(upper.phase>0)upper.place(area.topLeft(),true,-1,0);
        if(lower.phase>0)lower.place(dockOrigin(area),true,1,0);
        if(volume.phase>0&&sound){
            auto b=dockOrigin(area);
            auto center=b+sound->mapTo(lower.face,sound->rect().center());
            volume.place(QPoint(center.x()-22,qMax(0,b.y()-132)),true,0,0);
        }
        for(auto f:{upper,lower,volume})
            if(f.face&&f.host->isVisible())f.face->update();
    }
    QPoint dockOrigin(const QRect &area) const{
        return QPoint(area.x()+(area.width()-lower.host->width())/2,
                      area.y()+area.height()-lower.host->height()-14);
    }
    void arrangeTop(const QRect &area){
        windowButtons->move(area.width()-107,6);
        header->setGeometry(9,6,qMax(40,qMin(idealMenu,windowButtons->x()-18)),28);
        fit(upper,QSize(area.width(),headerHeight));
    }
    void animate(){
        if(arranging)return;
        QScopedValueRollback<bool> lock(arranging,true);
        const qint64 now=elapsed.elapsed();
        const double dt=qMin<qint64>(50,now-lastTick);lastTick=now;
        if(!controls||!input)attachControls();
        bool minimal=window->menuBar()->isHidden()&&!window->isFullScreen();

        if(!window->isVisible()||window->isMinimized()||minimal){
            upper.hide();lower.hide();volume.hide();badgeHost->hide();return;
        }
        if(titlePending||badgeStart>=0)showTitle();
        auto area=window->rect();
        arrangeTop(area);
        bool expanded=window->isFullScreen();
        if(immersive!=expanded){
            immersive=expanded;
            upperUntil=lowerUntil=volUntil=0;
        }
        auto cursor=QCursor::pos();
        auto mouse=window->mapFromGlobal(cursor);
        bool moved=cursor!=lastMouse;lastMouse=cursor;
        bool inside=area.contains(mouse);
        bool active=QApplication::applicationState()==Qt::ApplicationActive&&!QApplication::activeModalWidget();
        if(expanded&&active&&inside&&mouse.y()-area.top()<(upper.phase>.1?58:20))
            upperUntil=now+650;
        if(QApplication::activePopupWidget()&&upper.phase>0)upperUntil=now+650;
        bool showTop=!expanded||now<upperUntil;
        upper.place(area.topLeft(),showTop,-1,expanded?dt:135.);
        if(!controls||!input){
            lower.hide();volume.hide();return;
        }
        if(window->isFullScreen()){if(controls->isHidden())controls->show();if(input->isHidden())input->show();}
        sizeDock(area.width());

        QPoint b=dockOrigin(area);
        bool down=QApplication::mouseButtons()!=Qt::NoButton;
        bool inDock=inside && QRect(b,lower.host->size()).adjusted(-20,-24,20,16).contains(mouse);
        const bool paused=THEMIM->getIM()->playingStatus()==PAUSE_S && THEMIM->getIM()->hasVideo();
        if(paused || (active&&inDock&&(moved||down)))lowerUntil=now+3500;
        if(QWidget::mouseGrabber() && QWidget::mouseGrabber()->window()==lower.host)lowerUntil=now+3500;
        if(sound && level){
            auto center=b+sound->mapTo(lower.face,sound->rect().center());
            QPoint p(center.x()-22,qMax(0,b.y()-132));
            bool speaker=QRect(center-QPoint(16,14),QSize(32,28)).contains(mouse);
            bool bridge=volUntil>now&&QRect(p,QSize(44,center.y()-p.y()+12)).contains(mouse);
            if(active&&((lower.phase>.9&&(speaker||bridge))||level->isSliderDown())){
                volUntil=now+260;if(moved||down||level->isSliderDown())lowerUntil=now+3500;
            }
            if(!active||now>=lowerUntil)volUntil=0;
            volume.place(p,now<volUntil,0,dt*1.5);
        }
        lower.place(b,now<lowerUntil,1,dt);
    }
