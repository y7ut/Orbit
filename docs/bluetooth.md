# Orbit · 蓝牙耳机输出计划

目标是在播放前识别 DISC 可以使用的蓝牙耳机或音箱，并把本地音乐送到选定设备。范围为 DISC 发射音频（A2DP Source）。目前 Orbit 使用[本机 DAC](../src/audio.c)。蓝牙输出不预留版本号，待交互确认、真机验证和验收通过后再安排发布。

## 当前进度

已验证固件交接、蓝牙服务启动和无连接时的通道查询。尚未用真实耳机验证回连、音频输出、音量和断连行为。下一步先确认完整交互原型，再按下方清单验证耳机和音箱。

## 2026-12-29 · 无耳机真机验证

SNOWSKY DISC 主固件 273。通过与 Orbit 相同的 self / y / y 固件交接运行独立探针，使用本机 DISC SDK 木鱼示例的蓝牙启动及清理逻辑。未打开 Orbit，未扫描、配对、连接设备或播放音频。

| 阶段 | 观察 |
|---|---|
| 原厂待机 | hci0 为 DOWN，brcm_patchram_plus 在运行。bluetoothd 和 bluealsa 未运行。bluealsa-cli list-services 为空，list-pcms 返回 1，提示 org.bluealsa 不存在。 |
| 第三方接管 | /usr/project/fiio_init.sh 的 stop_fiio 会结束原厂蓝牙相关进程。探针启动前 bluetoothd、bluealsa、brcm_patchram_plus 均不在运行。不可依赖原厂实时链路跨应用保留。 |
| 临时启动服务 | 控制器 Powered 为 yes，Discovering 为 no。bluetoothctl paired-devices 返回 2 条记录，HCI 连接数为 0。BlueALSA v4.0.0 已注册 org.bluealsa，list-pcms 成功返回空列表。A2DP Source 声明支持 SBC、AAC、LDAC，未实际协商。 |
| 退出 | 原厂 mq_player 和固件加载进程恢复。hci0 短暂缺失，稍后恢复 DOWN。本机 PCM 关闭。探针已清理。 |

系统库 SYSCONFIG 的 BT_STATUS、DEVICE_OUTPUT、BT_CODEC 分别为 0、0、3，BT_SRC_VOLUME 和 BTSINK_VOLUME 均为 60，有线相关 VOLUME / MAX_VOL / MUTE 为 49 / 83 / 0，交接前后相同。没有验证枚举含义、上次使用的设备或音量单位。配对记录仅统计数量。

## 开发与验收

1. 先更新[完整原型](../prototype/prototype.html)，确认设备选择、重连、断连及音量交互后再开发原生功能。建议断连时先暂停，避免自动切换输出。
2. 区分服务不可用、已配对、已连接和已有可写的 A2DP 输出。先检查服务，再用 BlueZ 查询连接，用 bluealsa-cli list-pcms 和 info 匹配设备与输出方向，monitor 跟踪通道增删。查询失败不能当作空列表。不能仅凭配对顺序或配置字段推断当前设备。
3. 带耳机时先在原厂连接但不播放，记录交接前后连接和 PCM 状态。验证已配对设备免重新配对回连、暂停时通道是否保留、首次打开 PCM 时机、多设备选择、断连及退出后原厂恢复。分别验证冷启动和原厂蓝牙关闭时的行为。
4. 参考 DISC SDK 的 examples/wooden_fish/disc-demo.sh 和 audio_out.c。验证固件 libasound 与 pcm.bluealsa 的格式转换、实际协商编码、首音延迟和左右声道。低音量起测，核对耳机音量与系统静音、上限、有线音量的关系。仅释放应用启动的服务，覆盖 Wi-Fi 共存及异常退出。
