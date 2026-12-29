# Orbit 开发指南

## 1. 开始工作前

面向 DISC v273 的 360 × 360 圆屏原生 C 播放器。使用中文汇报。先读 [首页](README.md)、[变更日志](CHANGELOG.md)、[验证记录](docs/verification.md) 和下方 Git 规则。核对 [VERSION](VERSION)、实际安装版本和当前分支。在线音乐研究暂停，不访问账号或凭证，不扫码、登录或刷新。

[完整原型](prototype/prototype.html) · [漫游](prototype/prototype.html#roam) · [歌词](prototype/prototype.html#lyrics) · [定位](prototype/prototype.html#seek)

## 2. 原生架构

下列文件均相对 src/。构建脚本编译该目录顶层的 `*.c`。`.inc` 由所属 C 文件按顺序包含，可能依赖前文静态变量和函数。不要单独编译它们。测试入口放在 `tests/`，避免引入第二个 main。

| 边界 | 文件 | 职责 |
|---|---|---|
| 启动和接口 | [main.c](src/main.c)、[orbit.h](src/orbit.h) | 进入可执行文件所在目录，动态加载固件解码器，分派正常运行、同步和测试。Provider 连接曲库、解码、定位和歌词 |
| 曲库与索引 | local.c、stock.inc、catalog.inc、codec.inc、title.inc、large.inc | 从系统库选取路径，复用或补读媒体信息，修复标题、识别编码、按目录和专辑标签分组，读写本地索引 |
| 页面与输入 | [ui.c](src/ui.c)、artists.inc、motion.inc、seek.inc、roam.inc、settings.inc、panel.inc | 主循环处理触摸、按键、页面切换和重绘。panel.inc 在 0.6 系列处理显示与触摸方向 |
| 同步与热切换 | scan.inc、capacity.h、child.h | 独立子进程更新索引，管道回传进度。主线程准备新视图容量，按路径重新定位当前曲目后切换索引 |
| 播放 | audio.c、volume.h、playback.inc | 音频线程持有曲目副本，处理 DAC 预热、解码、PCM、静音和淡入。0.6 系列在 playback.inc 保存模式和专辑定位 |
| 渲染与缓存 | draw.c、art.inc、theme.inc、resize.h、marquee.inc、highlight.inc | FreeType 排字、主题配色、封面工作线程、缩放和焦点滚动。0.6.3 用相邻时间戳与字形宽度估算行内进度 |
| 歌词与网络 | timing.inc、match.c、match.h、wifi.sh | 按全曲与局部速度估时，预留换气时间。优先读取本地同步歌词，手动请求 LRCLIB，预览确认后写入应用目录。复用已存网络，仅释放本应用建立的连接 |

### 数据与并发约束

- **曲目清单只来自系统库。** 固定只读查询 `/usr/data/fiio/db/song.db` 的 `SONG.PATH`。启动走 `--sync`，手动核验走 `--index`。不遍历 TF 卡寻找音乐，不要求 music 前缀，不写歌曲库。0.6.4 正常运行时仅在音量变化后写系统配置库的 SYSCONFIG.VOLUME，测试模式不写。允许读取库内文件元数据、同名 LRC、已知封面文件以及枚举应用自有缓存。
- 按完整路径去重。仅过滤完整回收站目录名，保留普通隐藏目录。延续现有格式、CUE 和音轨参数判断。路径不可直接拼入 shell 或 SQL。查询失败和成功返回空库要分开处理。
- **索引名固定为 `catalog`。** 布局标识写入文件头。先写同目录临时文件，检查写入和关闭结果，再重命名。读取验证长度、数量、路径和分组范围。失败保留上一份可用数据。曲目、专辑、艺术家、漫游和随机队列按需分配，检查溢出和分配失败。
- 交换曲库时避免线程继续引用旧数组。播放中的文件被移除时保留当前上下文，下一次启动再应用。0.6 的专辑定位以目录和专辑标签为键，避免持久化数组下标。记住位置不自动开播。
- 音频线程不做图像处理、网络请求或目录遍历。PCM 描述符设置 `FD_CLOEXEC`，子进程执行前关闭多余描述符，保留必要的进度管道。切歌回归覆盖后台任务同时运行的情况。
- 区分可重建的 `catalog`、`art41/` 与用户数据 `lyrics/`、`capacity`、`theme.v1`、`playback.v1`。清理封面只作用于封面缓存。独立版本不默认迁移旧目录，升级和回退前保护个人数据。
- 当前落盘主图为 512 × 512 原始像素，默认预算 128 MiB。内存中列表预览为 218 × 218，拼贴小图为 109 × 109，漫游方块为 134 × 134。独立持久化缩略图仍是讨论项。

## 3. 依赖和复现

| 环境 | 依赖 |
|---|---|
| 交叉编译 | DISC SDK，历史记录为 6289c1d。MIPS32r2 小端 O32、NaN2008。Docker 支持 linux/amd64，镜像 ubuntu:24.04。HOST_LIBS 指向已解包的编译器宿主依赖，含 lib/x86_64-linux-gnu 和 usr/lib/x86_64-linux-gnu |
| 链接与资源 | SDK 的 mips-linux-gnu-gcc、libdisc_hw.so.1、FreeType、tinyalsa、fiio_decoder 头文件、pthread、dl、m。首次构建缺少 stb_image.h 时由 build.sh 按固定来源下载并校验 SHA-256 |
| DISC 运行时 | 固件 libfiio_decoder.so、字体、帧缓冲、输入设备、PCM、sqlite3。大图路径用 djpeg 和 libz。歌词匹配用 curl 和 libcjson，联网辅助依赖系统 Wi-Fi 工具 |
| 本机工具 | POSIX shell、Docker、curl、shasum、zip、unzip、file、Clang 与 sanitizers、sqlite3。歌词测试另需 pkg-config、FreeType、libpng 和可用测试字体，生成 GIF 需 FFmpeg |
| 文档与原型 | Python 3.9+、Node.js、可被 Node 解析的 playwright 包和 Chrome。ADB 仅用于设备任务 |

先设置 `SDK` 与 `HOST_LIBS`。脚本中的临时路径只适用于原环境。以下从项目根目录运行，以 0.6.4 为例。

```sh
(
  set -eu
  : "${SDK:?请设置 DISC SDK 根目录}"
  : "${HOST_LIBS:?请设置宿主依赖目录}"
  export SDK HOST_LIBS
  cd src
  sh build.sh
  sh tests/all.sh
  sh tests/icon.sh
)
```

- [build.sh](src/build.sh) 开启 `-Wall -Wextra -Werror`。保留警告检查。目标产物为 `build/Orbit064/orbit`，不能在 Mac 上直接运行。
- [tests/all.sh](src/tests/all.sh) 覆盖 host、swap、release、roam、selection、wall、wifi、volume、playback、lyrics。老版本按各自脚本执行。部分用例用 sed 抽取 C 函数，重命名或调整边界时同步更新测试。预览命令 `sh tests/lyrics.sh --preview` 会重写预览资源。
- 从根目录运行 `python3 docs/check-links.py` 检查文档相对路径。当前网页专项检查可用 `node docs/check-prototypes.cjs sync roam`。全量脚本验证当前版本的完整入口和全部交互用例。

## 4. 开发和验收规范

1. 先确定复现条件和可观察的通过标准。沿用现有 C 风格和模块边界，限制改动范围。修改行为时增加对应的回归用例，错误路径也要能验证。
2. 圆屏以纯色背景、清晰黑体和少量操作提示为主。经典专辑轻点看曲目、长按松手播放。漫游轻点播放、长按松手看曲目。艺人长按无动作。保持滑动取消、惯性刹停、列表返回不重播与手动收放播控。
3. 涉及曲库时验证空库、大库、跨目录、回收站、未入库文件、写入失败和播放中更新。涉及播放时验证暂停恢复、切歌、定位、采样率、熄屏与恢复。歌词高亮是时间估算，不宣称精确逐字同步。
4. 先区分只读检查、准备安装目录、注册安装、启动测试。按用户当次要求执行。指定手动安装时不要自动注册或启动。需要准备目录时解压到 TF 卡 `apps/OrbitXYZ/`，核对七个文件、执行权限和回读结果。
5. 真机先核对 ADB 目标、固件、挂载、运行程序和 PCM。不要强停系统进程或抢占声卡。音频回归先静音，使用隔离目录、测试标记和固件交接。参考 [launch.sh](src/launch.sh) 与 [test.sh](src/test.sh)。`--ui-test` 为离屏测试，仍需隔离测试文件。
6. 分开报告源码检查、本机测试、原型、交叉编译、打包、设备回读、真机静音和实听。记录固件、实际版本、日志、异常与未测范围。不能用旧版本通过记录代替新版本验收。

## 5. 本地 Git 工作流与发布

### 仓库边界

- 自 0.6.3 起，唯一开发仓库为 Orbit 子目录。以下命令均从该仓库根目录执行。开始和交付前执行 `git rev-parse --show-toplevel`、`git status --short --branch` 和 `git remote -v`。仅在本地操作，不配置远端、不推送、不把子仓库加入外层索引。
- 上级目录中的 beta、beta-X.Y.Z、原型页面、发布 ZIP、历史摘要、归档和研究资料原位保留。新迭代维护一份源码，使用提交和标签留存历史，不再复制版本目录。查旧版用 `git show v0.6.3:src/ui.c`，需要独立复现时使用临时 detached worktree，保护当前工作树。
- 不覆盖他人改动，不擅自重置、清理或强制移动标签。SDK、凭证、卡上音乐、歌词、设备数据库、缓存、备份、构建产物、临时日志和 ZIP 均不入库。只按明确路径暂存并检查未跟踪文件。

### 分支和提交

1. `main` 保存已验证的本地交付版，起点为带注释标签 `v0.6.3`。从稳定分支按需创建 `feat/主题`、`fix/问题` 或 `experiment/方案`。实验未确认前不并入发布。
2. 每个独立改动连同对应原型、测试和文档一起验证、提交。执行 `git add -- 路径` 后检查 `git diff --cached --stat`、`git diff --cached --check` 和实际内容。使用中文 Conventional Commits，例如 `fix(sync): 过滤回收站曲目`、`feat(lyrics): 增加渐进高亮`。其他类型可用 perf、refactor、prototype、test、docs、release。
3. 多项变更从 main 建立 `release/X.Y.Z`，合并选定功能和修复分支并回归。小修复可直接在 fix 分支完成发布准备。不要把未验收的功能顺带合入。

### UI 先做原型，用户确认交互后再开发

- 新版本需求涉及界面设计或交互修改时，先更新完整原型，提供可操作的预览入口，让用户体验并确认。收到调整意见后继续修改原型，直到用户明确确认当前方案，再开始对应的原生开发。仅查看预览或要求试另一个方案不代表确认。

- 每次功能、测试和修复迭代都维护 `prototype/prototype.html`，保持离线可打开。对照原生页面入口、返回、手势、时间、持久化和异常状态。底层改动也要核验相关状态，说明无可见变化的部分。截图、GIF 和单项演示不能代替完整原型。
- 只使用本地模拟数据，不访问真实账号、音乐或网络。新增交互在 prototype 下添加对应的 *-check.js 并纳入默认全量检查。历史快照页不改写、不删除。
- 在新仓库运行 `node docs/check-prototypes.cjs`、`python3 docs/check-links.py` 和 `python3 docs/check-version.py`。保留通过的全量结果到 docs/prototypes.txt，更新 docs/verification.md。报告入口、结果与模拟边界。未同步或未验证时不得标记完成。

### 版本和交付

1. VERSION 为目标版本号，使用 X.Y.Z。重大变化升主版本，功能升次版本，修复升补丁。同步设置、构建与打包、安装及测试目录、日志名、原型、README 和 CHANGELOG。运行版本检查，不能只改 VERSION。桌面名保持 Orbit。
2. 运行原生构建、测试、图标检查和上面的原型回归。真机按任务授权验证，明确待测项。仅新版本执行 `sh src/package.sh`，核对七项白名单、权限、ZIP 完整性和 SHA-256。在 CHANGELOG 记录摘要，安装包存本仓库 releases/，不覆盖旧包。无需运行外层历史包生成脚本。
3. 在发布分支提交 `release: X.Y.Z`。候选版本可打 `vX.Y.Z-rc.1`。确认交付后将验证过的提交合入 main，优先使用 `git merge --ff-only 分支名`。若 main 已前进，先整合再复测。使用 `git tag -a vX.Y.Z -m "Orbit Beta X.Y.Z"` 标记交付，检查标签、提交、工作区和无远端状态。生成 ZIP、打标签、安装到真机分别记录。
