# 运维与排障

## 启动与检查

```bash
python3 -m pytest
python3 -m vibeye_agent --config config.json --dry-run --once
python3 -m vibeye_agent --config config.json
curl http://127.0.0.1:8765/healthz
curl http://127.0.0.1:8765/api/v2/diagnostics
```

`--dry-run` 打印将要发布的 MQTT v2 topic 和 payload。`--once` 只运行一次采集。持续运行时可打开本地诊断页，查看会话状态和脱敏后的 MQTT snapshot。

## Hook

```bash
python3 -m vibeye_agent hooks install
python3 -m vibeye_agent hooks status
```

安装器保留其他 Hook；markerless 旧版 Vibeye 命令也会保留，同时安装当前带 marker 的命令。新版 Codex 如要求信任 Hook，请在产品界面审核。由于官方 Codex 配置参考可能随版本变化且当前无法稳定访问，本项目把 Hook/rollout 字段限制在 Adapter 内，不承诺内部字段长期稳定。

## MQTT 检查

Host 应发布：

```text
vibeye/v2/hosts/{host_id}/availability
vibeye/v2/hosts/{host_id}/heartbeat
vibeye/v2/hosts/{host_id}/snapshot
vibeye/v2/hosts/{host_id}/event
```

设备发布独立的 `vibeye/v2/devices/{device_id}/availability` 和 `telemetry`。抓包中不得出现密码、Codex 凭据、绝对路径、完整提示词或工具参数。

## 故障判断

- 无 session：检查 `/api/v2/diagnostics` 的坏行、read error 和 sources 路径。
- 页面有数据、屏幕无数据：核对两端 `host_id`、Broker ACL、TLS CA 和 retained snapshot。
- 显示 stale：检查 15 秒 heartbeat；45 秒超时是预期保护。
- `protocol incompatible`：上位机与固件主版本不一致，v2 不兼容 v1。
- `TLS CA missing`：固件启用了 TLS，但构建时没有打包 Broker CA。
- TFT 白屏：检查 3.3V、共地、SPI 引脚、rotation 与面板尺寸。

## 发布验收

自动化测试和固件构建不能替代真机验证。发布前至少执行一次 Broker 停止/恢复、Wi-Fi 抖动、断电缓存恢复、错误凭据、未知 schema、超限 payload 场景，并完成 24 小时真机 soak test，观察 free heap 无持续下降。
