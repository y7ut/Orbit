# Orbit 版本记录

## 0.6.5 · 旋转方向与艺术家顺序播放

- 互换 90°、270° 的画面和触摸映射，保留 0°、180°。
- 从艺术家页发起的顺序播放按该艺术家专辑列表续播。末张末曲自然结束后停止，播放键重播末曲。手动跨越首尾仍在该艺术家内循环。保留全曲库顺序、专辑循环、单曲循环与随机播放行为。
- [交互预览](prototype/artist-order-preview.html) · [验证记录](docs/verification.md)
- Orbit-beta0.6.5.zip SHA-256 为 `56c2c3337bc86586f8e69247a74c4bf37a3a5906a52011c675ea2efd0ba5cb5f`。

## 0.6.4 · 系统音量记忆

- 实体键与设置页共享系统音量。只更新 `sysconfig.db` 的 `SYSCONFIG.VOLUME`，保留系统上限和静音设置。连续调节合并写入，退出前补写。
- 实体音量键唤起直径 84 像素的居中浮窗，使用主题底色、顺时针进度弧和端点，1.1 秒后自动隐藏。
- 安装目录为 `apps/Orbit064/`。Orbit-beta0.6.4.zip 的 SHA-256 为 `ef6315d65a60ad2436006a1d30831a3b1d20e574cffb85247d566b58b18ffff1`。
- [验证范围与真机待测项](docs/verification.md)

## 0.6.3 · 本地 Git 起点

- 以已交付的 0.6.3 建立本地基线，保留歌词节奏估算与外圈定位，移除歌词时间微调和旧偏移读取。未改变播放器行为。
- 原生目录和浏览器原型分别在 src 和 prototype 维护。历史快照不回填 Git 提交。
- 原始安装包 Orbit-beta0.6.3.zip 的 SHA-256 为 `7c636dcc6bae2c71fcc60c4d32775240bd1efe6bfc25f7e22575ea8e5116dabe`。

[基线验证记录](docs/verification.md)
