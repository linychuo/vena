# 安全说明

## 威胁模型

Marrow 处理来自不可信网络和本地应用的流量，需要防范：

- 恶意订阅/配置：超大 YAML、深层嵌套、重复键、异常规则集
- 恶意或异常服务端：畸形 TLS/QUIC/代理协议响应、黑洞、慢响应
- 本地控制面未授权访问
- TUN/路由配置错误导致流量泄漏或网络不可用
- 资源耗尽：连接数、缓冲区、DNS 请求、订阅下载

## 基线要求

- `external-controller` 只监听 loopback（`127.0.0.1` / `::1`）
- 每次启动默认随机生成 controller secret；显式指定时长度不足要警告
- 默认 `allow-lan: false`，`bind-address: 127.0.0.1`
- 配置输入大小、YAML 深度/节点数、provider 下载大小设置上限
- 所有解析器和状态机对畸形输入返回错误，不 trap、不 panic
- 上游 TLS 证书默认校验；跳过校验必须显式配置并产生 warning
- 退出时清理监听、TUN 设备、路由和子资源

## 密码学与 TLS

- 生产默认：使用 Blood `crypto.awslc` / `tls.awslc`（基于 AWS-LC，有审计基础）
- 纯 Blood `std.crypto` / `pkg/tls` 在 Blood 1.0 和独立审计前只用于实验/测试，且必须明确标注
- REALITY/uTLS 自定义 ClientHello 只使用审计库提供的密码学原语，不自己实现底层密码算法
- 密钥和 controller secret 不写入普通日志

## 开发检查

- `blood check --all-errors`
- `blood test`
- 解析器 fuzz / 回归样例
- 与 mihomo 的差分测试
- 内存与连接数压力测试
- 发布前检查 FFI/C shim 的符号和输入边界
