# Vibeye Agent Monitor

面向 240x320 TFT 状态屏的本机上位机 MVP：采集 Codex / Claude Code 最近 6 个 session，归一化状态后通过 MQTT 发布。

## 状态模型

- `working`：模型正在处理、调用工具或执行命令
- `waiting_user`：等待用户输入
- `waiting_permission`：等待授权/确认
- `completed`：最近一次任务已完成
- `failed`：任务失败
- `idle`：session 存在但没有活跃任务
- `unknown`：无法判断

### MQTT

默认前缀 `vibeye/agents`：

- `vibeye/agents/snapshot`：保留最新全量快照，屏幕只需订阅此主题
- `vibeye/agents/event`：增量状态变化和 hook 事件
- `vibeye/agents/availability`：`online` / `offline`，遗嘱消息

快照结构固定为：

```json
{"schema":1,"device_id":"host","generated_at":"...","sessions":[{"id":"...","source":"codex","status":"waiting_permission","title":"...","cwd":"...","updated_at":"...","detail":"...","age_s":12}]}
```

## 运行

```bash
python3 -m pip install -r requirements.txt
python3 -m vibeye_agent --config config.example.json
```

没有 MQTT broker 时可先运行 `--dry-run` 验证采集：

```bash
python3 -m vibeye_agent --config config.example.json --dry-run --once
```

服务同时会轮询 session 文件，hook 则写入 spool 后由服务实时消费。轮询是兜底机制，避免某个 CLI 版本没有提供完整 hook 事件。

> 示例配置默认使用 EMQX 公共 Broker：`broker.emqx.io:1883`，匿名明文连接。请修改 `device_id` 和 `mqtt.topic_prefix`，避免与其他设备 topic 冲突；不要在公共 Broker 上传输敏感内容。生产环境应切换到自建 Broker，并启用 TLS、认证和 ACL。
