# Orbit · SNOWSKY DISC

本地 Git 开发仓库，从 Beta 0.6.3 开始。当前版本见 [VERSION](VERSION)。

[完整交互原型](prototype/prototype.html) · [漫游](prototype/prototype.html#roam) · [歌词](prototype/prototype.html#lyrics) · [开发与发布流程](Agent.md) · [变更日志](CHANGELOG.md)

原生 C 播放器面向 DISC v273，360 × 360 圆屏。仅从系统数据库同步曲目，支持本地播放、艺术家、无限漫游、同步歌词与手动匹配。安装包解压到 TF 卡 apps 下，用 DISC 打开对应目录的 app.json。升级前备份设置与歌词。

在仓库根目录设置 SDK、HOST_LIBS 后执行以下命令。构建会准备并校验测试依赖 stb_image.h。

```sh
sh src/build.sh
sh src/tests/all.sh
sh src/tests/icon.sh
node docs/check-prototypes.cjs
python3 docs/check-links.py
```

历史版本、原始安装包和旧版网页在仓库外的上级目录留存。当前仓库可独立检出，构建依赖需另外提供。
