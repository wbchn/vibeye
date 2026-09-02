# ESP32-C3 SuperMini + ST7789

PlatformIO 工程，使用 TFT_eSPI 渲染 320×240 横屏界面，不依赖 LVGL。

## 显示布局

- 屏幕：320×240 横屏。
- 主内容区：约 284 px 宽，显示最多 6 条 session。
- 右侧：约 36 px 按键图标栏，从上到下为 `▲ / 确认 / ▼`。
- `waiting_user`、`waiting_permission` 只对对应行进行黑色/暗色慢闪。
- session 列表使用隔行背景，数据变化时整屏重绘，age 和闪烁使用局部刷新。

当前版本只显示按键用途图标，尚未绑定具体 GPIO。待确认实际接线后，再在 `include/board_pins.h` 中配置按键引脚和按键逻辑。

## 使用

1. 复制 `include/config.h` 中的 Wi-Fi、MQTT 配置。
2. 根据实际模块修改 `include/board_pins.h` 和 `platformio.ini` 的 TFT 引脚宏。
3. 确认屏幕接线后，在 `hardware/` 下执行 `pio run -t upload`。

默认 MQTT：`broker.emqx.io:1883`，订阅：

- `vibeye/host-01/availability`
- `vibeye/host-01/snapshot`
- `vibeye/host-01/event`

屏幕端以 retained `snapshot` 作为最终状态来源，`event` 只用于触发一次性提醒，不参与状态恢复。

## 默认接线模板

| ST7789 | ESP32-C3 | 说明 |
|---|---:|---|
| VCC | 3V3 | 禁止 5V 逻辑直连 |
| GND | GND | 共地 |
| SCL/SCK | GPIO4 | SPI clock |
| SDA/MOSI | GPIO6 | SPI data |
| CS | GPIO7 | 片选 |
| DC | GPIO2 | 数据/命令 |
| RES/RST | GPIO3 | 复位 |
| BL/LED | GPIO10 | 背光，可改为常亮 |

不同 ESP32-C3 SuperMini 和 ST7789 模块的引脚标注可能不同，以上是代码默认模板，首次上电前必须核对实物。
