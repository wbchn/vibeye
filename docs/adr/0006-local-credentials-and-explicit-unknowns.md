# ADR-0006：凭据留在本地，无法可靠获取的数据明确标为 unavailable

- 状态：已采纳
- 记录日期：2026-09-19

## 背景

Vibeye 需要 MQTT、Wi-Fi 和可能的 TLS 凭据；Agent 的使用额度则可能需要访问不稳定的内部接口或敏感登录态。将这些信息写入版本库、发往设备或从未确认的来源猜测数值，都会扩大安全风险并误导用户。

## 决策

实际配置、Broker 凭据、证书私钥、Wi-Fi 密码和会话数据只保留在权限受控的本地文件或设备 NVS 中，不提交版本库，也不在 portal、串口、MQTT 或调试输出中回显密码。调试服务默认仅监听 `127.0.0.1`。

使用额度通过可插拔 `CodexUsageProvider` 提供；默认实现不读取 Codex 凭据。没有可靠来源、发生读取错误或数据失效时，发布 `unavailable`（或明确的 `stale`），而不是伪造 0%、空闲或正常状态。

## 后果

- 用户必须自行安全部署和轮换凭据；示例配置只能包含占位值。
- 用量屏可能显示 N/A，这是有意避免错误精度的结果。
- 新的数据提供方必须定义来源可信度、失败行为与脱敏边界，才可进入协议。

## 相关实现与文档

- [usage.py](../../vibeye_agent/usage.py)、[web.py](../../vibeye_agent/web.py)、[provisioning.cpp](../../hardware/src/provisioning.cpp)
- [配置](../CONFIGURATION.md)、[运维](../OPERATIONS.md)、[安全说明](../../AGENTS.md#security--configuration-tips)
