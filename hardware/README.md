# ESP32-C3 SuperMini + ST7789

PlatformIO 工程，当前只提交代码框架，未要求本机安装 PlatformIO 或完成编译。

## 使用

1. 复制 `include/config.h` 中的 Wi-Fi、`device_id`、MQTT topic。
2. 根据实际模块修改 `include/board_pins.h` 和 `platformio.ini` 的 TFT 引脚宏。
3. 在 `hardware/` 下执行 `pio run -t upload`。

默认 MQTT：`broker.emqx.io:1883`，订阅：

- `vibeye/host-01/availability`
- `vibeye/host-01/snapshot`

屏幕端只依赖 `snapshot` 和 `availability`，event 增量不参与状态恢复。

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
