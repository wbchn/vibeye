# ESP32-C3 + ST7789 固件

目标屏幕为 ST7789 320×240 横屏，板型默认为 ESP32-C3 SuperMini。运行时只使用 Wi-Fi/MQTT，不使用 BLE 或 USB 数据。

## 首次配置

1. 烧录后连接设备创建的 `Vibeye-xxxxxx` AP。
2. captive portal 中填写 Wi-Fi、私有 Broker 地址/端口、TLS、MQTT 用户名密码、订阅的 `host_id`、设备名和时区。
3. 保存后设备重启。密码保存在 NVS，不在页面或串口回显。

正常运行时可在 Device 页选择“配网”再次启动同一个 AP。设备会保留已有配置供修改，并在屏幕显示 AP 名和 `http://192.168.4.1`；进入 Portal 时当前 Wi-Fi/MQTT 会暂时断开，保存后重启并应用新配置。

示例不提供公共匿名 Broker。建议为每台 Host 与每台设备创建独立 ACL 凭据。若不启用 TLS，只应在可信局域网使用。启用 TLS 时需把 Broker CA 填入 `include/config.h` 的 `VIBEYE_MQTT_CA_CERT`；CA 缺失时固件拒绝连接。

## 页面与按键

- 单独长按上/下约 0.8 秒：在总览、六任务、用量、桌宠、设备诊断五个主页面间切换。
- 六任务页短按上/下：移动任务选择。
- 总览或六任务页确认短按：进入详情；详情确认短按返回来源页面。
- 确认长按 1.5 秒：列表与桌宠切换。
- 桌宠页确认短按：进入设备页；设备页短按上/下选择“配网”“亮度”或“重启”，确认短按执行。
- 亮度调节中上键增加、下键减少，每次步长为 10，范围为 20–255；长按上/下也按对应方向调节，不切换页面。实时预览，确认短按保存到 NVS，确认长按取消并恢复原值。
- 上+下长按 8 秒：进入清除网络配置确认页；确认键执行，上/下取消。

| 页面 | 主要信息 | 参考侧重 |
|---|---|---|
| 总览 | 最高优先级任务、六列状态表、5 小时额度或今日 token | AgentDeck 状态面板、AgentMeter stale |
| 六任务 | 最多六个任务、状态、标题、provider、activity、token、TTFT | ESP32 Codex Notifications |
| 任务详情 | 标题、项目、活动、token、context、TTFT、观察时间 | AgentDeck 状态/控制分离，只读 |
| 用量 | 顶部今日 token 汇总；底部可选 5 小时和 7 天额度及重置时间 | AgentMeter 有界指标 |
| 桌宠 | 工作、呼唤、授权警示、庆祝、失败、离线睡眠 | Pixel Agents 状态机 |
| 设备诊断 | 已保存 Wi-Fi、host_id、连接状态、revision、session 数、free heap，以及配网/亮度/重启操作 | AgentMeter stale/error |

底部五个圆点表示主页面位置。协议错误页和配网重置确认页是保护性覆盖层，不参与页面轮播。

屏幕采用黑底高对比配色：正文白色，辅助信息浅蓝或浅灰，状态用亮青、浅绿、黄色、浅橙和浅红区分。总览卡片使用固定深色底和状态色边框；六列状态统计数字使用三倍像素字号，笔画同步加厚，并向下扩展统计区，保持下方用量和项目数据位置不变。

桌宠自动绑定上位机排序后的第一项：工作、呼唤、授权警示、庆祝/休息、失败或断线睡眠。event 只触发短暂覆盖；snapshot 始终是最终状态。

最后有效 snapshot 以 CRC 保存到 LittleFS。断电重启时先显示缓存，再连接网络；45 秒无 host heartbeat 后显示 stale/offline。页眉会分别提示 `WIFI DOWN`、`MQTT DOWN` 和 `HOST STALE`，便于区分故障层级。Wi-Fi 和 MQTT 使用非阻塞指数退避；设备页的“配网”按钮会断开当前连接并进入 AP captive portal，不会先清除已有配置。

Portal 还可设置背光亮度和自动休眠分钟数（`0` 为关闭）；按键或 attention 事件会唤醒屏幕。

## OTA

Portal 可选配置 OTA manifest URL。设备每 6 小时检查一次，只接受更高的语义版本和目标 `esp32-c3-supermini`，流式下载时校验 SHA-256；目标、大小或摘要不匹配会中止写入并保留当前固件。manifest 格式：

```json
{"version":"2.0.1","target":"esp32-c3-supermini","size":987654,"sha256":"64位十六进制摘要","url":"https://broker-lan/firmware.bin"}
```

HTTPS 使用与 MQTT 相同的打包 CA；没有 CA 时拒绝 HTTPS。分区表必须支持双 OTA slot，空间不足时更新会安全失败。

生成 manifest：

```bash
python3 ../scripts/make_firmware_manifest.py .pio/build/esp32-c3-supermini/firmware.bin \
  --version 2.0.1 --url firmware.bin --output .pio/build/esp32-c3-supermini/manifest.json
```

## 构建

```bash
pio run
pio run -t upload
pio device monitor
```

## 默认接线

| ST7789 | ESP32-C3 | 说明 |
|---|---:|---|
| VCC | 3V3 | 禁止 5V 逻辑直连 |
| GND | GND | 共地 |
| SCL/SCK | GPIO4 | SPI clock |
| SDA/MOSI | GPIO3 | SPI data |
| CS | GPIO7 | 片选 |
| DC | GPIO6 | 数据/命令 |
| RES/RST | GPIO10 | 复位 |
| BL/LED | GPIO5 | 背光 |
| UP / OK / DOWN | GPIO9 / 1 / 2 | `INPUT_PULLUP`，按下接地 |

以上是默认 `esp32-c3-supermini`（v2）环境。`esp32-c3-supermini-v1` 使用旧版屏幕接线（例如 MOSI=GPIO8、BL=GPIO9），按键 UP 回落到 `board_pins.h` 的 GPIO0 默认值；不同批次板卡可能不同，首次上电前核对实物、`platformio.ini` 和对应的 `include/tft_build_config_*.h`。
