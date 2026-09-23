# ADR-0002：用版本化适配器和字段级合并隔离上游状态格式

- 状态：已采纳
- 记录日期：2026-09-19

## 背景

Codex、Claude、Paseo 的本地状态文件和 Hook 载荷并非稳定公共协议。单一会话可能同时由 session 索引、rollout 和 Hook 观察到，且各来源更新不同字段的时间不同。直接把任一来源的原始格式暴露给下游，会让协议和固件随上游变动而频繁失效。

## 决策

所有上游格式只在版本化 Adapter 内解析，并转换为统一的 `SessionObservation`。`ObservationStore` 按字段的观测时间合并；时间相同时，来源优先级为 Hook、高于 rollout、高于索引。JSONL 读取采用增量游标，并处理文件轮转、截断与坏行。

未知或缺失字段归入规范状态/值，不让单条异常输入中断监控进程。状态归一化、保留期和最多六项的注意力排序均在主机端完成。

## 后果

- 固件与 MQTT 协议不依赖任何 Provider 的原始字段，新增或修正来源可局部完成。
- 需要为 Adapter 的格式变动和优先级规则维护针对性测试，并通过诊断接口暴露读取错误。
- 同一时刻的 Hook 状态会覆盖 rollout 状态；这是为及时反映用户输入与权限请求而作出的有意取舍。

## 相关实现与文档

- [adapters.py](../../vibeye_agent/adapters.py)、[store.py](../../vibeye_agent/store.py)、[normalize.py](../../vibeye_agent/normalize.py)
- [架构](../ARCHITECTURE.md)、[Hook 接入](../../hooks.md)
