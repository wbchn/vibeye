# Vibeye Agent Monitor

面向 240x320 TFT 状态屏的本机上位机 MVP：采集 Codex、Claude Code 和 Paseo 管理的 agent 最近 6 个 session，归一化状态后通过 MQTT 发布。Paseo 数据源自动支持 Codex、Pi、OpenCode 等 provider。

## 状态模型

- `working`：模型正在处理、调用工具或执行命令
- `waiting_user`：等待用户输入
- `waiting_permission`：等待授权/确认
- `completed`：最近一次任务已完成
- `failed`：任务失败
- `idle`：session 存在但没有活跃任务
- `unknown`：无法判断

### MQTT

默认前缀 `vibeye/host-01`（实际以配置为准）：

- `vibeye/host-01/snapshot`：保留最新全量快照，屏幕只需订阅此主题
- `vibeye/host-01/event`：增量状态变化和 hook 事件
- `vibeye/host-01/availability`：`online` / `offline`，遗嘱消息

快照结构固定为：

```json
{"schema":1,"device_id":"host","generated_at":"...","sessions":[{"id":"...","source":"codex","status":"waiting_permission","title":"...","cwd":"...","updated_at":"...","detail":"...","metrics":{"usage":{"total_tokens":46138},"last_usage":{"total_tokens":15738},"ttft_ms":3256},"age_s":12,"token_count":46138,"ttft_ms":3256}]}
```

## 运行

```bash
python3 -m pip install -r requirements.txt
python3 -m vibeye_agent --config config.example.json
```

没有 MQTT broker 时可先运行 `--dry-run` 验证采集：

```bash
python3 -m vibeye_agent --config config.example.json --dry-run --once
```

服务同时轮询 session 文件和本地 hook spool，并通过 MQTT 发布状态。Hook 仅提供生命周期事件；Codex 的 token usage、TTFT 等指标从 session JSONL 读取。轮询 session 文件也是 hook 字段变化时的兜底机制。Codex hook 可通过 `python3 -m vibeye_agent hooks install` 安全安装。

安装 Codex/Claude Code hook：

```bash
./install_hooks.sh
```

如果检测到 Paseo，脚本也会启用其 `daemon.enableTerminalAgentHooks` 原生开关。

> 示例配置默认使用 EMQX 公共 Broker：`broker.emqx.io:1883`，匿名明文连接。请修改 `device_id` 和 `mqtt.topic_prefix`，避免与其他设备 topic 冲突；不要在公共 Broker 上传输敏感内容。生产环境应切换到自建 Broker，并启用 TLS、认证和 ACL。

## 调试页

服务启动后默认监听 `http://127.0.0.1:8765/`：

- 实时显示最近 6 个 session、归一化状态、年龄、累计 token 数和最近一次请求 TTFT
- 展示状态统计、最近 hook 事件和原始 snapshot
- 前端每 2 秒请求 `/api/state`，不依赖额外前端构建工具
- `/healthz` 可用于 launchd/systemd 健康检查

可在配置中关闭或修改监听地址：

```json
"debug": {"enabled": true, "host": "127.0.0.1", "port": 8765}
```

## 硬件端

ESP32-C3 SuperMini + ST7789 的 PlatformIO 工程位于 [hardware](/Users/wbchn/vibeye/hardware)，当前为 320×240 横屏显示，支持隔行背景、等待状态单行慢闪和右侧按键图标栏。硬件端默认订阅 retained `snapshot`，具体接线和引脚见 [hardware/README.md](/Users/wbchn/vibeye/hardware/README.md)。

## 文档

- [系统架构](docs/ARCHITECTURE.md)
- [配置说明](docs/CONFIGURATION.md)
- [运维与排障](docs/OPERATIONS.md)
- [TFT 显示协议](DISPLAY_PROTOCOL.md)
- [Hook 接入](hooks.md)
- [硬件说明](hardware/README.md)
