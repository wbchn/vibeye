# ADR-0005：固件只消费统一 DTO，并保留可校验的离线快照

- 状态：已采纳
- 记录日期：2026-09-19

## 背景

设备在 Wi-Fi 抖动、Broker 重启或断电后仍应显示最后一个可信状态。若固件解析 Provider 原始事件，设备需要追随所有上游格式变化，且离线恢复将依赖难以重放的事件流。

## 决策

固件只解析 MQTT v2 统一 DTO，不解析 Codex、Claude、Paseo 或 Hook 原始事件。每个已验证 snapshot 写入 LittleFS 的双槽缓存，包含长度、代次和 CRC；更新使用临时文件与替换，始终保留另一份有效代次作为断电恢复后备。缓存只存 snapshot，不存 event。

解析端验证 schema、长度和 revision，安全裁剪 UTF-8 文本，并把协议不兼容与缓存来源作为可见诊断状态。

## 后果

- 设备启动和网络恢复时可显示最后一份 CRC 有效的 snapshot，代价是离线内容可能标记为 stale。
- LittleFS 的空间和写入次数需要受 8 KiB 上限及 snapshot 变更频率约束。
- Provider 特性若要展示，必须先扩展主机 DTO 和显示协议，不能绕过协议直接进入固件。

## 相关实现与文档

- [protocol.cpp](../../hardware/src/protocol.cpp)、[device_store.cpp](../../hardware/src/device_store.cpp)
- [架构](../ARCHITECTURE.md)、[MQTT v2 显示协议](../../DISPLAY_PROTOCOL.md)
