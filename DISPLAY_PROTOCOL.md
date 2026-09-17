# Vibeye MQTT 显示协议 v2

## Topics

```text
vibeye/v2/hosts/{host_id}/availability      retained QoS 1
vibeye/v2/hosts/{host_id}/heartbeat         non-retained QoS 0
vibeye/v2/hosts/{host_id}/snapshot          retained QoS 1
vibeye/v2/hosts/{host_id}/event             non-retained QoS 1
vibeye/v2/devices/{device_id}/availability  retained QoS 1
vibeye/v2/devices/{device_id}/telemetry     non-retained QoS 0
```

所有 JSON 消息含 `schema: 2`。设备拒绝未知主版本。Host 与设备分别拥有 LWT；设备在 45 秒没有 heartbeat 后标记 host stale。

## Snapshot

retained snapshot 是唯一恢复源，最大 8192 bytes。revision 对同一 host 单调递增；设备忽略不大于已应用 revision 的快照。

```json
{
  "schema": 2,
  "revision": 123,
  "host_id": "work-mac",
  "generated_at": "2026-09-17T10:00:00Z",
  "sessions": [{
    "id": "40f1d243a6bf64ea9190",
    "provider": "codex",
    "status": "waiting_user",
    "attention": true,
    "stale": false,
    "display_title": "重构状态采集",
    "project": "vibeye",
    "activity": "waiting for input",
    "observed_at": "2026-09-17T09:59:58Z",
    "metrics": {"tokens": 12000, "context_pct": 41}
  }],
  "usage": {"codex": {"state": "unavailable"}}
}
```

状态枚举：`working`、`waiting_user`、`waiting_permission`、`completed`、`failed`、`idle`、`unknown`。`stale` 独立于状态。

## Event 与顺序

event 含 `event_id`、`revision`、`session_id`、`status`、`occurred_at`。event 只触发约 3 秒覆盖提醒，不写入持久状态；重复或旧 revision 被忽略，最终显示总是由 snapshot 决定。

## 隐私和尺寸

- `display_title` 最多 48 个 Unicode code point，`project` 最多 24 个。
- session ID 是 host 范围内的不可逆摘要。
- activity 来自固定允许列表，不包含原始工具参数。
- 不传输绝对路径、完整提示词、Broker/Codex 凭据。
- 超限时先移除 metrics，再缩短标题，最后减少 session；绝不发送截断 JSON。
