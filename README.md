# Orbit · SNOWSKY DISC

本地 Git 开发仓库，从 Beta 0.6.3 开始。当前版本见 [VERSION](VERSION)。

[完整交互原型](prototype/prototype.html) · [漫游](prototype/prototype.html#roam) · [歌词](prototype/prototype.html#lyrics) · [开发与发布流程](Agent.md) · [变更日志](CHANGELOG.md) · [0.7 蓝牙验证与计划](docs/bluetooth-0.7.md)

原生 C 播放器面向 DISC v273，360 × 360 圆屏。仅从系统数据库同步曲目，支持本地播放、艺术家、无限漫游、同步歌词与手动匹配。安装包解压到 TF 卡 apps 下，用 DISC 打开对应目录的 app.json。升级前备份设置与歌词。

**Beta 0.6.5** 的安装入口为 `apps/Orbit065/app.json`。修正 90° 与 270° 的画面和触摸方向。从艺术家页选专辑或选曲开始顺序播放时，只在该艺术家的专辑间续播。最后一首自然结束后停止，再按播放重听末曲。只浏览其他页面不会改变播放范围。从全库或漫游开始的顺序播放仍按全库顺序循环。[体验跨专辑与停止](prototype/artist-order-preview.html)

**共享系统音量。** 启动读取系统音量、上限和静音状态。实体键与设置页共用一个值，最后一次调节约 400 毫秒后写回系统，正常退出前补写。原厂播放器下次读取系统音量时会用到新值。系统静音时两个入口均不调节，读取失败时保持无声。按实体音量键显示[居中圆环](prototype/volume-preview.html)，当前值位于圆心，圆弧按系统上限计算，最后一次按键后 1.1 秒自动隐藏。

在仓库根目录设置 SDK、HOST_LIBS 后执行以下命令。构建会准备并校验测试依赖 stb_image.h。

```sh
sh src/build.sh
sh src/tests/all.sh
sh src/tests/icon.sh
node docs/check-prototypes.cjs
python3 docs/check-links.py
```

历史版本、原始安装包和旧版网页在仓库外的上级目录留存。当前仓库可独立检出，构建依赖需另外提供。
