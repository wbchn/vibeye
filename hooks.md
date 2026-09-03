# Hook 接入

`agent_hook.py` 只负责快速、安全地追加本地 JSONL spool；服务进程保持原有的轮询、状态归一化与 MQTT 发布流程。Hook 不直接连接 MQTT，因此 broker 短暂不可用不会阻塞 Codex。

## Codex（推荐）

使用内置安装器。它会在 `~/.codex/hooks.json` 中**保留现有 hook**（例如 Paseo），为以下事件追加 Vibeye hook：`UserPromptSubmit`、`PreToolUse`、`PostToolUse`、`PermissionRequest`、`Stop`。

```bash
cd /Users/wbchn/vibeye
python3 -m vibeye_agent hooks install
python3 -m vibeye_agent hooks status
```

安装器具有以下特性：

- 以 marker 幂等识别 Vibeye hook，不会重复追加；
- 修改前自动创建同目录备份 `hooks.json.vibeye.<UTC 时间>.bak`；
- 原子写入配置，保留原文件权限；
- `status` 输出 JSON，包含已安装事件及 spool 状态。

移除 Vibeye hook（不影响 Paseo 或其他 hook）：

```bash
python3 -m vibeye_agent hooks uninstall
```

指定测试配置与 spool 路径：

```bash
python3 -m vibeye_agent hooks install \
  --hooks-path /tmp/codex-hooks.json \
  --spool-path /tmp/vibeye-events.jsonl
```

## 手动接入

若不能使用安装器，在每个事件的 `hooks` 数组中追加下列对象，不要覆盖已有 hook：

```json
{
  "type": "command",
  "command": "VIBEYE_SOURCE=codex VIBEYE_SPOOL=\"$HOME/.vibeye/events.jsonl\" \"/Users/wbchn/vibeye/scripts/agent_hook.py\" codex # vibeye-codex-hook",
  "timeout": 2
}
```

## 验证与排障

```bash
python3 -m vibeye_agent hooks status
printf '%s\n' '{"session_id":"demo","type":"PermissionRequest"}' \
  | VIBEYE_SOURCE=codex ./scripts/agent_hook.py codex
tail -1 ~/.vibeye/events.jsonl
```

若 spool 不增长，优先检查 `python3 -m vibeye_agent hooks status` 的 `installed_events` 是否为全部五个事件。Hook 进程不需要 MQTT 网络权限。

## Claude Code

Claude Code 可使用同一个 `agent_hook.py`，参数改为 `claude`。不同版本的 hook 输入字段可能变化；归一化器会检查 `status/type/event/detail/message/notification_type`，未知字段会落为 `unknown`，不会导致服务退出。
