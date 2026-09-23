# ADR-0004：用 retained snapshot 恢复状态，用 event 提供瞬时提醒

- 状态：已采纳
- 记录日期：2026-09-19

## 背景

MQTT 消息可能重复、乱序或在设备离线期间丢失。任务列表必须在设备重启或重连后恢复，而 attention 提醒只应短暂出现；若把瞬时提醒持久化为状态，会造成过期覆盖层或复杂的冲突恢复逻辑。

## 决策

v2 `snapshot` 是唯一的 retained、可恢复状态源，以每个 host 单调递增的 `revision` 去重。`event` 不 retained，仅携带事件 ID、revision、会话 ID、状态和时间，用于约三秒的注意力覆盖层，不写入设备持久状态。设备忽略旧 snapshot，以及重复、旧 revision 的 event。

Host 与 device availability 使用独立 LWT；heartbeat 不 retained。设备在 45 秒未收到 heartbeat 时标记 host 为 stale。协议主版本由 `schema` 表示，未知主版本明确拒绝，不做 v1/v2 运行时兼容。

## 后果

- 设备重连只需获得最新 snapshot，就能恢复确定的列表状态。
- event 丢失只会漏掉一次短暂提醒，不会损坏最终显示；event 到达顺序不能取代 snapshot。
- 协议破坏性变更需要新的主版本与迁移步骤，主机和固件必须成对升级。

## 相关实现与文档

- [daemon.py](../../vibeye_agent/daemon.py)、[mqtt_out.py](../../vibeye_agent/mqtt_out.py)
- [protocol.cpp](../../hardware/src/protocol.cpp)
- [MQTT v2 显示协议](../../DISPLAY_PROTOCOL.md)、[v1 → v2 配置迁移](../CONFIGURATION.md#v1--v2)
