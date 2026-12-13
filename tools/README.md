# 载具外观转换

常规开发直接在项目根目录运行 `npm ci` 和 `npm run build`。已转换的网格和贴图随 `assets/fleet.json` 一起提供，游戏不会向外部网站请求文件。

仅在更新载具外观时，在项目根目录运行以下命令，将最后一个参数换成自己的 Viewer 的 docs 目录。

```sh
npm ci --prefix tools
node tools/import-viewer.mjs "../delta-force-vehicle-viewer/docs"
npm test
npm run build
```

本次资源由项目提供，来自 [Delta Force Vehicle Viewer](https://github.com/Minecraforever/delta-force-vehicle-viewer) 的本地副本，车辆清单日期为 2026-12-09。转换工具按清单读取 MFPK 内的 GLB 和对应贴图，使用 meshoptimizer 减面，合并静态批次，保留旋翼转轴。贴图转换为 WebP。场景只按需展开使用的车型，同款车型共享内存中的几何和纹理。

运直的资源中有倾转挂点，未包含对应的独立桨舱网格。游戏复用自建的旋翼、桨舱和倾转动画。固定翼喷口、小鸟的部分连接件也由 AIRSHIFT 补充。配装、计分、碰撞与外观互相独立。素材与源代码的许可范围分别适用。
