# Vibeye v2 架构

关键架构取舍及其后果见[架构决策记录（ADR）](adr/README.md)；本文描述当前系统边界和组件职责。

Vibeye 的运行数据链路只有 **Wi-Fi + 用户已有的私有 MQTT Broker**。USB 仅供电、烧录和串口诊断；不使用 BLE，也不在项目内安装 Broker。

```text
CodexAdapter ─┐
ClaudeAdapter ├→ ObservationStore → StateReducer → PrivacyProjector
PaseoAdapter ─┘                                      ├→ Debug API
                                                     └→ MQTT v2
                                                            ↓
Provisioning → NetworkManager → MqttTransport → DeviceStore
                                                ↓
                                InputController → ViewModel/UI
```

## 上位机边界

- `adapters.py`：Codex、Claude、Paseo 和 Hook 的版本隔离。JSONL 采用增量游标，识别 inode 替换、文件截断和坏行。
- `store.py`：按字段时间戳合并观察；同一时间 Hook 高于 rollout，rollout 高于索引。
- `privacy.py`：生成 MQTT DTO。session ID 使用 host 范围内的 SHA-256 摘要，路径只保留 basename，activity 只来自允许列表。
- `daemon.py`：24 小时保留、告警优先排序、前六条、revision、event 和 heartbeat。
- `usage.py`：额度来源的可插拔边界，并增量聚合主机本地自然日的 Codex token。没有可靠来源时明确返回 `unavailable`，不读取或转发 Codex 凭据。
- `web.py`：调试 API 使用完整本地状态，默认只监听 `127.0.0.1`。

`snapshot` 是唯一可恢复状态源；`event` 只产生短暂覆盖提醒。`stale` 是数据可信度，不是业务状态。

## 固件边界

- `provisioning.cpp`：首次启动或 Device 页按需进入 AP/captive portal，NVS 保存配置和亮度，页面不回显密码。
- `network_manager.cpp`：非阻塞 Wi-Fi 指数退避。
- `mqtt_transport.cpp`：v2 topic、独立设备 LWT、telemetry、host heartbeat。
- `protocol.cpp`：schema/revision 校验、乱序过滤和 UTF-8 安全裁剪。
- `device_store.cpp`：LittleFS CRC 缓存和临时文件原子替换。
- `input_controller.cpp`：防抖、短按、1.5 秒长按和 8 秒组合键。
- `ui.cpp`：总览、六任务、用量、桌宠、设备诊断、任务详情，以及 attention/故障覆盖层。

固件只解析统一 v2 DTO，不解析 provider 原始事件。
