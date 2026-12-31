# 两张训练地图的重建与检查

工程保留 Content/Flight/Maps 作为生成与回归输入。Mac 0.2.10 独立本体不携带这六个文件，机库按 I 或拖入地图 ZIP 后从独立用户目录加载。用 python3.12 -B Tools/Desktop/map_packs.py --out Saved/Packages 生成两张地图，重新编译应用，使清单同步。使用 --check 可核对现有清单。个人 .airmap 单文件 ZIP 无需进入发行清单。平时编译和试玩无需重建地图。生成器的输入是项目方已提供的关卡与静态网格导出，不接受加密容器或未经导出的游戏安装目录。

## 生成内容

| 文件 | 用途 |
|---|---|
| .airmap | 基础地形、合并模型、碰撞、底图、出生点和常规部署。攀升 18 组、航天基地 17 组，各有三辆巡逻车。 |
| .hdmesh | 高模选项的近景和中景分块。含静态模型及局部补接，并已按顶点烘焙环境遮蔽。 |
| .hdtex | 1024 × 1024 的 BC1 颜色与 BC5 法线图及其 11 层 mip。攀升有 131 组颜色和 131 组法线，航天基地有 118 和 66 组。 |

Mac 在自定义训练及攀升摘车中调用这套细节。基础层决定碰撞和路线。高模的金属扶手等装饰不新增碰撞。地图工坊只预览基础模型，个人部署加载时按几何标识决定是否沿用本机已安装高模。编辑器内的面数上限只针对单份基础层。没有 BC 纹理支持的设备保留基础贴图。细节文件无法读取时保留可用的基础层。

模型清单、交付摘要和测试报告仅保留在具备授权输入的开发副本中。

## 航天基地近景

0.2.10 在原有纹理块后追加 450 组材质绑定和 1,085 条可用贴图链。先运行 StreamingTexture.py 检查原始纹理和虚拟纹理页，再由 SurfaceMaterials.py 在原 UV 与几何上建立绑定。相关文件见 材质报告（完整开发副本）。缺图和旧包继续使用原有合并或替代材质。地图渲染取决于画质、视距和设备对 BC 纹理的支持。

0.2.9 的 [District.py](District.py) 从已提供散件中装配 829 种新增网格的 9,150 个实例。与原有细节层合计近景 9,191,881 面、中景 2,749,131 面。高模按不同尺寸的物件分别淡入，低模和碰撞共用基础地图。原材质纹理不完整，缺图时按材质槽与可读取的颜色参数着色。合并模型按 56 个分区共隐藏 16,558 个覆盖面，尾表为 ASMASK01 和 ASBAND01。

[Ready.py](Ready.py) 不再生成内场车道、抬高的支撑与划线。三辆车沿三个原始出口的外场路面巡逻。[CheckExits.py](CheckExits.py) 对五条横向采样线执行 7,050 次路面及障碍检查，客户端测试另验证实际往返与回放。重新制作地图后须更新部署 JSON、MapLayout.h 中的几何标识以及 MapCatalog.h。

补绘位置（完整开发副本） · 每块退让面数（完整开发副本） · 数量统计（完整开发副本）

## 生成条件

已在 Apple 芯片 Mac、Python 3.12、C++20 和 requirements.txt 中列出的版本上生成。maps 目录保留两图的 R16 地形、开口掩码、地面颜色处理结果及所需图像。上游输入包括项目方提供的六份可读数据。每个子目录内直接包含 Content，且必须保留原始文件名大小写。

| 目录 | 已有输入 |
|---|---|
| iceland | Airshift-Airdrop-Maps-Audio-20261230-iceland.zip 中的关卡 |
| iceland2 | Airshift-MapModels-Airdrop-20261230-iceland.zip 中的网格 |
| spacecenter | Airshift-Airdrop-Maps-Audio-20261230-spacecenter.zip 中的关卡 |
| spacecenter2 | Airshift-MapModels-Airdrop-20261230-spacecenter.zip 中的网格 |
| spacecenterHD | Airshift-SpaceCenter-HD-20261230-assets.zip 中的新增楼体、道具与材质实例 |
| spacecenterTextures | Airshift-SpaceCenter-Textures-20261230-assets.zip 中可读的贴图、虚拟纹理及实例 |

先在独立 Python 环境安装依赖，再在 AirshiftUE 目录运行。下例的两个目录改成现有导出目录与新的空输出路径。命令会创建最后一级输出目录，因此该级需尚不存在。

~~~sh
python3.12 -m pip install -r Tools/Maps/requirements.txt
python3.12 -B Tools/Maps/rebuild.py EXPORTED_SCENES Saved/MapRebuild0210 --verify
~~~

先核查 maps 中 12 个输入，再提取摆放、解码网格、生成基础层及两档细节，最后用 Occlusion.cpp 烘焙遮蔽。Baked 目录会含六个运行文件、两份独立的部署 JSON 和诊断记录。--verify 以此次 Mac 生成结果为基线，不修改工程。生成后核对六个运行文件的 SHA-256。跨平台数值环境或输入改动后，应先比对差异。修改基础地图时同步检查 MapLayout.h 的几何标识、部署文件、细节头和测试用位置。不要只替换单个文件。

## 可见性与投放

攀升保留了冰岛关卡的地形开口、通信塔、塔 B 和海岸，火山落点沿用第六组的地面位置。航天基地加载完整发射架以及 WithoutEvent Ma1 通道。不同事件版本未叠加。少量横梁、护栏和灯具由练习版补接。缺少原始材质槽时按已有物体类别着色。攀升战术底图由地形合成，航天底图为已提供的北向图。没有还原原游戏的完整动态事件、所有建筑室内、全套光照和可破坏系统。

从 AirshiftUE 运行以下测试。MapFrames0210 需未使用。对比页只内嵌同一台相机的渲染帧，无外部网络请求。

~~~sh
python3.12 -B Tools/core_check.py --jobs 4
python3.12 -B Tools/MacPreview/livery_check.py --build-dir Saved/Portable --out Saved/MapFrames0210 --map --presets
python3.12 -B Tools/Maps/compare.py Saved/MapFrames0210 Saved/两图画质对比.html
node Tools/Maps/verify_compare.cjs Saved/两图画质对比.html
clang++ -O2 -std=c++20 -I Source/Airshift/Sim -I Tests Tools/Maps/CheckDelivery.cpp Saved/Portable/obj/*.o -o Saved/CheckDelivery
Saved/CheckDelivery Content/Flight --dense
~~~

CheckDelivery 仅在独立验证中读取中近景几何，检查车辆与伞架顶点到可见层的垂直净距。TestIcelandDelivery 另核对地形、位置、视线、碰撞和实际拦截。动画时长、车辆部署及训练判定属于本项目。来源素材与衍生文件的许可见 [NOTICE](../../NOTICE.md)。
