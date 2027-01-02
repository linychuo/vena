# 兼容性说明

## 配置格式

Marrow 读取 Clash/Mihomo 风格 YAML，但按阶段实现子集。当前规划支持：

- 顶层：`mixed-port`、`port`、`socks-port`、`redir-port`、`tproxy-port`、`allow-lan`、`bind-address`、`mode`、`log-level`、`ipv6`、`external-controller`、`secret`
- `proxies`：`name`、`type`、`server`、`port` 及常用协议字段
- `proxy-groups`：`select`、`url-test`、`fallback`、`load-balance` 的基础字段
- `rules`：域名、IP/CIDR、端口、逻辑规则、rule-set、MATCH 等
- `dns`：enable、listen、ipv6、enhanced-mode、fake-ip-filter、nameserver、default-nameserver、nameserver-policy、hosts
- `proxy-providers` / `rule-providers`（后续阶段）

不支持的配置项处理原则：

- 结构或引用错误：报错并拒绝启动
- 单个节点/选项不支持：加载时给出 warning，跳过对应节点或选项
- 仅行为差异：保留配置但记录说明，不静默修改关键语义

## 控制接口

### 主路径：嵌入 API

Vena 与 Marrow 都是 Blood 时，默认直接链接 Marrow 包：

- 命令：`CoreCommand`
- 事件与快照：`CoreEvent` / `CoreSnapshot`
- 共享类型：`ProxyGroupView`、`ConnectionView`、`LogEntry`
- 线程/任务间通过 `std.sync.Channel` 或回调传递

不要用 HTTP/WebSocket 只是为了避免两个 Blood 组件之间的 JSON 序列化和网络栈开销。

### 可选：mihomo 兼容 REST/WS 适配器

仅在独立 `marrow` 进程、CLI/调试、无 GUI 场景或兼容其他内核时启用。

| 接口 | 用途 | 状态 |
|---|---|---|---|
| 嵌入 `CoreCommand` / `CoreEvent` | Vena 直接控制 | v0.1 基础模型/状态已实现 |
| `GET /version` | 版本与内核信息 | 可选适配器 |
| `GET /configs` | 模式、端口、TUN 等 | 可选适配器 |
| `GET /proxies` | 策略组与节点列表 | 可选适配器 |
| `GET /connections` | 连接列表与累计流量 | 可选适配器 |
| `PUT /proxies/{group}` | 切换节点 | 可选适配器 |
| `GET /proxies/{name}/delay` | 延迟测试 | 可选适配器 |
| `DELETE /connections/{id}` | 断开连接 | 可选适配器 |
| WS `/traffic` / `/logs` / `/connections` | 实时数据 | 可选适配器 |

## 已知差异

- 不要求实现 mihomo 全部扩展 API；只保证 Vena 使用到的行为兼容
- 部分高级策略组参数、罕见 DNS 行为和边缘协议字段会按阶段补齐
- 第一版不做 TUN、MITM、Tailscale、Mesh
- `external-controller` 默认仅 loopback，`allow-lan` 默认关闭

## 参考实现

- `anomalyco/blood`：语言、标准库、UI/HTTP/TLS 等包
- `MetaCubeX/mihomo`：配置与控制面行为参考
- `concord-net/concord`：Rust 内核设计与兼容策略参考（GPL-3.0-or-later，不直接搬运源码）
- `Bernardxu123/OpenWrt-bcore`：MIT 许可的纯 Blood 代理内核，作为 Blood 实现经验参考
