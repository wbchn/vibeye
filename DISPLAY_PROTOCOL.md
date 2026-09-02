# TFT 显示协议

## 屏幕形态

硬件屏幕为 **320×240 横屏 ST7789**。右侧预留约 36 px 的按键图标栏，主内容区宽度约 284 px。

```text
┌────────────────────────────────┬─────┐
│ VIBEYE       MQTT ●            │  ▲  │
│────────────────────────────────│  ●  │
│ ● AUTH  session title      12s │  ▼  │
│ ● USER  session title      35s │     │
│ ● RUN   session title      48s │     │
│ ● DONE  session title       2m │     │
│ ● FAIL  session title       4m │     │
│ ● IDLE  session title       8m │     │
│────────────────────────────────│     │
│ S 6/6       MQTT online        │     │
└────────────────────────────────┴─────┘
```

- 顶部约 27 px：设备名、MQTT 状态、快照年龄。
- 中部 6 行，每行约 28 px：状态、标题、来源、年龄。
- 底部显示 session 数量和 MQTT 状态。
- 右侧按键栏仅显示图形：上、确认、下，不参与 session 内容刷新。

## 颜色与状态

颜色只由 `status` 决定，不由文本猜测：

| 状态 | 状态色 | 显示策略 |
|---|---|---|
| `working` | 蓝/青 | 稳定显示 |
| `waiting_user` | 黄 | 黑色与暗黄棕色慢闪 |
| `waiting_permission` | 红 | 黑色与暗红棕色慢闪，优先级最高 |
| `completed` | 绿 | 稳定显示 |
| `failed` | 紫 | 稳定显示；可由 event 触发短暂提醒 |
| `idle` | 灰 | 稳定显示 |
| `unknown` | 深灰 | 降级显示 |

等待状态采用**单行局部刷新**，半周期约 800 ms，完整周期约 1.6 s。只刷新对应 session 行，不进行整屏闪烁。

列表使用黑色和深蓝灰色隔行背景。等待状态闪烁时，使用低亮度黄棕/红棕背景，确保白色标题仍有足够对比度。

## 刷新策略

1. 收到 retained `snapshot` 后更新内存模型，整屏重绘一次。
2. session age 每秒更新，仅重绘 session 行和顶部快照年龄。
3. 等待状态每 800 ms 切换一次背景，仅重绘等待状态所在行。
4. MQTT callback 只更新模型并设置刷新标志，实际绘制在主循环执行。
5. 右侧按键图标栏只在初始化或布局变化时重绘。

## 订阅策略

1. 订阅 `vibeye/host-01/availability`，收到 `offline` 显示离线。
2. 订阅 retained `vibeye/host-01/snapshot`，启动和重连立即恢复界面。
3. 订阅 `vibeye/host-01/event`，用于状态变化时触发短暂提醒；event 丢失不影响状态恢复。
4. 使用 QoS 1；快照 retained，event 不 retained。

## 按键图标约定

右侧从上到下固定为：

```text
▲  上一项/向上滚动
●  确认/进入详情
▼  下一项/向下滚动
```

当前版本只实现图标栏显示，实际 GPIO 按键引脚应在 `board_pins.h` 中按实物接线补充。涉及授权的确认动作应使用二次确认或长按，避免误授权。

## 状态优先级

屏幕告警排序建议：

`waiting_permission` > `waiting_user` > `failed` > `working` > `completed` > `idle`。

上位机仍按更新时间保留最近 6 个 session，屏幕端按状态优先级排序显示。

## 版本兼容

`schema` 当前为 `1`。新增字段只追加，不改变既有字段含义；状态枚举新增时，屏幕端应降级显示为灰色 `unknown`。
