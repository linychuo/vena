# Marrow 架构规划

## 1. 定位

Marrow 是用 Blood 编写的代理内核，默认作为 Blood 库**嵌入 Vena 进程**，同时保留可独立运行的 `marrow` 二进制：

- 兼容 Clash/Mihomo YAML 配置子集
- **嵌入模式（Vena 默认）**：Vena 直接依赖 Marrow Blood 包，通过 `CoreCommand` / `CoreEvent` 通道和快照结构通信，不经过 HTTP/WebSocket/JSON
- **独立模式**：同一内核编译成 `marrow` 可执行文件，提供可选的 Clash 兼容 REST/WS 适配层，用于 CLI、调试、无 GUI 环境、外部进程隔离或未来兼容 mihomo/Concord
- 数据转发全部由 Marrow 完成，Vena 只负责 profile、系统代理、TUN 开关和界面
- 独立进程模式保留崩溃隔离、资源回收和 TUN 权限隔离能力

## 2. 设计原则

1. **Blood 原生实现**：核心逻辑和协议使用 Blood 编写，避免引入 Go/Rust 运行时。
2. **嵌入优先**：Vena 与 Marrow 同为 Blood，默认直接链接调用，共享类型和通道，不额外引入 HTTP/WS/JSON 开销。
3. **最小 C 边界**：只在不适合 Blood 直接操作系统的位置保留最小 C shim（如 Linux TUN/TPROXY/netlink）。
4. **审计优先的密码学**：默认使用 `crypto.awslc` / `tls.awslc` 等经过审计的实现；纯 Blood 实验性 TLS/crypto 不作为默认生产路径。
5. **外部模式按需保留**：TUN 需要额外权限、内核崩溃隔离、profile 切换强制重启、独立 CLI 或兼容其他内核时，才使用子进程。
6. **错误可诊断**：配置加载采用明确警告与兼容策略，不静默忽略关键错误。
7. **先兼容再扩展**：优先保证 Vena 已调用行为、常用协议和 Linux 桌面路径可用。

## 3. 进程与数据流

### 3.1 默认：嵌入 Vena

```text
Vena GUI / profile manager
   │ 直接依赖 marrow Blood 包
   │ CoreCommand (channel) ──►
   │ ◄── CoreEvent / CoreSnapshot / Traffic / Connections / Logs
   ▼
Marrow core (同一进程内)
   ├── config load / validate / runtime patch
   ├── event loop (non-blocking sockets + timers + buffer pool)
   ├── inbound → rule/group route → outbound → relay（当前 DIRECT/REJECT）
   ├── transport: tls/utls/reality, websocket/httpupgrade, quic...
   ├── routing / dns / stats
   └── 可选的 REST/WS 适配器（独立模式才启用）
```

### 3.2 可选：独立进程

```text
Vena GUI --spawn--> marrow binary
   │ runtime config.yaml (loopback controller + random secret)
   ├── 同样的内核实现
   └── Clash 兼容 REST + WebSocket 适配器
```

何时考虑独立模式：Linux TUN 需要 `cap_net_admin` 而 GUI 不应整体提权、内核异常需要隔离重启、无 GUI 的 CLI 使用、或将来临时切回 mihomo/Concord 做兼容/对比。

## 4. 模块目录

```text
marrow/
├── package.blood
├── main.blood
├── src/
│   ├── cli.blood
│   ├── app.blood
│   ├── config/
│   │   ├── model.blood
│   │   ├── parse.blood
│   │   ├── validate.blood
│   │   └── runtime.blood
│   ├── runtime/
│   │   ├── reactor.blood
│   │   ├── timer.blood
│   │   ├── buffer.blood
│   │   ├── connection.blood
│   │   └── relay.blood
│   ├── net/
│   │   ├── sock.blood
│   │   ├── addr.blood
│   │   ├── dialer.blood
│   │   └── sniff.blood
│   ├── inbound/
│   │   ├── mixed.blood
│   │   ├── redir.blood
│   │   ├── tproxy.blood
│   │   └── tun.blood
│   ├── outbound/
│   │   ├── registry.blood
│   │   ├── direct.blood
│   │   ├── reject.blood
│   │   ├── socks_http.blood
│   │   ├── shadowsocks.blood
│   │   ├── trojan.blood
│   │   ├── vless.blood
│   │   ├── vmess.blood
│   │   ├── anytls.blood
│   │   ├── hysteria2.blood
│   │   └── tuic.blood
│   ├── transport/
│   │   ├── stream.blood
│   │   ├── tls/
│   │   ├── websocket.blood
│   │   ├── httpupgrade.blood
│   │   ├── h2.blood
│   │   ├── grpc.blood
│   │   └── quic/
│   ├── routing/
│   │   ├── rule.blood
│   │   ├── rule_set.blood
│   │   ├── provider.blood
│   │   └── group.blood
│   ├── dns/
│   ├── api/
│   ├── stats/
│   └── platform/
├── native/
├── tests/
├── tools/
├── scripts/
└── docs/
```

