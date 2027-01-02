# Marrow

Marrow 是用 [Blood](https://github.com/anomalyco/blood) 编写的代理内核，目标是对齐 Clash/Mihomo 的配置与本地控制 API，并作为 Vena 的外部内核进程运行。

- 项目名：**Marrow**（骨髓，Blood 语言中的“内核”）
- 可执行文件：`marrow`
- 当前阶段：**v0.1 基础骨架 + mixed → DIRECT/REJECT/SOCKS5/HTTP/Shadowsocks 数据面 + Vena 嵌入接入**
- 目标平台：Linux x64 / arm64 优先，后续扩展到 macOS / Windows
- 控制方式：**默认嵌入 Vena（Blood 直接调用 + Channel/事件）**；独立运行时可选提供 mihomo 兼容 REST/WS 适配器

> 状态说明：当前仍在早期开发阶段。Blood `std.crypto` / `pkg/tls` 默认处于 pre-alpha、未审计状态；Marrow 的正式 TLS 路径计划使用经过审计的 `crypto.awslc` / `tls.awslc`，实验路径会单独标注。

## 快速开始

```sh
# 检查
blood check

# 运行测试
blood test

# 构建
blood build -o marrow

# 查看版本
./marrow --version

# 校验 Clash/Mihomo 配置
./marrow -t -f config.yaml

# 启动 mixed 入站（当前 DIRECT-only 基线）
./marrow -f config.yaml -d ~/.config/marrow
```

本机若没有 AVX2，需要通过 QEMU 运行 Blood 编译器：

```sh
/tmp/opencode/tools/blood-q check
/tmp/opencode/tools/blood-q test
```

## 目录

```text
marrow/
├── docs/                  # 架构、路线图、兼容性、安全说明
├── src/
│   ├── cli.blood          # 命令行参数
│   ├── config/            # 配置模型、解析、校验、运行时覆盖
│   ├── control/           # 嵌入控制模型与原状态机
│   ├── runtime/           # 事件循环与连接状态（规划中）
│   ├── inbound/           # mixed / TUN 入站（规划中）
│   ├── outbound/          # 出站协议（规划中）
│   ├── transport/         # TLS / WebSocket / QUIC 等（规划中）
│   ├── routing/           # 规则、策略组、provider（规划中）
│   ├── dns/               # DNS / Fake-IP（规划中）
│   ├── api/               # Clash 兼容控制面（规划中）
│   ├── stats/             # 连接、流量、日志（规划中）
│   └── platform/          # 平台相关实现（规划中）
├── tests/                 # 集成、差分、固定测试数据
├── native/                # 最小 C shim（后续 TUN/TPROXY）
├── tools/                 # 配置检查、基准等工具
└── scripts/               # 构建与测试脚本
```

详细规划见 [docs/architecture.md](docs/architecture.md)、[docs/roadmap.md](docs/roadmap.md)、[docs/compatibility.md](docs/compatibility.md) 和 [docs/security.md](docs/security.md)。
