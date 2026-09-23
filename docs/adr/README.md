# 架构决策记录（ADR）

本目录记录 Vibeye 中影响系统边界、兼容性、安全性或长期维护方式的架构决策。ADR 是决策的简明索引，不替代协议、配置和运维手册：实现细节应继续以相应规范为准。

现有 ADR 为回溯整理：记录日期表示本文档被整理的日期，并不代表功能首次实现的日期。

| ADR | 状态 | 决策摘要 |
|---|---|---|
| [0001](0001-private-mqtt-transport.md) | 已采纳 | 以私有 MQTT 作为唯一运行时数据链路 |
| [0002](0002-versioned-adapters-and-observation-merge.md) | 已采纳 | 用版本化适配器和字段级合并隔离上游状态格式 |
| [0003](0003-privacy-projected-device-contract.md) | 已采纳 | 只向设备发布有界、脱敏的显示 DTO |
| [0004](0004-snapshot-event-mqtt-contract.md) | 已采纳 | 用 retained snapshot 恢复状态，用 event 提供瞬时提醒 |
| [0005](0005-firmware-unified-dto-and-offline-cache.md) | 已采纳 | 固件只消费统一 DTO，并保留可校验的离线快照 |
| [0006](0006-local-credentials-and-explicit-unknowns.md) | 已采纳 | 凭据留在本地，无法可靠获取的数据明确标为 unavailable |

## 约定

- 新 ADR 使用四位递增编号和英文短文件名，例如 `0007-example-decision.md`。
- 状态使用“提议”“已采纳”“已弃用”或“已取代”；若取代其他 ADR，应在两份文档中互相链接。
- 每篇 ADR 至少说明背景、决策、后果和相关实现/文档。协议字段、操作步骤和可调参数不在 ADR 中重复维护。

相关规范见[架构](../ARCHITECTURE.md)、[MQTT v2 显示协议](../../DISPLAY_PROTOCOL.md)、[配置](../CONFIGURATION.md)和[运维](../OPERATIONS.md)。