## 5. 运行时模型

- **事件循环**：目标形态是单线程非阻塞 reactor；当前 v0.1 先用每连接一个 OS 线程跑通 mixed → DIRECT 基线，后续替换为 Poll reactor。
- **连接表**：保存连接 id、源/目标、嗅探结果、规则链、出站链路、上下行字节、创建时间、状态。
- **配置快照**：加载后生成不可变 `RuntimeConfig`，重载时原子替换；旧连接继续使用旧快照。
- **缓冲区**：固定大小 buffer pool / 引用计数，减少热路径分配。
- **流量计量**：对话字节在 relay 层计数，通过控制面 `/traffic` 和 `/connections` 暴露。
- **错误与超时**：每个阶段有明确超时和资源上限，避免慢节点或恶意响应拖垮内核。

## 6. Vena 控制面契约

### 6.1 嵌入模式接口（主路径）

共享结构位于 `src/control/model.blood`：

- `CoreCommand`：`Select`、`Delay`、`Disconnect`、`Reload`、`Stop`
- `CoreEvent`：`Snapshot`、`Traffic`、`Log`、`Notice`、`Failed`
- `CoreSnapshot` / `ProxyGroupView` / `ConnectionView` / `LogEntry`
- 状态操作位于 `src/control/state.blood`：加载配置、切换节点、流量统计、连接增删、日志环形缓冲
- 控制命令入口位于 `src/control/command.blood`：`apply_core_command(shared_state, cmd)` 直接修改共享 `CoreState` 并返回 `CoreEvent`
- 服务端入口 `run_mixed_server(shared_state)` 接收共享状态所有权；嵌入方保留另一个 `Shared` 引用即可在服务运行时切换节点、断开连接、热重载、测延迟和停止服务（`CoreCommand.Stop`）

Vena 侧直接持有 `Shared<Mutex<CoreState>>`；无需序列化 JSON、无需 loopback HTTP、无需 secret。

### 6.2 独立模式兼容接口（可选适配器）

用于独立 CLI、调试或未来其他客户端，仍可提供：

- `GET /version`
- `GET /configs`
- `GET /proxies`
- `GET /connections`
- `PUT /proxies/{group}`
- `GET /proxies/{name}/delay?url=...&timeout=...`
- `DELETE /connections/{id}`
- WebSocket `/traffic`、`/logs`、`/connections`

这些接口是从 `CoreSnapshot` / `CoreEvent` 派生的适配层，不再作为 Vena 与 Marrow 之间的主要通信方式。

## 7. 配置加载

1. 读取 Clash/Mihomo YAML
2. 解析为配置模型
3. 检查必需字段、类型、端口和引用
4. 应用运行时覆盖：
   - `external-controller` 强制 loopback
   - 随机生成 `secret`（若调用方未指定）
   - `allow-lan: false`（桌面默认）
   - `bind-address: 127.0.0.1`
   - 关闭不需要的入站端口
5. 对未支持协议/字段产生 warning，不静默丢弃配置

## 8. TUN 规划

TUN 是中期最大风险项，建议提前做 spike：

- Linux：`/dev/net/tun` + netlink/ip rule + 用户态 IPv4/IPv6/TCP/UDP 协议栈
- macOS：utun
- Windows：Wintun
- 第一版仅承诺 Linux TUN
- 协议栈优先考虑纯 Blood 最小实现；若进度风险过高，可先用最小 C 依赖验证端到端，再逐步替换
