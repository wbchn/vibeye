# TFT 240x320 显示协议建议

## 屏幕布局

竖屏 240×320，固定 6 行，每行约 42 px：

- 顶部 24 px：设备名、MQTT 在线状态、最后更新时间
- 每行 42 px：来源图标、状态颜色、session 标题截断、年龄
- 底部 44 px：统计 `工作 / 用户输入 / 授权 / 完成 / 失败`

推荐颜色：`working=蓝`、`waiting_user=黄`、`waiting_permission=红`、`completed=绿`、`failed=紫`、`idle=灰`。颜色只由 `status` 决定，不由文本猜测。

## 订阅策略

1. 订阅 `vibeye/agents/availability`，收到 `offline` 显示离线。
2. 订阅 retained `vibeye/agents/snapshot`，启动和重连立即恢复界面。
3. 可选订阅 `vibeye/agents/event`，用于状态变化时闪烁/蜂鸣；丢失增量不影响正确性。
4. 使用 QoS 1；快照 retained，event 不 retained。

## 状态优先级

屏幕告警排序建议：

`waiting_permission` > `waiting_user` > `failed` > `working` > `completed` > `idle`。

这样多个 session 并发时，最需要人处理的事项始终出现在顶部。上位机仍按更新时间提供最近 6 个 session，屏幕端负责排序和滚动。

## 版本兼容

`schema` 当前为 `1`。新增字段只追加，不改变既有字段含义；状态枚举新增时，屏幕端应降级显示为灰色 `unknown`。
