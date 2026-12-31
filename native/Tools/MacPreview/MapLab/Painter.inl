namespace air_maplab::ui {
struct Painter {
    Editor& e;
    NSImage* chart=nil;
    double w=0.,h=0.,l=0.,r=0.,x=0.,top=62.,bottom=0.;
    explicit Painter(Editor& state,NSSize size,NSImage* img):e(state),chart(img){
        w=size.width;h=size.height;
        l=std::clamp(std::round(w*.188),194.,232.);
        r=std::clamp(std::round(w*.211),225.,268.);
        x=w-r;bottom=h-64.;
        e.map=box(l,top+46.,x-l,bottom-top-46.-34.);
        e.leftList=box(14.,top+278.,l-28.,bottom-top-290.);
        e.rightList=box(x+16.,top+354.,r-32.,bottom-top-405.);
        e.editName=box(192.,15.,w-815.,32.);
        if(!e.scale&&e.doc)e.fit();
    }
    void hit(R a,Key k,int arg=0){
        if(k!=Key::None&&!NSIsEmptyRect(a))e.hits.push_back({a,k,arg});
    }
    void button(R a,Key k,NSString* label,NSString* glyph=nil,bool active=false,int arg=0,
                bool enabled=true,int tone=white,bool primary=false){
        const bool hover=enabled&&NSPointInRect(e.mouse,a);
        if(enabled)hit(a,k,arg);
        const int fg=!enabled?faint:primary?ink:active?mint:tone;
        int bg=primary?(hover?0x75f7cd:mint):active?0x153e39:hover?0x243d44:cell;
        rect(a,bg,enabled?1.:.44,5.);
        if(!primary)borderRect(a,active?mint:hover?muted:border,active?.72:hover?.58:.79,5.);
        const auto mid=NSMidY(a);
        if(glyph&&!label.length)symbol(glyph,xy(NSMidX(a),mid),13.,fg);
        else if(glyph){
            const auto off=a.size.width<94.?14.:18.;
            symbol(glyph,xy(a.origin.x+off,mid),12.,fg);
            text(label,box(a.origin.x+off+13.,a.origin.y,a.size.width-off-15.,a.size.height),12.5,fg,true);
        }else title(label,a,13.,fg,true);
    }
    void section(double a,double b,NSString* label,bool accent=false){
        rect(box(a,b+5.,2.,12.),accent?mint:faint);
        text(label,box(a+9.,b,150.,23.),12.,accent?white:muted,true);
    }
    void header(){
        rect(box(0,0,w,top),base);rect(box(0.,top-1.,w,1.),border);
        for(int j=0;j<3;++j){
            auto v=22.+6.*j;
            line(xy(19.,v+6.),xy(30.,v),mint,2.,1.-.21*j);
            line(xy(30.,v),xy(41.,v+6.),mint,2.,1.-.21*j);
        }
        text(@"地图工坊",box(53.,9.,111.,25.),17.,white,true);
        text(@"AIRSHIFT   /   MAPS",box(54.,34.,121.,16.),9.5,muted,true);
        rect(box(171.,15.,1.,32.),border);
        rect(e.editName,ink,1.,5.);borderRect(e.editName,border,1.,5.);
        symbol(@"pencil",xy(NSMaxX(e.editName)-17.,31.),11.,muted);
        if(e.dirty)disk(xy(NSMaxX(e.editName)+8.,31.),2.7,gold);
        const bool first=e.doc&&e.plan().name=="攀升",second=e.doc&&e.plan().name=="航天基地";
        if(air_packs::ready(e.home,1))button(box(w-598.,14.,94.,34.),Key::Preset,@"攀升",@"mountain.2",first,0,true,mint);
        if(air_packs::ready(e.home,2))button(box(w-496.,14.,117.,34.),Key::Preset,@"航天基地",@"airplane",second,1,true,mint);
        rect(box(w-372.,19.,1.,24.),border);
        button(box(w-364.,14.,108.,34.),Key::Import,@"导入模型",@"cube");
        button(box(w-248.,14.,109.,34.),Key::Open,@"打开方案",@"folder");
        button(box(w-131.,14.,113.,34.),Key::Export,@"导出方案",@"square.and.arrow.up",false,0,bool(e.doc));
    }
    void footer(){
        rect(box(0.,bottom,w,64.),base);
        rect(box(0.,bottom,w,1.),border);
        const auto y=bottom+15.;
        button(box(16.,y,118.,34.),Key::DefaultMap,@"恢复默认",@"arrow.uturn.backward",false,0,e.active);
        button(box(142.,y,34.,34.),Key::Information,@"",@"questionmark.circle");
        if(e.doc){
            const bool recent=CFAbsoluteTimeGetCurrent()<e.messageUntil;
            auto s=ns(e.note);
            if(!recent){
                auto& g=e.ground();
                s=g.custom()?[NSString stringWithFormat:@"%@ × %@   ·   %zu 个三角面   ·   %zu 张贴图",
                   distance(2.*g.halfY),distance(2.*g.halfX),g.triangleCount,g.mesh->textures.size()]:
                    @"霜湾群岛    ·    点击地图部署，滚轮缩放，拖动平移";
            }
            text(s,box(194.,bottom+7.,w-468.,50.),12.5,e.warning&&recent?red:muted);
        }
        button(box(w-253.,y-1.,86.,36.),Key::Cancel,@"取消");
        button(box(w-158.,y-1.,141.,36.),Key::Apply,@"保存并启用",@"checkmark",false,0,bool(e.doc),white,true);
    }
    void sidebar(){
        rect(box(0.,top,l,bottom-top),panel);
        rect(box(l-1.,top,1.,bottom-top),border);
        section(16.,top+13.,@"新增部署",true);
        button(box(l-71.,top+10.,54.,27.),Key::NewStock,@"霜湾",nil,false,0,e.stock&&(e.ground().custom()||!e.doc->original||e.dirty));
        const auto each=(l-38.)*.5;
        for(int i=0;i<=int(std::size(types));++i){
            const int k=i-1;
            const bool hot=k<0?e.tool==Tool::Start:e.tool==Tool::Spawn&&e.palette==k;
            const auto a=box(15.+(i%2)*(each+8.),top+49.+(i/2)*38.,k==7?l-30.:each,32.);
            button(a,Key::Add,k<0?@"起点":k==2?@"主战":k==4?@"轻坦":ns(types[k].label),icon(k),hot,k,true,hue(k));
        }
        rect(box(16.,top+243.,l-32.,1.),border);
        section(16.,top+249.,@"场上单位");
        right([NSString stringWithFormat:@"%zu / 64",e.plan().routes.size()],box(l-92.,top+249.,75.,23.),11.,muted,true);
        const R list=e.leftList;
        const auto total=e.plan().routes.size()+1;
        e.leftOffset=clamp(e.leftOffset,0.,std::max(0.,44.*total-list.size.height));
        [NSGraphicsContext saveGraphicsState];NSRectClip(list);
        for(int k=-1;k<int(e.plan().routes.size());++k){
            const auto y=list.origin.y+(k+1)*44.-e.leftOffset;
            const auto a=box(14.,y,l-28.,40.);
            if(!NSIntersectsRect(a,list))continue;
            hit(NSIntersectionRect(a,list),Key::Select,k);
            const auto* u=k<0?nullptr:&e.plan().routes[k];
            const auto t=u?typeOf(u->kind):-1;
            const auto tint=hue(t);
            const bool hot=e.selected==k;
            const bool hover=NSPointInRect(e.mouse,a);
            rect(a,hot?0x173d39:hover?0x23373b:base,1.,4.);
            if(hot)rect(box(14.,y+4.,2.5,32.),mint);
            symbol(icon(t),xy(33.,y+20.),13.,tint);
            NSString* main=u?[NSString stringWithFormat:@"%02d  %@",k+1,ns(types[t].label)]:@"飞行起点";
            text(main,box(52.,y+3.,l-71.,18.),12.5,hot?white:0xd0dfe1,true);
            NSString* desc=!u?[NSString stringWithFormat:@"离地 %.0f m   ·   %.0f°",e.plan().altitude,wrapDegrees(e.plan().yaw/rad)]:
                u->kph&&u->points.size()>=2?[NSString stringWithFormat:@"%@ %.0f km/h    %zu 点",u->loop&&u->points.size()>2?@"环行":@"折返",u->kph,u->points.size()]:
                u->respawn?[NSString stringWithFormat:@"驻守    ·    %.0f 秒重生",u->respawn]:@"驻守    ·    不重生";
            text(desc,box(52.,y+21.,l-71.,16.),10.5,hot?0xb1dcd0:muted);
        }
        [NSGraphicsContext restoreGraphicsState];
        if(total*44.>list.size.height){
            rect(box(l-9.,list.origin.y+list.size.height*e.leftOffset/(total*44.),2.,list.size.height*list.size.height/(total*44.)),mint,.54);
        }
    }
    void rail(double y,Key key,NSString* label,NSString* value,double t,int tint=mint){
        const auto a=x+18.,len=r-36.;
        text(label,box(a,y,len*.53,21.),12.,muted,true);
        right(value,box(a+len*.42,y,len*.58,21.),13.,white,true);
        auto at=a+sat(t)*len;
        rect(box(a,y+29.,len,3.),border,1.,2.);
        rect(box(a,y+29.,at-a,3.),tint,1.,2.);
        const auto b=box(a,y+20.,len,21.);hit(b,key);
        disk(xy(at,y+30.5),NSPointInRect(e.mouse,b)?6.:4.5,tint);
        disk(xy(at,y+30.5),2.,ink);
    }
    void inspector(){
        rect(box(x,top,r,bottom-top),panel);
        rect(box(x,top,1.,bottom-top),border);
        const auto a=x+17.,d=r-34.;
        auto& p=e.plan();auto* u=e.route();
        const auto k=u?typeOf(u->kind):-1;const auto tone=hue(k);
        section(a,top+13.,@"部署参数",true);
        if(u){
            button(box(w-89.,top+10.,32.,27.),Key::Duplicate,@"",@"plus.square.on.square");
            button(box(w-52.,top+10.,34.,27.),Key::Delete,@"",@"trash",false,0,true,red);
        }
        rect(box(a,top+48.,d,39.),base,1.,4.);
        symbol(icon(k),xy(a+17.,top+68.),14.,tone);
        text(u?[NSString stringWithFormat:@"%02d   %@",e.selected+1,ns(info(u->kind).label)]:@"玩家   /   飞行起点",
             box(a+35.,top+49.,d-63.,37.),14.,tone,true);
        if(u){
            symbol(@"chevron.down",xy(a+d-17.,top+68.),11.,muted);
            hit(box(a,top+48.,d,39.),Key::ChangeType);
        }
        auto angle=wrapDegrees((u?u->yaw:p.yaw)/rad);
        rail(top+100.,Key::Heading,@"初始朝向",num(angle,@"°"),angle/359.,tone);
        if(!u){
            rail(top+146.,Key::Height,@"起飞高度",num(p.altitude,@" m"),(p.altitude-50.)/1050.,sky);
            rect(box(a,top+206.,d,1.),border);
            section(a,top+218.,@"起点位置");
            auto v=p.start;
            text([NSString stringWithFormat:@"北 %+.1f   东 %+.1f",v.x,v.y],box(a,top+247.,d,21.),12.,white,true);
            text([NSString stringWithFormat:@"地面 %.1f m    离地 %.0f m",v.z,p.altitude],box(a,top+271.,d,20.),12.,muted);
            button(box(a,top+306.,d*.6,31.),Key::EditPoint,@"输入坐标",@"number");
            button(box(a+d*.6+6.,top+306.,d*.4-6.,31.),Key::Focus,@"定位");
            section(a,top+362.,@"操作");
            int i=0;
            for(NSString* tip in @[@"拖动蓝色起点修改位置。",@"左侧选取车种后点地图放置。",@"继续点地图可以添加路径点。",@"右键或回车结束走线。"]){
                text(tip,box(a,top+392.+22.*i++,d,21.),11.5,muted);
            }
            return;
        }
        if(e.canPath())rail(top+146.,Key::Speed,@"移动速度",u->kph?num(u->kph,@" km/h"):@"驻守",u->kph/speedLimit(u->kind),tone);
        else {
            text(@"固定部署",box(a,top+146.,d,21.),12.,tone,true);
            text(@"与步兵配合，提供镭射指示。",box(a,top+168.,d,19.),11.5,muted);
        }
        rail(top+192.,Key::Delay,@"刷新间隔",u->respawn?num(u->respawn,@" 秒"):@"不重生",u->respawn/300.,tone);
        const double half=(d-6.)*.5;
        button(box(a,top+244.,half,28.),Key::Loop,@"往返",nil,!u->loop,0,e.canPath());
        button(box(a+half+6.,top+244.,half,28.),Key::Loop,@"环行",nil,u->loop,1,u->points.size()>2);
        const auto n=u->points.size();
        NSString* status=!e.canPath()?@"镭射指示器不沿路线移动":n<2?@"单点驻守，续画可设移动路线":n==2?@"第三个点起可以闭合环线":
            u->kph?[NSString stringWithFormat:@"一圈约 %.0f 秒   ·   %@",previewSeconds(*u),distance(pathLength(*u)*(u->loop?1.:2.))]:
                @"当前驻守，提速后开始移动";
        text(status,box(a,top+276.,d,20.),11.,muted);
        rect(box(a,top+306.,d,1.),border);
        section(a,top+318.,[NSString stringWithFormat:@"路径点   %zu",n]);
        button(box(w-110.,top+317.,56.,27.),Key::EditPoint,@"坐标");
        button(box(w-49.,top+317.,31.,27.),Key::RemovePoint,@"",@"minus",false,0,n>1,red);
        const auto list=e.rightList;
        e.rightOffset=clamp(e.rightOffset,0.,std::max(0.,32.*n-list.size.height));
        [NSGraphicsContext saveGraphicsState];NSRectClip(list);
        for(int j=0;j<int(n);++j){
            const auto pt=u->points[j];
            auto b=box(a,list.origin.y+j*32.-e.rightOffset,d,29.);
            if(!NSIntersectsRect(b,list))continue;
            const bool active=e.node==j;
            hit(NSIntersectionRect(list,b),Key::SelectNode,j);
            rect(b,active?0x1a403c:NSPointInRect(e.mouse,b)?cell:base,1.,3.);
            text(j?num(j+1):@"起",box(a+8.,b.origin.y,27.,29.),11.5,active?mint:muted,true);
            text([NSString stringWithFormat:@"N %+.0f    E %+.0f",pt.x,pt.y],box(a+35.,b.origin.y,d-73.,29.),11.5,white,false,NSTextAlignmentLeft,true);
            right(num(pt.z,@"m"),box(a+d-50.,b.origin.y,44.,29.),10.,muted);
        }
        [NSGraphicsContext restoreGraphicsState];
        if(n*32.>list.size.height)rect(box(w-10.,list.origin.y+list.size.height*e.rightOffset/(n*32.),2.,list.size.height*list.size.height/(n*32.)),mint,.55);
        if(!e.canPath())button(box(a,bottom-44.,d,31.),Key::Focus,@"定位指示器",@"scope");
        else button(box(a,bottom-44.,d,31.),Key::Append,e.tool==Tool::Path?@"结束走线":@"续画路线",e.tool==Tool::Path?@"checkmark":@"point.topleft.down.to.point.bottomright.curvepath",e.tool==Tool::Path);
    }
    void toolbar(){
        const double y=top+8.;
        rect(box(l,top,x-l,46.),base);
        const bool tight=x-l<532.;
        auto j=l+10.;
        button(box(j,y,30.,30.),Key::Undo,@"",@"arrow.uturn.backward",false,0,!e.undo.empty());j+=35.;
        button(box(j,y,30.,30.),Key::Redo,@"",@"arrow.uturn.forward",false,0,!e.redo.empty());j+=44.;
        button(box(j,y,tight?52.:79.,30.),Key::Pick,@"选取",tight?nil:@"cursorarrow",e.tool==Tool::Pick&&!e.orbit);j+=tight?57.:84.;
        button(box(j,y,tight?52.:79.,30.),Key::Append,@"续画",tight?nil:@"point.3.connected.trianglepath.dotted",e.tool==Tool::Path&&!e.orbit,0,e.canPath());j+=tight?57.:84.;
        button(box(j,y,tight?54.:87.,30.),Key::Play,e.playing?@"停止":@"试跑",tight?nil:e.playing?@"stop.fill":@"play.fill",e.playing,0,!e.plan().routes.empty());
        button(box(x-135.,y,58.,30.),Key::Orbit,@"俯视",nil,!e.orbit,0);
        button(box(x-72.,y,61.,30.),Key::Orbit,@"3D",nil,e.orbit,1);
    }
    void grid(){
        const auto a=e.map;
        rect(a,ink);
        const auto& g=e.ground();
        auto p=e.screen({g.halfX,-g.halfY,0.});
        [NSGraphicsContext currentContext].imageInterpolation=NSImageInterpolationHigh;
        auto extent=box(p.x,p.y,2.*g.halfY*e.scale,2.*g.halfX*e.scale);
        auto visible=NSIntersectionRect(a,extent);
        if(chart&&!NSIsEmptyRect(visible)){
            const auto u=chart.size.width/extent.size.width,v=chart.size.height/extent.size.height;
            const auto src=box((NSMinX(visible)-p.x)*u,(NSMaxY(extent)-NSMaxY(visible))*v,
                               visible.size.width*u,visible.size.height*v);
            [chart drawInRect:visible fromRect:src operation:NSCompositingOperationSourceOver fraction:.94 respectFlipped:YES hints:nil];
        }
        if(!g.custom()){
            for(const auto& path:g.land->roads)for(size_t i=1;i<path.size();++i){
                auto u=e.screen(path[i-1]),v=e.screen(path[i]);
                line(u,v,0x0b181c,clamp(6.*e.scale,2.,9.),.47);
                line(u,v,0xa7bcb1,clamp(3.*e.scale,.65,3.3),.71);
            }
        }
        double metres=std::pow(10.,std::floor(std::log10(130./e.scale)));
        for(double k:{5.,2.,1.})if(metres*k*e.scale<=130.){metres*=k;break;}
        const auto step=metres*e.scale;
        const auto mid=e.screen({});
        const auto x0=NSMinX(a)+std::fmod(mid.x-NSMinX(a),step);
        const auto y0=NSMinY(a)+std::fmod(mid.y-NSMinY(a),step);
        for(double j=x0;j<NSMaxX(a);j+=step)
            line(xy(j,NSMinY(a)),xy(j,NSMaxY(a)),white,.75,.125);
        for(double j=y0;j<NSMaxY(a);j+=step)
            line(xy(l,j),xy(x,j),white,.75,.125);
        if(NSPointInRect(mid,a)){
            line(xy(mid.x-6.,mid.y),xy(mid.x+6.,mid.y),white,1.,.45);
            line(xy(mid.x,mid.y-6.),xy(mid.x,mid.y+6.),white,1.,.45);
        }
        rect(box(l+12.,NSMaxY(a)-34.,step+24.,26.),ink,.86,3.);
        const auto c=NSMaxY(a)-13.;
        line(xy(l+24.,c),xy(l+24.+step,c),white,1.4);
        for(double off:{0.,step})line(xy(l+24.+off,c),xy(l+24.+off,c-4.),white,1.4);
        title(metres<1.?num(metres*100.,@" cm"):distance(metres),box(l+15.,c-20.,step+18.,15.),10.,white);
    }
    void markers(){
        auto& p=e.plan();const auto m=e.map;
        const double secs=CFAbsoluteTimeGetCurrent()-e.startTime;
        for(int k=0;k<int(p.routes.size());++k){
            const auto& u=p.routes[k];
            const auto tint=hue(typeOf(u.kind));const bool sel=e.selected==k;
            const auto n=u.points.size();
            for(size_t i=1;i<n+size_t(u.loop&&n>2);++i){
                auto a=e.screen(u.points[i-1]),b=e.screen(u.points[i%n]);
                const auto d=std::hypot(a.x-b.x,a.y-b.y);
                line(a,b,ink,sel?4.:3.,.69);line(a,b,tint,sel?2.:1.25,sel?.97:.8,!u.kph);
                if(d>56.){
                    const auto angle=std::atan2(b.x-a.x,a.y-b.y);
                    tri(xy((b.x+a.x)*.5,(b.y+a.y)*.5),angle,sel?5.5:4.,tint);
                }
            }
            if(sel&&e.tool==Tool::Path&&NSPointInRect(e.mouse,m)){
                auto a=e.screen(u.points.back());
                line(a,e.mouse,tint,1.5,.85,true);
                auto d=(e.world(e.mouse)-u.points.back()).length();
                if(std::hypot(a.x-e.mouse.x,a.y-e.mouse.y)>96.){
                    R b=box((a.x+e.mouse.x)*.5-29.,(a.y+e.mouse.y)*.5-11.,58.,22.);
                    rect(b,ink,.91,3.);title(distance(d),b,11.,mint);
                }
            }
            for(size_t i=1;i<n;++i){
                auto at=e.screen(u.points[i]);
                if(!NSPointInRect(at,NSInsetRect(m,-16.,-16.)))continue;
                if(sel){
                    auto focus=int(i)==e.node;
                    disk(at,9.,ink);disk(at,8.,tint,1.,1.25);
                    if(focus)disk(at,12.,mint,.8,1.25);
                    title(num(i+1),around(at,9.),i<99?10.:8.,white);
                }else disk(at,2.75,tint);
            }
            if(e.playing&&u.kph&&n>1){
                const auto at=e.screen(onRoute(u,secs));
                disk(at,7.,ink);disk(at,5.,white);disk(at,2.25,tint);
            }
        }
        for(int pass=0;pass<=1;++pass)for(int k=-1;k<int(p.routes.size());++k){
            const auto* u=k<0?nullptr:&p.routes[k];
            const auto at=e.screen(u?u->points.front():p.start);
            const auto t=u?typeOf(u->kind):-1;
            const bool sel=k==e.selected;
            if(sel!=(pass==1)||!NSPointInRect(at,NSInsetRect(m,-23.,-23.)))continue;
            const int c=hue(t);
            const auto angle=u?u->yaw:p.yaw;
            if(sel||!u){
                const auto dir=xy(std::sin(angle),-std::cos(angle));
                const auto tip=xy(at.x+dir.x*32.,at.y+dir.y*32.);
                line(at,tip,c,1.6,.9);tri(tip,angle,5.,c);
                disk(at,17.,c,.9,1.5);
            }
            disk(at,13.,ink);disk(at,11.,c);
            if(u)title(num(k+1),around(at,10.),11.,ink);
            else tri(at,angle,8.,ink);
            if(sel){
                auto label=u?ns(info(u->kind).label):@"起点";
                auto b=box(at.x+18.,at.y+13.,label.length>3?79.:53.,21.);
                if(NSMaxX(b)>x-10)b.origin.x=at.x-18.-b.size.width;
                rect(b,ink,.93,4.);title(label,b,11.,c);
            }
        }
        if(!NSPointInRect(e.screen(p.start),m)&&e.tool==Tool::Pick){
            R locate=box(l+14.,m.origin.y+46.,102.,28.);
            button(locate,Key::Select,@"定位起点",@"airplane",false,-1,true,sky);
        }
        if(e.hoverOn&&NSPointInRect(e.mouse,m)&&!e.panning&&!e.drag&&e.tool!=Tool::Pick){
            const auto w=e.world(e.mouse);
            const bool player=e.tool==Tool::Start;
            const auto tone=e.ground().placeable(w,player)?hue(player?-1:e.palette):red;
            disk(e.mouse,11.,tone,.85,1.45);disk(e.mouse,3.,tone);
        }
    }
    void centerPanel(){
        const auto m=e.map;
        if(!e.orbit){
            [NSGraphicsContext saveGraphicsState];NSRectClip(m);
            grid();markers();
            auto north=xy(x-32.,m.origin.y+42.);
            disk(north,21.,ink,.85);disk(north,20.,muted,.4,1.);tri(north,0.,12.,white);
            title(@"N",box(north.x-12.,north.y-35.,24.,16.),11.,white);
            auto y=NSMaxY(m)-123.;
            button(box(x-44.,y,32.,32.),Key::Zoom,@"",@"plus",false,1);y+=37.;
            button(box(x-44.,y,32.,32.),Key::Zoom,@"",@"minus",false,-1);y+=37.;
            button(box(x-44.,y,32.,32.),Key::Fit,@"",@"scope");
            NSString* mode=e.playing?@"路线试跑":e.tool==Tool::Path?@"续画路线   ·   右键结束":e.tool==Tool::Start?@"移动飞行起点":
               e.tool==Tool::Spawn?[NSString stringWithFormat:@"部署  %@",ns(types[e.palette].label)]:e.ground().custom()?@"自定义地形":@"霜湾群岛";
            const auto length=std::min(202.,mode.length*12.+31.);
            R badge=box(l+14.,m.origin.y+14.,length,26.);
            rect(badge,ink,.89,4.);disk(xy(l+27.,m.origin.y+27.),3.,mint);
            text(mode,box(l+37.,m.origin.y+14.,length-28.,26.),11.,white,true);
            [NSGraphicsContext restoreGraphicsState];
        }else rect(m,ink);
        rect(box(l,NSMaxY(m),x-l,34.),base);
        if(e.orbit){
            text(@"拖动旋转   ·   双指缩放   ·   返回俯视编辑部署",box(l+13.,NSMaxY(m),x-l-26.,34.),11.5,muted);
        }else{
            const auto at=e.hoverOn&&NSPointInRect(e.mouse,m)?e.mouse:xy(NSMidX(m),NSMidY(m));
            auto v=e.world(at);
            auto label=[NSString stringWithFormat:@"N %+.1f     E %+.1f     H %.1f m",v.x,v.y,v.z];
            text(label,box(l+13.,NSMaxY(m),x-l-149.,34.),11.5,muted,false,NSTextAlignmentLeft,true);
            right(e.playing?@"预览速度  1×":@"滚轮缩放    拖动平移",box(x-143.,NSMaxY(m),129.,34.),11.,muted);
        }
    }
    void draw(){
        rect(box(0,0,w,h),ink);e.hits.clear();
        header();
        if(e.doc){toolbar();centerPanel();sidebar();inspector();}
        else if(!e.busy)title(@"请导入模型或打开已保存的地图。",box(20.,h*.5-19.,w-40.,38.),15.,muted);
        footer();
        if(e.busy){
            rect(box(0.,0.,w,h),ink,.81);
            title(ns(e.note),box(30.,h*.5-19.,w-60.,36.),16.,mint);
            e.hits.clear();
        }
    }
};
} // namespace air_maplab::ui
