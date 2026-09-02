# 配置说明

复制并修改 `config.example.json`，启动时通过 `--config` 指定。

| 字段 | 默认值 | 说明 |
|---|---|---|
| `device_id` | `host-01` | 设备标识，建议每台主机唯一 |
| `max_sessions` | `6` | 发布的最大 session 数 |
| `poll_interval_s` | `2` | 文件兜底轮询周期 |
| `mqtt.host` | `broker.emqx.io` | EMQX 公共 Broker |
| `mqtt.port` | `1883` | 明文 MQTT 端口 |
| `mqtt.topic_prefix` | `vibeye/host-01` | 设备独立 topic 前缀 |
| `mqtt.qos` | `1` | 发布 QoS |
| `sources.codex_index` | `~/.codex/session_index.jsonl` | Codex session 索引 |
| `sources.codex_sessions_dir` | `~/.codex/archived_sessions` | Codex session 文件目录 |
| `sources.claude_sessions_glob` | `~/.claude/projects/*/*.jsonl` | Claude Code session 文件匹配式 |
| `sources.paseo_agents_glob` | `~/.paseo/agents/**/*.json` | Paseo agent 状态文件匹配式；自动支持 Codex、Pi、OpenCode 等 provider，来源显示为 `[CDX]`、`[PI]`、`[OC]` |
| `sources.hook_spool` | `~/.vibeye/events.jsonl` | Hook 事件 spool |
| `debug.host` | `127.0.0.1` | 调试页监听地址 |
| `debug.port` | `8765` | 调试页监听端口 |

公共 Broker 为匿名明文环境：必须修改 `device_id` 和 `topic_prefix`，不要发送源码、凭据或敏感提示词。生产环境使用自建 EMQX、TLS、用户名密码和 ACL。
