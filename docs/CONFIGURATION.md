# 配置说明（v2）

复制 `config.example.json` 为被 Git 忽略的本地配置。示例地址是局域网占位符，不提供公共匿名 Broker 默认值。

| 字段 | 默认/示例 | 说明 |
|---|---|---|
| `host_id` | `work-mac` | MQTT host topic 的稳定标识 |
| `max_sessions` | `6` | 固件协议上限也是 6 |
| `retention_hours` | `24` | 过旧 session 不发布 |
| `poll_interval_s` | `2` | 文件 Adapter 轮询间隔 |
| `heartbeat_interval_s` | `15` | host heartbeat 间隔 |
| `snapshot_max_bytes` | `8192` | 序列化后硬上限 |
| `mqtt.host` / `port` | 局域网地址 / `8883` | 用户已有 Broker |
| `mqtt.username` / `password` | 无默认 | 建议为 host 创建独立 ACL 凭据 |
| `mqtt.allow_anonymous_public_broker` | `false` | 显式允许匿名公共 Broker；发布状态将可被公众读取 |
| `mqtt.tls.enabled` | `true` | 生产使用 TLS；明文仅限可信局域网 |
| `mqtt.tls.ca_file` | 本地 CA 路径 | 不得提交私钥和凭据 |
| `sources.*` | 用户目录下的状态文件 | 只在上位机本地读取 |
| `debug.host` | `127.0.0.1` | 除非理解风险，否则不要改成公网监听 |

## 设备配置

首次启动时连接 `Vibeye-xxxxxx` 临时 AP，通过 captive portal 配置 Wi-Fi、Broker、TLS、MQTT 用户名/密码、订阅的 `host_id`、设备名和 POSIX 时区。密码字段永远为空白，不会在页面或串口回显。

固件启用 TLS 时必须在 `hardware/include/config.h` 的 `VIBEYE_MQTT_CA_CERT` 中打包 CA。没有 CA 时设备拒绝建立 TLS 连接并显示 `TLS CA missing`，不会静默降级为明文或跳过证书校验。

正常运行时可在 Device 页选择“配网”，设备会保留当前值并启动 `Vibeye-xxxxxx` AP；连接后打开 `http://192.168.4.1` 修改配置，保存后设备重启。进入 AP 模式会暂时断开当前 Wi-Fi/MQTT。

按住上、下键 8 秒进入清除网络配置页面，再按确认键才会清除；上/下键取消。Device 页还可调整背光：确认键进入，使用上/下预览，确认保存，长按确认取消。

## v1 → v2

v2 是破坏性升级，不做运行时双协议兼容：

1. 将顶层 `device_id` 改为 `host_id`。
2. 删除 `mqtt.topic_prefix`、`publish_root_snapshot` 和 `mqtt.qos`。
3. 配置私有 Broker 与 ACL；host 只发布 `vibeye/v2/hosts/{host_id}/#`，设备只发布自己的 device topic并订阅指定 host。
4. 刷写 v2 固件并通过 portal 配置相同的 `host_id`。
5. 确认 v2 正常后，再删除 Broker 上残留的 v1 retained 消息。
