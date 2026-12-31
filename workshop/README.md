# 掠空工坊

想先试飞，下载 [Mac 0.2.16 本体](https://github.com/Ts1ngyun/Airshift/releases/tag/native-0.2.16)。霜湾群岛随游戏提供。攀升和航天基地单独安装，没装时不会出现在机库。一张图也不装，仍然可以离线训练。

> [!IMPORTANT]
> **下载前请读**　工坊作品由提交者负责。作者和维护者不为内容、授权、质量、安全、适配、训练效果或持续在线担保。在法律允许的最大范围内，作者和维护者不承担因工坊作品或使用行为产生的损失。依法不能排除的责任与用户法定权利不受影响。请先看[完整须知](../DISCLAIMER.md)和[权利说明](../NOTICE.md)，备份本机作品。

## 选地图

| 地图 | 适合练什么 | 训练设置 | ZIP |
|---|---|---|---|
| [攀升 · Iceland](https://github.com/Ts1ngyun/Airshift/releases/download/workshop-0.2.15/Airshift-Iceland-0.2.15.zip) | 从山顶找洞口，在空投落地前摘车 | 自定义训练 18 个部署点，摘车仅生成空投目标 | 207 MB |
| [航天基地 · SpaceCenter](https://github.com/Ts1ngyun/Airshift/releases/download/workshop-0.2.15/Airshift-SpaceCenter-0.2.15.zip) | 穿过建筑群，判断分散的毒刺从哪儿来 | 自定义训练 17 个部署点，全都是毒刺使用分散阵地 | 547 MB |

地图使用项目方提供的《三角洲行动》模型和贴图，经过转换、合并与局部近似。权利归原权利人。掠空独立制作，未获官方背书。两张地图中仅作者有权许可的练习部署和路线配置按 [Airshift-NC-1.0](../LICENSES/Airshift-NC.md) 提供，未经另行许可禁止商用。下载或公开可见不授予原游戏素材的独立使用、复制、商用或再分发权。

1. 机库按 G 打开「创意工坊」，选一张地图，确认使用条件后点击「下载并安装」。也可打开[地图发布页](https://github.com/Ts1ngyun/Airshift/releases/tag/workshop-0.2.15)，下载上表中的一个或两个文件。保留 ZIP，不用解压。请避开 GitHub 自动生成的 Source code 存档。
2. 如果是网页下载的 ZIP，拖进机库或按 I 导入。在「已安装」里点「启用地图」。安装单张图建议预留 4 GB，两张一起装建议留 6 GB。
3. 在自定义训练里点地图名切换。选高模看清近处建筑，画质档位单独控制渲染分辨率。想练摘车时，选武直或固定翼，切到专项训练中的摘车。第一次可从洞口正上方看空投。
4. 自制地图支持不含脚本的 .airmap。分享基于攀升或航天基地的部署时，只导出 JSON，朋友需自行安装同一张图。

Mac 0.2.16 在游戏内提供地图、涂装、已安装和我的作品四个页面。只有主动联网时才会向 GitHub 及其分发节点请求数据。浏览和下载无需登录，已装内容可离线玩。也可使用[应用内置命令](../native/Tools/Workshop/README.md)。两张地图沿用 0.2.15 的签名发布包，已装用户不用重下。

## 分享自己的地图和涂装

在 [地图工坊](../native/Tools/MacPreview/MapLab/地图工坊.md) 或 [涂装工坊](../native/Tools/MacPreview/涂装工坊.md) 保存后回机库按 G，选「我的作品」，导出原创 .airmap 或 .airpaint。只想发给朋友，直接发这个文件即可。**图片会随涂装一起交付**。地图可能含贴图和自定义模型，请先确认有权分享，并移除私人信息。

公开投稿只接收有分发权限的数据文件。请勿上传程序、脚本、DLL、原游戏文件包、账号凭据、个人回放或整份存档。作者和维护者在法律允许范围内免责。投稿者对作品和使用条件承担相应责任。

在「我的作品 → 准备投稿」填写标题、作者、版本和许可，逐一核对三项声明，选择本机保存位置。可直接在网页上传，或使用本机已登录的 GitHub CLI 上传草稿，核对仓库和文件后再次确认才能公开。游戏不提供账号登录框。最后在网页提交收录申请，未经审核的作品不会进入目录。

### 可选的命令行方式

用 Python 3.11 或更高版本，在本仓库根目录准备作品。下面以固定翼涂装为例。替换路径、GitHub 名、名称和许可。作者字段用账号名，不加 @。

```sh
APP="/Applications/Airshift.app"
TOOL="native/Tools/Workshop/contribute.py"
python3 "$TOOL" prepare --app "$APP" --file "$HOME/Downloads/我的涂装.airpaint" \
  --out "$HOME/Downloads/airshift-submission" --author YourGitHubName \
  --version 1.0.0 --slug fog-wing --title '雾翼' --license Airshift-NC-1.0
python3 "$TOOL" inspect --app "$APP" --bundle "$HOME/Downloads/airshift-submission"
```

上面两步只写入本地新目录。地图用同样流程，文件扩展名为 .airmap。地图最大 488 MiB，涂装最大 27 MiB。作品编号以 map- 或 paint- 开头。更新沿用同一账号、类型和编号，提升三段版本号。许可可选本项目非商业资源许可、CC BY-NC 4.0、CC BY 4.0 或 CC0 1.0。根据实际权利选择。

希望公开投稿时，先检查生成的文件和 submission.json。可手动在自己有权发布的公开 GitHub 仓库创建 Release，标签用 submission.json 的 tag，附上这两个文件。也可运行 `python3 "$TOOL" publish --help` 阅读发布选项。发布需本人确认公开、权利、免责声明和确切的 SHA-256。公开资料可能被下载、转交或长期保存。

最后在这里[提交工坊收录申请](https://github.com/Ts1ngyun/Airshift/issues/new?template=workshop.md)。维护者复核内容和许可后，将确认的文件收入本仓库的发布页，再发布新版签名目录。未收录的作品不会自动进入游戏。投稿不代表获得官方认证或担保。

## 校验与下架

- [签名目录](catalog.json) · [验签公钥](verify.pub) · [维护说明](维护.md)。游戏按签名和 SHA-256 检查文件是否与发布记录一致。验证通过不等于作品安全或权属无争议。
- [侵权反馈及下架申请](https://github.com/Ts1ngyun/Airshift/issues/new?template=rights.md)请标明作品编号、版本、链接及权属线索。请勿公开身份证件、密钥、住址等敏感信息。核实后将视情况停止分发、下架或删除。已下载到他人设备的副本无法远程收回。
