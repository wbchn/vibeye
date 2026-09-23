# ADR-0001：以私有 MQTT 作为唯一运行时数据链路

- 状态：已采纳
- 记录日期：2026-09-19

## 背景

Vibeye 需要把本机 Agent 的状态送到 ESP32-C3 显示设备，同时要避免将工作站上的会话数据、网络凭据或 Agent 凭据暴露给无关服务。设备还需要在主机或网络短暂中断后恢复可理解的状态。

## 决策

运行时只使用 Wi-Fi 与用户自有的私有 MQTT Broker 通信。主机和设备分别使用自己的身份、ACL 和 LWT。USB 仅用于供电、烧录和串口诊断；不使用 BLE、USB 数据链路，也不随项目部署 Broker。

生产环境启用 TLS、认证和最小化 topic ACL。明文 MQTT 只限用户明确控制的可信局域网。

## 后果

- 设备可脱离开发主机工作，并通过 Broker 的 retained 消息恢复状态。
- 使用者必须准备、维护和监控 Broker、证书、账号及 ACL；项目不提供公共匿名 Broker 作为默认路径。
- 主机和设备的在线状态可独立诊断，连接失败不应被误判为业务状态。

## 相关实现与文档

- 主机传输：[mqtt_out.py](../../vibeye_agent/mqtt_out.py)
- 设备传输：[mqtt_transport.cpp](../../hardware/src/mqtt_transport.cpp)
- [架构](../ARCHITECTURE.md)、[配置](../CONFIGURATION.md)、[MQTT v2 显示协议](../../DISPLAY_PROTOCOL.md)
