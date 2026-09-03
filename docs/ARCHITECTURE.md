# 系统架构

## 数据流

```text
Codex hooks --------┐
Claude Code hooks --┼--> ~/.vibeye/events.jsonl --> Monitor --> MQTT
Codex session files-┘                         └--> Debug API/Web
Claude session files--------------------------┘
                                                   |
                                                   v
                                      ESP32-C3 + ST7789 TFT
```

## 组件职责

| 组件 | 文件 | 职责 |
|---|---|---|
| Hook adapter | `scripts/agent_hook.py` | 从 stdin 接收 hook JSON，快速追加到 spool |
| 文件采集器 | `vibeye_agent/sources.py` | 读取 Codex/Claude session 文件、提取 Codex token usage/TTFT，并保留最近 6 条 |
| 状态归一化 | `vibeye_agent/normalize.py` | 将工具事件映射为固定状态枚举 |
| 监控器 | `vibeye_agent/daemon.py` | 合并轮询数据与 hook 增量，生成 snapshot |
| MQTT 发布器 | `vibeye_agent/mqtt_out.py` | 发布 retained snapshot、event 和 LWT |
| 调试服务 | `vibeye_agent/web.py` | 提供网页、状态 API 和健康检查 |
| 硬件端 | `hardware/src/main.cpp` | 订阅 MQTT 并渲染 TFT |

## 一致性策略

- `snapshot` 是最终状态来源，使用 retained 发布。
- `event` 只用于实时提示、闪烁或蜂鸣，不用于恢复状态。
- Hook 事件先落盘，Broker 故障不会阻塞 CLI。
- 文件轮询是 hook 缺失或版本字段变化时的兜底。
- session 以 `id` 去重，按 `updated_at` 倒序保留 6 条。
- Codex hook 输入不含 token usage/TTFT；`event_msg.token_count` 和 `event_msg.task_complete` 中的可选字段会映射到 `session.metrics`。
