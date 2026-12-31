- (void)activate:(Hit)hit {
    auto& e=*editor;const auto k=hit.key;
    if(e.busy||e.closing||k==Key::None)return;
    if(!e.doc&&k!=Key::Preset&&k!=Key::Import&&k!=Key::Open&&k!=Key::DefaultMap&&k!=Key::Cancel&&k!=Key::Information)return;
    if(k!=Key::Play&&k!=Key::Select&&k!=Key::SelectNode)[self stopPreview];
    if(k!=Key::Orbit&&k!=Key::Information&&k!=Key::Cancel)[self leaveOrbit];
    switch(k){
        case Key::Cancel:[self requestClose];break;
        case Key::Apply:[self checkAndSave];break;
        case Key::DefaultMap:{
            const auto home=e.home;
            [self confirm:@"恢复默认" action:^{
                [self beginWork:[home](Outcome& r){persist(home,nullptr);r.apply=true;} note:@"正在恢复默认地图…"];
            }];break;
        }
        case Key::NewStock:{
            auto land=e.stock;
            [self confirm:@"新建霜湾方案" action:^{
                [self beginWork:[land](Outcome& r){r.next=fresh(land);} note:@"正在绘制霜湾地形…"];
            }];break;
        }
        case Key::Preset:{
            const auto root=e.content;const auto home=e.home;const auto stock=e.stock;const int index=hit.arg;
            [self confirm:index==0?@"载入攀升":@"载入航天基地" action:^{
                [self beginWork:[root,stock,index,home](Outcome& r){
                    r.next=presetDocument(root,index,stock,home);
                    r.changed=false;
                } note:index==0?@"正在载入攀升地形和部署…":@"正在载入航天基地地形和部署…"];
            }];break;
        }
        case Key::Information:[self showHelp];break;
        case Key::Import:{[self confirm:@"导入新模型" action:^{[self importModel];}];break;}
        case Key::Open:case Key::Export:case Key::ChangeType:[self popup:hit];break;
        case Key::Pick:e.tool=Tool::Pick;break;
        case Key::Add:{
            const bool current=hit.arg<0?e.tool==Tool::Start:e.tool==Tool::Spawn&&e.palette==hit.arg;
            if(current)e.tool=Tool::Pick;
            else if(hit.arg<0){e.tool=Tool::Start;e.message("点地图移动飞行起点。");}
            else {
                e.palette=hit.arg;e.tool=Tool::Spawn;
                e.message("点地图放置"+string(types[hit.arg].label)+"。右键取消。");
            }
            break;
        }
        case Key::Append:if(e.canPath()){
            e.tool=e.tool==Tool::Path?Tool::Pick:Tool::Path;
            e.palette=typeOf(e.route()->kind);
            e.message(e.tool==Tool::Path?"点地图继续走线。右键或回车完成。":"路线已完成。");
        }break;
        case Key::Play:[self togglePreview];break;
        case Key::Orbit:
            if(!hit.arg)[self leaveOrbit];
            else if(!orbit){
                e.tool=Tool::Pick;
                try{orbit=buildOrbit(e,chart);[self addSubview:orbit];e.orbit=true;}
                catch(const std::exception& err){[self leaveOrbit];[self showError:ns(err.what())];}
            }
            break;
        case Key::Fit:e.fit();break;
        case Key::Zoom:e.zoom(hit.arg<0?1./1.5:1.5,xy(NSMidX(e.map),NSMidY(e.map)));break;
        case Key::Undo:e.travel(true);break;
        case Key::Redo:e.travel(false);break;
        case Key::Select:
            if(hit.arg>=-1&&hit.arg<int(e.plan().routes.size())){
                e.choose(hit.arg);
                if(!NSPointInRect(e.screen(e.point()),NSInsetRect(e.map,34.,34.)))e.center=e.point();
            }break;
        case Key::SelectNode:
            if(e.route()&&hit.arg>=0&&hit.arg<int(e.route()->points.size())){
                e.choose(e.selected,hit.arg);
                if(!NSPointInRect(e.screen(e.point()),NSInsetRect(e.map,34.,34.)))e.center=e.point();
            }break;
        case Key::Loop:
            if(e.canPath()&&e.route()->loop!=bool(hit.arg)){
                auto& path=*e.route();
                if(hit.arg&&(path.points.size()<3||(path.points.back()-path.points.front()).length()<=.20)){
                    e.message("至少需要 3 个不同节点，首尾自动连接。",true);break;
                }
                e.checkpoint();path.loop=bool(hit.arg);
            }break;
        case Key::EditPoint:e.tool=Tool::Pick;[self coordinates];break;
        case Key::Delete:e.remove(true);break;
        case Key::RemovePoint:e.remove(false);break;
        case Key::Duplicate:e.duplicate();break;
        case Key::Focus:e.focus(e.selected);e.center=e.point();break;
        default:break;
    }
    [self redraw];
}
- (void)resetMode {
    auto& e=*editor;
    if(e.drag||e.panning||slider(e.pressed.key)){
        if(e.drag||slider(e.pressed.key)){e.plan()=e.prior.plan;e.choose(e.prior.selected,e.prior.node);}
        else e.center=e.anchor;
        e.clearGesture();
    }else if(orbit)[self leaveOrbit];
    else if(e.playing)[self stopPreview];
    else e.tool=Tool::Pick;
    [self redraw];
}
- (void)cancelOperation:(id)sender {
    if(editor->busy||editor->closing)return;
    if(editor->tool!=Tool::Pick||editor->orbit||editor->playing||editor->drag||editor->panning||slider(editor->pressed.key))[self resetMode];
    else [self requestClose];
}
- (void)keyDown:(NSEvent*)ev {
    auto& e=*editor;
    if(e.busy||e.closing)return;
    if(ev.keyCode==53){[self cancelOperation:nil];return;}
    if(!e.doc||e.drag||e.panning||slider(e.pressed.key))return;
    switch(ev.keyCode){
        case 36:case 76:[self resetMode];return;
        case 51:case 117:if(e.route())[self activate:Hit{{},Key::RemovePoint}];return;
        case 49:[self activate:Hit{{},Key::Play}];return;
        default:break;
    }
    [super keyDown:ev];
}
- (BOOL)performKeyEquivalent:(NSEvent*)ev {
    if(!editor||editor->busy||editor->closing||!(ev.modifierFlags&NSEventModifierFlagCommand))return [super performKeyEquivalent:ev];
    auto key=ev.charactersIgnoringModifiers.lowercaseString;
    if(mapName.currentEditor){
        SEL command=[key isEqual:@"a"]?@selector(selectAll:):[key isEqual:@"x"]?@selector(cut:):
            [key isEqual:@"c"]?@selector(copy:):[key isEqual:@"v"]?@selector(paste:):nullptr;
        if(command&&[NSApp sendAction:command to:mapName.currentEditor from:nil])return YES;
        if([key isEqual:@"z"]){
            auto undo=mapName.currentEditor.undoManager;
            if(ev.modifierFlags&NSEventModifierFlagShift)[undo redo];else [undo undo];return YES;
        }
    }
    auto& e=*editor;
    if(!e.doc||e.panning||e.drag||slider(e.pressed.key))return [super performKeyEquivalent:ev];
    Key action=Key::None;
    if([key isEqual:@"z"])action=(ev.modifierFlags&NSEventModifierFlagShift)?Key::Redo:Key::Undo;
    else if([key isEqual:@"y"])action=Key::Redo;
    else if([key isEqual:@"d"]&&e.route())action=Key::Duplicate;
    else if([key isEqual:@"w"])action=Key::Cancel;
    else if([key isEqual:@"s"])action=Key::Apply;
    if(action==Key::None)return [super performKeyEquivalent:ev];
    [self.window makeFirstResponder:self];[self activate:Hit{{},action}];return YES;
}
- (P)location:(NSEvent*)ev {return [self convertPoint:ev.locationInWindow fromView:nil];}
- (void)mouseEntered:(NSEvent*)ev {[self mouseMoved:ev];}
- (void)mouseExited:(NSEvent*)ev {
    if(!editor)return;
    editor->hoverOn=false;editor->mouse=xy(-20.,-20.);
    self.needsDisplay=YES;
}
- (void)mouseMoved:(NSEvent*)ev {
    if(!editor||editor->busy||editor->closing)return;
    auto& e=*editor;e.mouse=[self location:ev];e.hoverOn=true;
    self.needsDisplay=YES;
}
- (void)mouseDown:(NSEvent*)ev {
    auto& e=*editor;if(e.busy||e.closing)return;
    [self.window makeFirstResponder:self];e.clearGesture();
    P p=[self location:ev];e.hoverOn=true;e.mouse=e.down=p;
    auto h=e.pick(p);
    if(h.key!=Key::None){
        if(slider(h.key)){
            [self stopPreview];[self leaveOrbit];
            e.prior=e.snapshot();e.pressed=h;e.slider(h,p);[self redraw];
        }else{
            [self activate:h];
            if(ev.clickCount==2&&h.key==Key::Select)[self activate:Hit{{},Key::Focus}];
            if(ev.clickCount==2&&h.key==Key::SelectNode)[self activate:Hit{{},Key::EditPoint}];
        }
        return;
    }
    if(!e.doc||e.orbit||!NSPointInRect(p,e.map))return;
    [self stopPreview];
    const auto target=e.at(p);
    if(e.tool!=Tool::Pick){
        // A short drag while placing pans instead of dropping a stray point.
        e.anchor=e.center;e.panning=true;
    }else if(target.first>=-1){
        e.choose(target.first,target.second);
        if(ev.clickCount==2)[self coordinates];
        else{e.prior=e.snapshot();e.anchor=e.point();e.drag=true;}
    }else{
        e.anchor=e.center;e.panning=true;
    }
    [self redraw];
}
- (void)mouseDragged:(NSEvent*)ev {
    auto& e=*editor;if(e.busy||e.closing||!e.doc)return;
    auto p=[self location:ev];e.mouse=p;
    double dx=p.x-e.down.x,dy=p.y-e.down.y;
    if(slider(e.pressed.key))e.slider(e.pressed,p);
    else{
        if(!e.changed&&std::hypot(dx,dy)<3.)return;
        e.changed=true;
        if(e.panning){e.center=e.anchor+Vec3{dy/e.scale,-dx/e.scale,0.};e.clampCenter();}
        else if(e.drag&&NSPointInRect(p,e.map)){
            auto v=e.anchor+Vec3{-dy/e.scale,dx/e.scale,0.};
            v.z=e.ground().sample(v.x,v.y);
            if(e.moveTo(v)&&e.warning){e.warning=false;e.messageUntil=0.;}
        }
    }
    self.needsDisplay=YES;
}
- (void)mouseUp:(NSEvent*)ev {
    auto& e=*editor;if(e.busy||e.closing||!e.doc)return;
    auto p=[self location:ev];e.mouse=p;
    if(e.drag||slider(e.pressed.key)){
        if(!sameValues(e.prior,e))e.mark(std::move(e.prior));
    }else if(e.panning&&!e.changed&&e.tool!=Tool::Pick&&NSPointInRect(p,e.map))e.place(e.world(p));
    e.clearGesture();[self redraw];
}
- (void)rightMouseDown:(NSEvent*)ev {if(editor->doc&&!editor->busy)[self resetMode];}
- (void)scrollWheel:(NSEvent*)ev {
    auto& e=*editor;
    if(e.busy||e.closing||e.panning||e.drag||!e.doc||slider(e.pressed.key))return;
    const auto p=[self location:ev];e.mouse=p;
    const double dy=ev.scrollingDeltaY*(ev.hasPreciseScrollingDeltas?1.:25.);
    if(NSPointInRect(p,e.leftList))e.leftOffset-=dy;
    else if(e.route()&&NSPointInRect(p,e.rightList))e.rightOffset-=dy;
    else if(NSPointInRect(p,e.map)&&!e.orbit)e.zoom(std::exp(clamp(dy*.008,-.5,.5)),p);
    self.needsDisplay=YES;
}
- (void)magnifyWithEvent:(NSEvent*)ev {
    auto& e=*editor;
    if(!e.doc||e.busy||e.closing||e.orbit||e.drag||e.panning)return;
    e.zoom(clamp(1.+ev.magnification,.5,1.8),[self location:ev]);self.needsDisplay=YES;
}
