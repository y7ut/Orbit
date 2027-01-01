# 用同一仓库发布 Orbit 和主页

## 主页

[Pages 工作流](../.github/workflows/pages.yml) 只上传 [site](../site/) 目录。首次启用时，在仓库 Settings → Pages → Build and deployment → Source 选择 GitHub Actions。将工作流和主页合入并推送到 main 后，修改 site 或 Pages 工作流会自动部署，也可从 Actions 手动运行 Orbit homepage。默认项目地址预计为 https://y7ut.github.io/Orbit/ ，以部署结果为准。

直接打开 [index.html](../site/index.html) 预览。首屏居中展示简介和下载入口，杏黄色手绘 DISC 位于安装区。全页共使用 8 张 DISC v273 上 Orbit 0.7.8 的静态渲染帧。播放列表使用隔离示例数据。新建歌单工具在浏览器本地下载 0 字节文件，不上传歌单名。将文件放入 TF 卡根目录的 Playlists/，避免覆盖同名歌单。安装 Playwright 和 Chrome 后可运行 `node docs/check-home.cjs` 检查页面。主页从 y7ut/Orbit 的最新公开 Release 匹配版本和 ZIP，遇到接口限流、断网、缺包或旧响应时保留已核验的直链和发布列表链接。新版本发布并核验后，更新 site/index.html 中的 data-version、下载地址与按钮文案，并同步 docs/check-home.cjs。迁移仓库时同步调整 HTML、JS 和测试里的地址。

公开下载需要访客有权读取 Release。私有仓库即便启用了公开 Pages，也不会公开其 Release 附件。若要保留私有源码并公开分发，建议单独建公开分发仓库承载主页和安装包。不要把访问令牌写入网页。[GitHub Pages 配置说明](https://docs.github.com/en/pages/getting-started-with-github-pages/configuring-a-publishing-source-for-your-github-pages-site)

## 标签发布

[发布工作流](../.github/workflows/release.yml) 仅处理新推送的 vX.Y.Z。先按 [开发指南](../Agent.md) 完成版本同步、测试与验收。确认允许推送后，在包含工作流的交付提交上创建新标签并单独推送该标签。已有的 v0.7.8 指向旧提交，不会自动补发，勿移动旧标签。

```sh
python3 docs/check-version.py
version=$(cat VERSION)
git tag -a "v$version" -m "Orbit Beta $version" && git push origin "refs/tags/v$version"
```

Ubuntu 24.04 runner 检查版本，检出固定 SDK，解包宿主库，在 Docker 内交叉编译，执行图标与 ZIP 检查。只有发布任务拥有 contents 写权限。它校验 ZIP 后创建带自动说明的常规 Release，以便 latest 接口发现。名称保留 Beta。候选标签不会触发。已存在的 Release 不覆盖。主页无需随标签重新部署。

下载 ZIP 和同名 .sha256 到同一目录后，运行 `shasum -a 256 -c Orbit-beta*.zip.sha256` 核对。
