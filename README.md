# Orbit · SNOWSKY DISC

[主页源码](site/index.html) · [下载与校验文件](https://github.com/y7ut/Orbit/releases) · [GitHub 发布说明](docs/publishing.md)

开发记录从 Beta 0.6.3 开始。当前版本见 [VERSION](VERSION)。

[完整交互原型](prototype/prototype.html) · [漫游](prototype/prototype.html#roam) · [歌词](prototype/prototype.html#lyrics) · [开发与发布流程](Agent.md) · [变更日志](CHANGELOG.md) · [蓝牙耳机输出计划](docs/bluetooth.md) · [0.7.x 计划](docs/roadmap-0.7.md) · [音频调研 issue](docs/audio-transitions.md)

原生 C 播放器面向 DISC v273，360 × 360 圆屏。仅从系统数据库同步曲目，支持本地播放、艺术家、无限漫游、同步歌词与手动匹配。安装包解压到 TF 卡 apps 下，用 DISC 打开对应目录的 app.json。升级前备份设置与歌词。

**0.7.10** · [播放列表](prototype/prototype.html#playlists) · 同名图片设置歌单封面，浏览时记住各歌单的滚动位置。

**0.7.9** · [歌曲信息页预览](prototype/song-preview.html) · 三个按钮等高，左右各留 12 像素

**0.7.8** · [漫游地图与加载实测](docs/roam-078.md) · 按曲库大小拉开重复专辑，最多保留 96 张漫游封面

**0.7.7** · [圆角、阴影与进度环真机实测](docs/edge-benchmark.md)

**0.7.6** · [漫游性能实测](docs/roam-benchmark.md) · 保持手势、漂移速度与画质

**0.7.5** · [拼接封面与快滑原型](prototype/covers.html) · [真机性能对照](docs/cover-benchmark.md)

**0.7.4** · [歌单索引与增量加载实测](docs/playlist-benchmark.md) · [完整原型](prototype/prototype.html#playlists)

**0.7.3** · [体验浏览记忆、快捷添加与歌单快滑](prototype/prototype.html#browse) · [操作说明](prototype/README.md)

**0.7.2** · [完整原型：重复歌曲的播放来源](prototype/prototype.html#queue) · [回归结果](docs/verification.md)

**Beta 0.7.10** 的全新安装入口为 `apps/Orbit0710/app.json`。已有设备可保留原注册目录和设置，备份旧程序后原位更新。蓝牙输出单独规划，详见[开发与验收计划](docs/bluetooth.md)。

## 播放列表

把 `空房间.png` 和 `空房间.m3u8` 一起放在 TF 卡根目录的 `Playlists/` 下。主名须完全一致，扩展名不区分大小写。Orbit 依次尝试 JPG、JPEG、PNG，居中裁成方形。建议使用 512 × 512 到 2048 × 2048 的方图。空歌单也能设置封面。

替换或移走图片后重新进入「播放列表」。改名时一并改图片名。清理封面缓存会保留原图。歌单墙和曲目列表沿用自定义图的配色，播放和歌词仍跟随专辑。没有可用图片时恢复原有专辑拼贴或空歌单音符。

同一次运行中，从歌单墙返回各歌单时保留上次浏览位置。从播放页进入仍定位到正在播放的条目。退出后不保留滚动行。

- `browse.v1` 分别保存浏览模式、封面墙焦点和播放来源。重开回到上次浏览的封面，不恢复歌曲、进度或列表滚动行，不自动播放。歌单按文件名定位，找不到时回到首个可用歌单。无新记录时兼容 `playback.v1`。
- 仅歌单曲目页支持慢拖、快滑减速和整行吸附。滚动时先点一下刹停，再点选歌。

[交互原型](prototype/playlists-preview.html) · [五行滚动菜单](prototype/menu-preview.html)

- 首次创建卡根目录 `Playlists/` 时只生成一个空的「我的收藏」。目录已存在时尊重现有文件，不补回手动删除的列表。
- 在电脑上创建、删除或改名。文件名去掉 `.m3u8` 即为列表名。允许 0 字节文件。已有列表用 UTF-8，每行一条相对于列表的路径，例如 `../Music/专辑/01 歌曲.flac`。按文件顺序播放，保留重复项。支持 BOM、CRLF、注释及 EXTINF。每个文件最多 4 MiB 或 65536 条。仅解析系统库中已收录的本地歌曲。
- 轻点歌单封面进入曲目列表，长按松手从头播放。自动拼贴的主题取第一首可播放歌曲，封面墙和添加弹窗只计可播放条目。信息页按歌单原始行序编号，右下角列表按钮定位当前行。失效项可在列表中移除。顺序播放到末尾停止，列表循环和随机仅限当前列表。
- 专辑页顶部 ＋ 添加整张专辑，信息页左侧 ＋ 添加当前歌曲。无歌单时提示在电脑上创建，只有一个时直接添加，多个时每次选一个目标。左滑或长按曲目显示 ＋ 或 −，点 − 后需确认。移除正在播放的条目会让它播完，原始音乐文件不受影响。
- 电脑改动后重新进入播放列表模式读取。新拷入的音乐先更新系统曲库，再同步 Orbit。写入发生冲突时保留电脑端文件。

## 其他播放方式

从艺术家页选专辑或选曲开始顺序播放时，只在该艺术家的专辑间续播。最后一首自然结束后停止，再按播放重听末曲。只浏览其他页面不会改变播放范围。从全库或漫游开始的顺序播放仍按全库顺序循环。[体验跨专辑与停止](prototype/artist-order-preview.html)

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
