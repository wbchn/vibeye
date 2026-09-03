# 运维与排障

## 启动上位机

```bash
cd /Users/wbchn/vibeye
python3 -m pip install -r requirements.txt
python3 -m vibeye_agent --config config.example.json
```

调试模式：

```bash
python3 -m vibeye_agent --config config.example.json --dry-run --once
```

- `--dry-run`：只打印 MQTT，不连接 Broker。
- `--once`：采集并发布一次后退出，适合验证配置。

## 检查接口

```bash
curl http://127.0.0.1:8765/healthz
curl http://127.0.0.1:8765/api/state
```

浏览器访问 `http://127.0.0.1:8765/` 查看 session、状态统计、hook 事件和原始 snapshot。

## 检查 Hook

推荐通过安装器接入，它会和已有 Paseo 等 hook 共存：

```bash
python3 -m vibeye_agent hooks install
python3 -m vibeye_agent hooks status
```

直接验证 adapter：

```bash
printf '%s\n' '{"session_id":"demo","type":"PermissionRequest"}' \
  | VIBEYE_SOURCE=codex ./scripts/agent_hook.py codex

tail -1 ~/.vibeye/events.jsonl
```

若 spool 不增长，先确认 `installed_events` 包含五个 Codex 事件；不要手工覆盖 `~/.codex/hooks.json`，以免移除 Paseo 等已有 hook。

## 常见问题

### 页面显示没有 session

确认 `sources` 路径存在，并运行：

```bash
python3 -m vibeye_agent --config config.example.json --dry-run --once
```

### 页面有 session，但硬件没有显示

确认：

1. 设备 Wi-Fi 已连接。
2. `hardware/include/config.h` 中的 `VIBEYE_MQTT_TOPIC_PREFIX` 与上位机完全一致。
3. `device_id` 不重复。
4. Broker 允许匿名连接，且设备订阅了 `snapshot` 与 `availability`。

### TFT 白屏或颜色异常

检查 3.3 V 供电、共地、SPI 引脚、`VIBEYE_TFT_ROTATION`，并确认实际模块是否需要独立 `CS` 或 `BL` 控制。

### 状态显示为 unknown

归一化器未识别当前 CLI 版本的事件字段。保留原始事件，在 `vibeye_agent/normalize.py` 中增加映射，并补充测试。
