# Vibeye 状态屏＋桌宠

Vibeye 是面向 Codex 多任务工作的只读 IoT 状态终端。上位机从 Hook 和本地 rollout JSONL 推导状态，经隐私投影发布到用户已有的私有 MQTT Broker；ESP32-C3 + ST7789 通过 Wi-Fi 显示最近六个任务、详情、attention 提醒和桌宠状态。

运行时不使用 BLE 或 USB 数据链路。USB 仅用于供电、烧录和串口诊断。项目不安装 Broker，也不把 Codex、Wi-Fi 或 MQTT 凭据传给设备之外的目标。

## 功能

- Codex Hook、活跃/归档 rollout 和 session 索引的版本化 Adapter
- 字段级时间合并；同时间 Hook 状态优先
- JSONL 增量读取、截断/轮转恢复和坏行诊断
- 24 小时内按注意力优先排序并发布最多六个 session
- MQTT v2：独立 Host/Device LWT、15 秒 heartbeat、retained snapshot、revision/event 去重
- 8 KiB 有界、脱敏 payload；不发布绝对路径、工具参数或完整提示词
- 本地诊断页和 API，查看会话、近期 Hook 事件与 MQTT 发布内容
- 固件 captive portal、NVS、非阻塞重连、LittleFS CRC 缓存
- 总览、六任务、用量、桌宠、设备诊断、任务详情多屏 UI；任务行可显示 token 与 TTFT
- 今日 token 汇总、可选 5 小时/7 天 quota，以及按键导航、运行态重新配网、亮度调节和二次确认配置清除

规范状态为 `working`、`waiting_user`、`waiting_permission`、`completed`、`failed`、`idle`、`unknown`。`stale` 是独立可信度标志。

## 上位机快速开始

```bash
python3 -m pip install -r requirements.txt
cp config.example.json config.json
# 编辑 config.json，使用局域网私有 Broker、TLS、认证和 ACL
python3 -m vibeye_agent hooks install
python3 -m vibeye_agent --config config.json
```

不连接 Broker 的一次性检查：

```bash
python3 -m vibeye_agent --config config.json --dry-run --once
```

调试接口默认仅监听本机：

- `http://127.0.0.1:8765/healthz`
- `http://127.0.0.1:8765/api/v2/state`
- `http://127.0.0.1:8765/api/v2/diagnostics`

Codex token/context/TTFT 指标在 rollout 提供时发布，今日 token 按上位机本地自然日增量汇总。5 小时/7 天额度只能通过可插拔 `CodexUsageProvider` 接入；默认如实返回 `unavailable`，不抓取凭据或调用未确认稳定的内部接口。

## 构建固件

```bash
cd hardware
pio run
pio run -t upload
```

首次启动会创建 `Vibeye-xxxxxx` AP。配置 Wi-Fi、Broker、TLS、独立设备凭据和与上位机一致的 `host_id`。正常运行时也可在 Device 页选择“配网”重新进入 Portal，或直接调节并保存背光亮度。详见 [硬件说明](hardware/README.md)。

## 文档

- [架构决策记录（ADR）](docs/adr/README.md)
- [架构](docs/ARCHITECTURE.md)
- [配置和 v1→v2 迁移](docs/CONFIGURATION.md)
- [运维](docs/OPERATIONS.md)
- [GitHub Actions 在线编译固件](docs/GITHUB_ACTIONS.md)
- [MQTT v2 协议](DISPLAY_PROTOCOL.md)
- [Hook 接入](hooks.md)
