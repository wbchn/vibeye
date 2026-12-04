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
    "metrics": {"tokens": 12000, "context_pct": 41, "ttft_ms": 250}
  }],
  "usage": {"codex": {
    "state": "unavailable",
    "daily": {"date": "2026-09-17", "tokens": 34567}
  }}
}
```

状态枚举：`working`、`waiting_user`、`waiting_permission`、`completed`、`failed`、`idle`、`unknown`。`stale` 独立于状态。

## Event 与顺序

event 含 `event_id`、`revision`、`session_id`、`status`、`occurred_at`。event 只触发约 3 秒覆盖提醒，不写入持久状态；重复或旧 revision 被忽略，最终显示总是由 snapshot 决定。

## 多屏显示模型

设备从同一份 snapshot 派生五个主页面，不为不同页面建立额外 MQTT topic：

1. 总览：最高优先级 session、状态计数、Host stale，以及 5 小时额度或本地今日 token 摘要。
2. 六任务：严格按 snapshot 顺序显示最多六项，保留上位机的注意力优先级，并在可用时显示任务 token 与最近一次已记录请求的 TTFT。
3. 用量：顶部显示主机本地今日 token，底部显示 `usage.codex` 的 5 小时/7 天窗口；`unavailable` 显示 N/A，不伪造为 0%。
4. 桌宠：绑定第一项 session；离线或 stale 优先于业务状态。
5. 设备诊断：revision、缓存来源、连接状态、session 数和内存信息。

任务详情是列表或总览的子页。attention event 在任意主页面上方形成短暂覆盖层，覆盖结束后回到原页面，状态仍以 snapshot 为准。

## 隐私和尺寸

- `display_title` 最多 48 个 Unicode code point，`project` 最多 24 个。
- session ID 是 host 范围内的不可逆摘要。
- activity 来自固定允许列表，不包含原始工具参数。
- `metrics.ttft_ms` 是可选的最近一次已记录请求首 token 返回时长；来源未提供、值非法或尚未完成记录时省略。
- `usage.codex.daily` 是可选的主机本地自然日聚合；缺少可靠 token 事件时省略，不伪造为 0。
- 不传输绝对路径、完整提示词、Broker/Codex 凭据。
- 超限时先移除 metrics，再缩短标题，最后减少 session；绝不发送截断 JSON。
