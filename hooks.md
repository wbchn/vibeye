# Hook 接入

`agent_hook.py` 不直接连接 MQTT，只负责快速落盘；这样 hook 不会因为 broker 短暂不可用而阻塞 Codex/Claude Code。服务进程负责顺序读取 spool、去重和发布。

## Codex

在 `~/.codex/hooks.json` 的相应事件中增加命令（保留已有 hook）：

```json
{
  "type": "command",
  "command": "VIBEYE_SOURCE=codex VIBEYE_SPOOL=$HOME/.vibeye/events.jsonl /Users/wbchn/vibeye/scripts/agent_hook.py codex"
}
```

建议挂载：`UserPromptSubmit`、`PreToolUse`、`PostToolUse`、`PermissionRequest`、`Stop`。

## Claude Code

在 `~/.claude/settings.json` 的相应事件中增加同样的命令，将参数改为 `claude`。建议挂载：`UserPromptSubmit`、`Notification`、`Stop`、`StopFailure`、`SessionEnd`。

不同版本 hook 输入字段可能变化，因此归一化器同时检查 `status/type/event/detail/message/notification_type`，未知字段会落到 `unknown`，不会导致服务退出。

## 生产建议

- spool 使用 `0600` 权限，并通过 systemd/launchd 守护服务。
- MQTT 认证、TLS、`client_id` 和 LWT 应放入配置文件之外的权限受控配置。
- hook 事件只发布增量；屏幕断线重连后从 retained `snapshot` 恢复。
- 屏幕端按 `status` 做颜色/图标映射，不解析 `detail` 文本。
