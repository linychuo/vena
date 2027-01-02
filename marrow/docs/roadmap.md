# Marrow 路线图

## v0.1 — 基础骨架与 Vena 可接入

目标：能被 Vena 启动、加载配置、跑通最小控制面和基础代理。

- [x] 项目命名、目录与规划文档
- [x] CLI 骨架：`-v`、`--help`、`-f`、`-d`、`-t`
- [x] 配置模型与 Clash YAML 解析
- [x] 配置校验与运行时覆盖（loopback controller / secret / mixed port）
- [x] 随机 secret 与 `-t` 输出完整校验结果
- [x] 基础规则解析与匹配（DOMAIN / DOMAIN-SUFFIX / DOMAIN-KEYWORD / IP-CIDR / MATCH）
- [x] 嵌入控制接口模型：`CoreCommand` / `CoreEvent` / `CoreSnapshot`
- [x] 核心状态机：策略组、节点切换、连接表、流量统计、日志环形缓冲
- [x] mixed 协议解析：HTTP CONNECT、SOCKS5 greeting/request/reply
- [x] mixed 入站 socket 接入（HTTP CONNECT + SOCKS5 无认证）
- [x] DIRECT 出站：DNS 解析、建连、双向转发
- [x] 规则引擎接入数据面：REJECT / DIRECT / 策略组选择解析
- [x] 策略组切换实时影响新连接（共享 `Shared<Mutex<CoreState>>`）
- [x] 连接表与流量统计接入数据面（连接增删、上下行累计）
- [x] outbound：SOCKS5（no-auth / 用户名密码）与 HTTP CONNECT 代理
- [x] 嵌入控制命令：`apply_core_command`（节点切换 / 断开连接 / 热重载 / 延迟测试）
- [x] 配置热重载：保留仍有效的策略组选择
- [x] 出站延迟测试：TCP connect 延迟
- [x] 优雅停止：`CoreCommand.Stop` 置位，服务循环 200ms 内退出并清理监听/线程
- [x] Shadowsocks AEAD 基础：EVP_BytesToKey、HKDF-SHA1、AES-GCM / ChaCha20-Poly1305、目标头构造
- [x] Shadowsocks 流式分帧与 mixed 数据面接入（TCP，经典 AEAD）
- [ ] Shadowsocks UDP / SS-2022
- [x] Vena 嵌入接入：`--core marrow`（workspace + 共享 CoreState + 命令桥）
- [x] Trojan 基础：SHA224 密码哈希与请求头构造
- [x] Trojan TLS 1.3 握手与数据面接入（已编译，待真实 Trojan 服务端联调）
- [ ] outbound：VLESS / VMess
- [ ] 从每连接线程基线迁移到单线程 Poll reactor
- [ ] 可选 mihomo 兼容 REST/WS 适配器（仅独立模式）

验收：Vena 以嵌入模式直接加载 Marrow，Dashboard / Proxies / Connections / Logs 正常，curl 能经 mixed 端口访问外网；独立模式下同一内核也可通过可选 REST/WS 适配器运行。

## v0.2 — 常用协议完整可用

- Trojan、Shadowsocks AEAD / SS-2022
- VLESS（TLS / REALITY / `xtls-rprx-vision`）
- VMess AEAD
- AnyTLS
- WebSocket / HTTPUpgrade
- uTLS Chrome / iOS ClientHello 指纹
- url-test / fallback / load-balance
- `dialer-proxy` 链式代理
- proxy-providers / rule-providers / `.mrs`
- Fake-IP DNS、hosts、DoT / DoH
- 与 mihomo 的差分测试

## v0.3 — QUIC 系协议与高级传输

- QUIC v1 / HTTP3 基础栈
- Hysteria2（plain / salamander / gecko）
- TUIC v5
- HTTP/2、gRPC
- sniffing 完善
- provider 热重载、订阅拉取
- 更完整的兼容性警告系统

## v0.4 — Linux TUN

- `/dev/net/tun` 创建与生命周期管理
- netlink / fwmark / 路由配置
- 用户态 IPv4/IPv6 TCP/UDP netstack
- DNS 劫持、NAT、连接映射、超时回收
- 与 Vena TUN 开关联动

## v1.0 — 桌面稳定版

- 多 worker 扩展
- 进程匹配、GEOIP/GEOSITE/MMDB
- Windows Wintun / macOS utun
- Android VpnService（如需要）
- 安全审计、性能基准、兼容性文档
- 可选兼容 external-ui / zashboard
