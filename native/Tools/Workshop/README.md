# 掠空工坊 · 0.2.16 Mac 试飞版

训练可离线进行。新存档只显示随游戏提供的霜湾。在机库按 G 打开创意工坊，阅读使用条件，在「地图」里选择攀升或航天基地，点「下载并安装」，完成后在「已安装」中启用。浏览与下载无需登录 GitHub。已有 ZIP 可直接导入，也可以从[地图发布页](https://github.com/Ts1ngyun/Airshift/releases/tag/workshop-0.2.15)下载对应的独立 ZIP，保留压缩状态。在机库按 I，或把 ZIP 拖进机库。两张图可以一起导入。导入完成再点「启用地图」。攀升可用于自定义训练和摘车，航天基地可用于自定义训练和全都是毒刺。旧版受支持的 ZIP 也能本地导入。

工坊作品由各提交者负责。作者及维护者不为来源、授权、安全、适配、训练效果或持续在线担保。在适用法律允许的最大范围内，作者及维护者不承担因工坊作品或使用行为产生的损失。法定权利与依法不能免除的责任不受影响。请备份自己的涂装和地图工程。

两张预设使用来源于《三角洲行动》的模型、贴图和地图名称，场景经过转换和精简，权利归原权利人。项目与厂商无隶属关系，未获官方背书。仅作者原创练习部署按 Airshift-NC-1.0 非商业许可提供。下载不授予原游戏素材的独立使用、商用或再分发权。侵权反馈或申请下架请通过[仓库 Issues](https://github.com/Ts1ngyun/Airshift/issues)标明作品编号、链接和权属线索。经核实后会采取下架、删除等措施。请勿公开个人证件、密钥或原始游戏包。

## 在 Mac 上操作工坊

在「已安装」中可校验、启用和卸载作品。卸载正在用的地图时回到霜湾，个人部署草稿仍会保留。按 M 编辑地图，按 L 编辑涂装，保存后回到「我的作品」导出。

## 可选命令行操作

如果需要用命令管理，先退出游戏，在解压后的文件夹打开终端。以下示例假定当前目录有 Airshift.app。

```sh
AIR="./Airshift.app/Contents/MacOS/Airshift"
"$AIR" --workshop notice
"$AIR" --workshop list
"$AIR" --workshop sync --accept-notice --allow-network
"$AIR" --workshop info iceland
"$AIR" --workshop install iceland --allow-network --accept-notice --confirm-rights
"$AIR" --workshop activate iceland --accept-notice --confirm-rights
```

仅在确认接受声明、拥有使用权后添加相应选项。只有 sync、install、update 可能访问 GitHub 和它的文件分发服务。GitHub 会收到网络地址及请求信息，不需要登录。游戏不会上传回放、设置、作品或账号信息。目录校验失败或网络断开时会标明旧缓存的状态。安装前请核对作品名、作者、版本、使用条件。签名和摘要校验只验证文件与发布记录一致。安装预设需要下载、解密和展开空间，建议单张预留 4 GB。

将 iceland 换成 spacecenter 即可安装航天基地。catalog 读取上次已验证的目录，verify 检查本地文件，update ID 使用最新签名目录检查更新。remove ID --confirm-remove 卸载已安装的项目。移除正在使用的预设后回到霜湾。其他地图、涂装和地图编辑器草稿分开保存。更新社区作品后重新 activate 才会替换使用中的副本。

## 个人作品

在地图工坊按提示保存，或在涂装工坊用 ⌘S 应用。退出游戏后可按下列方式导出。使用新的文件名，已存在的文件会保留。

```sh
"$AIR" --workshop export draft "$HOME/Downloads/我的地图.airmap" --accept-notice --confirm-rights
"$AIR" --workshop export-plan draft "$HOME/Downloads/我的部署.json" --accept-notice --confirm-rights
"$AIR" --workshop export vehicle-jet "$HOME/Downloads/固定翼.airpaint" --accept-notice --confirm-rights
"$AIR" --workshop validate "$HOME/Downloads/固定翼.airpaint"
"$AIR" --workshop import "$HOME/Downloads/固定翼.airpaint" --accept-notice --confirm-rights
```

涂装载具代号可用 jet、scout、heavy、transport、aa、tank、hauler、light-tank、runner、light。import 将文件加入资料库，使用 list 查 ID，再用 activate ID 启用。启用涂装前会备份同车型的个人设计。移除时若你已重新编辑，保留编辑后的版本。部署 JSON 只含出生点、路线等设置，需配合同一地形。预设地形请用 export-plan 导出部署。

## 投稿

只提交有权公开的 .airmap 或 .airpaint。投稿前请去除个人信息，确认所用图案、商标、模型与贴图的权限。提交者对作品负责，作者和维护者在法律允许范围内免责。公开内容可能被下载或保留。选「我的作品 → 准备投稿」，核对作者、版本与权利声明后生成两份文件。可在网页自行上传。若已登录 GitHub CLI，也可在游戏内确认上传草稿，再单独确认公开。上传仅限自己的公开仓库，最后在网页提交收录申请。目录经维护者审核和签名后更新。详见[工坊页面](https://github.com/Ts1ngyun/Airshift/tree/codex/airshift/workshop)。游戏不执行第三方脚本、插件程序或 DLL。
