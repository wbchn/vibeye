# Hook 接入

`agent_hook.py` 只负责快速、安全地追加本地 JSONL spool；服务进程保持原有的轮询、状态归一化与 MQTT 发布流程。Hook 不直接连接 MQTT，因此 broker 短暂不可用不会阻塞 Codex。

## Codex（推荐）

使用内置安装器。它会在 `~/.codex/hooks.json` 的标准 `hooks` 对象中**保留现有 hook**（例如 Paseo），为 Codex 当前支持的生命周期事件追加 Vibeye hook。

新版 Codex 会在首次运行前要求审核非托管 hook。安装后在 Codex 中执行 `/hooks`，找到 Vibeye 命令并选择 Review/Trust；未信任时 Codex 会跳过 hook，spool 不会增长。

```bash
cd /Users/wbchn/iot/vibeye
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
  "command": "VIBEYE_SOURCE=codex VIBEYE_SPOOL=\"$HOME/.vibeye/events.jsonl\" \"/Users/wbchn/iot/vibeye/scripts/agent_hook.py\" codex # vibeye-codex-hook",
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

若 spool 不增长，先检查 `python3 -m vibeye_agent hooks status` 的 `installed_events`，再在 Codex 中执行 `/hooks` 确认 Vibeye hook 已信任。Hook 进程不需要 MQTT 网络权限。

## Claude Code

在 `~/.claude/settings.json` 的相应事件中增加同样的命令，将参数改为 `claude`。建议挂载：`UserPromptSubmit`、`Notification`、`Stop`、`StopFailure`、`SessionEnd`。

不同版本 hook 输入字段可能变化，因此归一化器同时检查 `status/type/event/detail/message/notification_type`，未知字段会落到 `unknown`，不会导致服务退出。

## 一键安装

在仓库目录执行：

```bash
./install_hooks.sh
```

脚本会将适配器安装到 `~/.vibeye/scripts/agent_hook.py`，创建权限为 `0600` 的事件 spool，并在检测到 `~/.codex` 或 `~/.claude` 时幂等合并配置。已有配置会先生成带时间戳的 `.bak` 备份；重复执行不会添加重复命令。

## OpenCode 和 Pi

目前 OpenCode 和 Pi 没有与 Codex/Claude Code 相同的稳定、声明式全局 hook 配置文件可供本适配器直接安装。两者通常通过插件/扩展 API 接收生命周期事件：需要实时 hook 时应编写对应插件/扩展，将事件 JSON 通过 stdin 或直接追加到 `~/.vibeye/events.jsonl`；Paseo agent 状态仍可由 Vibeye 的文件采集器自动读取。安装脚本因此不会修改 OpenCode 或 Pi 的配置。

## Paseo

Paseo 提供 `~/.paseo/config.json` 中的 `daemon.enableTerminalAgentHooks` 开关。安装脚本检测到该配置时会将其设为 `true`，并在修改前生成备份。该开关启用的是 Paseo 原生 terminal-agent 生命周期事件，不会向 Paseo 注册额外外部命令；Vibeye 仍通过 Paseo agent 状态文件采集事件。

## 生产建议

- spool 使用 `0600` 权限，并通过 systemd/launchd 守护服务。
- MQTT 认证、TLS、`client_id` 和 LWT 应放入配置文件之外的权限受控配置。
- hook 事件只发布增量；屏幕断线重连后从 retained `snapshot` 恢复。
- 屏幕端按 `status` 做颜色/图标映射，不解析 `detail` 文本。
