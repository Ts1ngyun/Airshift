- (void)importModel {
    NSOpenPanel* dialog=[NSOpenPanel openPanel];
    dialog.allowedContentTypes=allowedFiles(@[@"fbx",@"obj",@"glb",@"gltf"]);
    dialog.resolvesAliases=NO;dialog.canChooseDirectories=NO;dialog.allowsMultipleSelection=NO;
    dialog.title=@"导入虚幻引擎导出的静态模型";
    dialog.message=air_copy::label(@"选择 FBX、GLB、glTF 或 OBJ。请在虚幻编辑器中先导出模型，保留同目录下的贴图和附属文件。");
    dialog.prompt=@"检查并导入";
    auto view=[[NSView alloc]initWithFrame:box(0.,0.,350.,156.)];
    auto units=options(view,124.,@"长度单位",@[@"自动识别",@"米",@"厘米",@"毫米"]);
    auto axis=options(view,92.,@"竖直方向",@[@"跟随文件或格式",@"Z 轴向上",@"Y 轴向上"]);
    auto turn=options(view,60.,@"顺时针旋转",@[@"0°",@"90°",@"180°",@"270°"]);
    auto flip=[NSButton checkboxWithTitle:@"左右镜像" target:nil action:nil];
    flip.frame=box(109.,29.,229.,22.);[view addSubview:flip];
    auto hint=[NSTextField labelWithString:air_copy::label(@"仅静态网格。原生 .uasset 和 .umap 请先导出。")];
    hint.textColor=NSColor.secondaryLabelColor;hint.font=[NSFont systemFontOfSize:11.];
    hint.frame=box(0.,2.,348.,20.);[view addSubview:hint];
    dialog.accessoryView=view;dialog.accessoryViewDisclosed=YES;
    [dialog beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse result){
        if(result!=NSModalResponseOK||!dialog.URL||self->editor->closing)return;
        try {
            const auto path=pathOf(dialog.URL);
            ImportSettings settings{int(units.indexOfSelectedItem),int(axis.indexOfSelectedItem),int(turn.indexOfSelectedItem),flip.state==NSControlStateValueOn};
            auto land=self->editor->stock;
            [self beginWork:[path,land,settings](Outcome& r){r.next=importDocument(path,land,settings);}
                  note:@"正在读取网格、贴图和地面高度…"];
        }catch(const std::exception& err){[self showError:ns(err.what())];}
    }];
}
- (void)openFile:(const fs::path&)file {
    const auto path=file;
    auto land=editor->stock;auto ground=editor->doc?editor->doc->ground:nullptr;
    const auto home=editor->home;
    [self beginWork:[path,land,ground,home](Outcome& r){
        auto selected=path;
        if(ext(path)==".zip"){
            const auto result=air_packs::install(home,path,[](const auto& p,int slot){air_packs::verify(readChecked,p,slot);});
            selected=result.file;
        }
        r.next=openDocument(selected,land,ground);}
          note:@"正在校验地图与部署…"];
}
- (void)pickFile {
    auto dialog=[NSOpenPanel openPanel];
    dialog.allowedContentTypes=allowedFiles(@[@"airmap",@"json",@"zip"]);
    dialog.resolvesAliases=NO;dialog.canChooseDirectories=NO;dialog.allowsMultipleSelection=NO;
    dialog.title=@"打开地图方案";
    dialog.message=air_copy::label(@"可以选地图 ZIP、.airmap 或个人部署 .json。载入后先预览，再保存。");
    dialog.prompt=@"打开";
    [dialog beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse result){
        if(result!=NSModalResponseOK||!dialog.URL||self->editor->closing)return;
        try {[self openFile:pathOf(dialog.URL)];}
        catch(const std::exception& err){[self showError:ns(err.what())];}
    }];
}
- (void)exportFile:(BOOL)complete {
    auto dialog=[NSSavePanel savePanel];
    NSString* ext=complete?@"airmap":@"json";
    dialog.allowedContentTypes=allowedFiles(@[ext]);dialog.allowsOtherFileTypes=NO;
    dialog.extensionHidden=NO;dialog.canCreateDirectories=YES;
    dialog.title=complete?@"导出完整地图":@"导出个人配置";
    dialog.message=complete?air_copy::label(@"将模型、底色贴图、刷新点与路线保存在一个文件中。"):air_copy::label(@"仅保存刷新点与路线等参数。导入时需要相同的地图。");
    dialog.nameFieldStringValue=[fileBase(ns(editor->plan().name)) stringByAppendingPathExtension:ext];
    dialog.prompt=@"导出";
    [dialog beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse result){
        if(result!=NSModalResponseOK||!dialog.URL||self->editor->closing)return;
        try {
            const auto path=pathOf(dialog.URL);
            const auto draft=*self->editor->doc;
            auto activeFile=storage(self->editor->home)/"project.airmap";
            std::error_code ec;ensure(!fs::equivalent(path,activeFile,ec)&&path.lexically_normal()!=activeFile.lexically_normal(),
                "请导出到个人文件夹。要替换生效中的地图，请选择「保存并启用」。");
            [self beginWork:[path,draft,complete](Outcome& r){
                exportDocument(path,draft,complete);
                r.message=complete?"完整地图已导出，包含模型和部署。":"个人配置已导出。导入时需要载入对应地图。";
            } note:complete?@"正在打包完整地图…":@"正在导出个人配置…"];
        }catch(const std::exception& err){[self showError:ns(err.what())];}
    }];
}
- (void)chooseExport:(NSMenuItem*)sender {[self exportFile:sender.tag==1];}
- (void)chooseOpen:(NSMenuItem*)sender {
    const auto restore=sender.tag==1;
    [self confirm:restore?@"恢复上次方案":@"打开其他方案" action:^{
        if(restore)[self openFile:storage(self->editor->home)/"project.airmap"];
        else [self pickFile];
    }];
}
- (void)chooseType:(NSMenuItem*)sender {
    editor->changeType(int(sender.tag));[self redraw];
}
- (void)popup:(Hit)button {
    auto& e=*editor;
    NSMenu* menu=[[NSMenu alloc]initWithTitle:@"地图工坊"];
    const auto add=[&](NSString* label,SEL action,int index,bool selected=false){
        auto row=[[NSMenuItem alloc]initWithTitle:label action:action keyEquivalent:@""];
        row.tag=index;row.target=self;row.state=selected?NSControlStateValueOn:NSControlStateValueOff;[menu addItem:row];
    };
    if(button.key==Key::Open){
        if(!e.canRestore){[self chooseOpen:nil];return;}
        add(@"打开 ZIP、.airmap 或 .json…",@selector(chooseOpen:),0);
        add(@"恢复上次保存的方案",@selector(chooseOpen:),1);
    }else if(button.key==Key::Export){
        add(@"个人配置    .json",@selector(chooseExport:),0);
        add(@"完整地图    .airmap",@selector(chooseExport:),1);
    }else if(button.key==Key::ChangeType&&e.route()){
        for(int k=0;k<int(std::size(types));++k)add(ns(types[k].label),@selector(chooseType:),k,e.route()->kind==types[k].kind);
    }
    [menu popUpMenuPositioningItem:nil atLocation:xy(button.bounds.origin.x,NSMaxY(button.bounds)+3.) inView:self];
}
- (void)coordinates {
    auto& e=*editor;const auto pos=e.point();
    auto alert=[NSAlert new];alert.messageText=@"输入坐标";
    alert.informativeText=air_copy::label(@"单位为米，以地图中心为原点。高度随地形自动更新。");
    NSView* group=[[NSView alloc]initWithFrame:box(0.,0.,276.,69.)];
    auto north=coordinateField(group,38.,@"北向  X",pos.x),east=coordinateField(group,5.,@"东向  Y",pos.y);
    north.nextKeyView=east;alert.accessoryView=group;alert.window.initialFirstResponder=north;
    [alert addButtonWithTitle:@"移动"];[alert addButtonWithTitle:@"取消"];
    [alert beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse result){
        if(result!=NSAlertFirstButtonReturn||self->editor->closing)return;
        auto& state=*self->editor;Vec3 p;
        if(!parseCoordinate(north.stringValue,p.x)||!parseCoordinate(east.stringValue,p.y)){
            [self showError:@"请填写有效的米数。坐标须位于地图范围内。"];return;
        }
        auto before=state.snapshot();p.z=state.ground().sample(p.x,p.y);
        if(state.moveTo(p)){
            if(!sameValues(before,state))state.mark(std::move(before));
            state.center=p;state.message("位置已更新。");
        }
        [self redraw];
    }];
}
- (void)saveActive {
    const auto home=editor->home;const auto snapshot=*editor->doc;
    [self beginWork:[home,snapshot](Outcome& out){
        out.active=snapshot.publish();
        persist(home,out.active);out.apply=true;
    } note:@"正在保存地图与部署…"];
}
- (void)checkAndSave {
    auto& e=*editor;
    try{
        auto plan=e.plan();validate(plan,e.ground().custom());
        auto warning=routeWarning(*e.doc);
        if(warning.empty()){[self saveActive];return;}
        auto alert=[NSAlert new];alert.messageText=@"检查行驶路线";
        alert.informativeText=air_copy::label(ns(warning));
        [alert addButtonWithTitle:@"返回调整"];[alert addButtonWithTitle:@"仍然启用"];
        [alert beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse choice){
            if(choice==NSAlertSecondButtonReturn)[self saveActive];
        }];
    }catch(const std::exception& err){[self showError:ns(err.what())];}
}
- (void)showHelp {
    auto sheet=[NSAlert new];sheet.messageText=@"地图工坊";
    sheet.informativeText=air_copy::label(@"机库按 I 导入 ZIP，再在工坊顶部选择地图。可编辑部署，原来的地图包会保留。\n\n"
      @"从虚幻编辑器导出静态模型，建议使用带底色贴图的 GLB。FBX、glTF、OBJ 也可导入。单位和竖轴可在文件窗口设置。\n\n"
      @"选单位后点地图设置刷新点。继续点出路线，右键或回车完成。拖节点可移动，双击可输入坐标。速度设为 0 即为驻守，刷新间隔 0 表示不重生。\n\n"
      @"拖空地平移，滚轮缩放。⌘Z 撤销，⇧⌘Z 重做，⌘D 复制。试跑显示行进节奏，实战中陡坎和建筑会阻断行驶。\n\n"
      @"「保存并启用」用于下次训练。「导出方案」可保存独立地图，或只存当前地图的个人部署。");
    [sheet addButtonWithTitle:@"明白了"];
    [sheet beginSheetModalForWindow:self.window completionHandler:nil];
}
