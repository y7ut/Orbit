# 0.6.3 本地仓库基线核验

- 以已交付的 beta-0.6.3 为源，核对原生源码、测试、资源、原型与交互用例。已有发行 ZIP 保留在外层 releases。
- 本机执行 sh src/tests/all.sh，九组通过。缺少 SYSCONFIG 的 SQLite 输出来自故意构造的回退用例。
- sh src/build.sh 与 sh src/tests/icon.sh 通过。交叉编译产出的 MIPS 主程序与原始 ZIP 中 Orbit063/orbit 逐字节一致。
- [Chrome 回归记录](prototypes.txt) 覆盖完整网页入口与 13 组交互，使用独立上下文和模拟数据。
- 本次未连接 DISC、安装或实听。浏览器回归不验证真机解码、帧率或耗电。
