# ADR-0003：只向设备发布有界、脱敏的显示 DTO

- 状态：已采纳
- 记录日期：2026-09-19

## 背景

主机收集的原始会话数据可能包含绝对路径、提示词、工具参数、会话标识或凭据痕迹。显示设备只需要有限的状态、标题、项目名和指标；完整本地状态可仅供受限的调试接口使用。ESP32 的内存和 MQTT 缓冲区也要求消息有明确上限。

## 决策

在发布 MQTT 前由 `PrivacyProjector` 生成统一 v2 显示 DTO。session ID 以 host 范围的不可逆摘要表示；项目路径只取 basename；activity 来自状态允许列表；标题、项目和 provider 均按 Unicode code point 限长。绝对路径、完整提示词、工具参数和凭据不进入 MQTT payload。

snapshot 默认硬上限为 8192 bytes。超限时按固定顺序移除 metrics、缩短标题、移除低优先字段并减少 session；绝不发送截断 JSON。完整本地状态与实际 MQTT 投影在调试 API 中分开呈现。

## 后果

- 设备协议稳定且数据暴露面显著缩小，但无法显示原始 Provider 的任意细节。
- 新增展示字段必须先评估隐私分类、上限和降级顺序，再加入 DTO。
- 排障时应分别查看本地调试状态与 MQTT 投影，不能将前者当作设备实际收到的内容。

## 相关实现与文档

- [privacy.py](../../vibeye_agent/privacy.py)、[web.py](../../vibeye_agent/web.py)
- [MQTT v2 显示协议](../../DISPLAY_PROTOCOL.md#隐私和尺寸)、[运维](../OPERATIONS.md)
