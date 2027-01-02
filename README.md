# Vena

Vena 是用 [Blood](https://github.com/anomalyco/blood) 写的桌面代理客户端，默认嵌入 Blood 原生内核 [Marrow](marrow/README.md)。它不是 FlClash 的分支，也不再依赖或捆绑 mihomo。

Vena 现在只提供原生桌面 GUI（Blood `pkg/ui`），不再包含 TUI。

## 功能

### 桌面 GUI（唯一界面）

- **Dashboard**：Marrow 版本/模式/端口、连接数、累计流量、实时上下行速率与流量曲线，以及代理组和最近日志摘要
- **Proxies**：代理组展开/收起，节点切换（`PUT /proxies/{group}`），单节点延迟测试（`GET /proxies/{name}/delay`）
- **Connections**：实时连接列表（WebSocket `/connections`），目标、端口、网络、规则、链路、上下行流量，筛选、详情面板和断开连接（`DELETE /connections/{id}`）
- **Logs**：实时日志（WebSocket `/logs`），级别着色、过滤和清空
- **Profiles**：profile 列表、切换（自动重启 Marrow）、订阅刷新、内置多行 YAML 编辑器（保存时用 Marrow 校验）、外部编辑器编辑、导入订阅 URL 或本地配置文件、删除 profile（带确认）
- 顶栏：当前 profile、连接状态、Marrow 模式、版本、系统代理开关、TUN 开关、隐藏到托盘、退出（停止 Vena 并关闭托盘图标）
- 关闭窗口（右上角 ×）会隐藏到托盘而不是退出；Vena 和 Marrow 继续在后台运行
- 托盘进程会监控并在退出后自动重启；托盘不可用时窗口不会隐藏，避免失去恢复入口
- 托盘菜单：显示 Vena（重新打开窗口，未运行时自动拉起）、切换系统代理、退出 Vena（同时退出托盘进程）
- 托盘控制走 `<home>/control` 小文件：`show`、`proxy`、`quit`、`tab N`；Vena GUI 每约 250 ms 检查一次
- Vena 使用 `<home>/vena.lock` 文件锁保证同一数据目录只运行一个实例

### CLI（辅助管理）

```sh
vena [run|gui] [options]    # 启动桌面 GUI（内嵌 Marrow 内核，不再依赖 mihomo）
vena import <config.yaml|url> [--name NAME]
vena profiles               # 列出 profile
vena use <id>               # 切换活动 profile
vena update [id]            # 刷新订阅（不带 id 刷新全部订阅）
vena edit <id>              # $VISUAL/$EDITOR 编辑 + Marrow 校验
vena validate <id>          # Marrow 配置校验
vena proxy <on|off>         # 系统代理
vena shortcuts              # 打印托盘/全局快捷键配置说明
vena rm <id>                # 删除 profile
vena tun-setup [--with-dns] # 配置 TUN 权限/路由（交互式 sudo）
```

主要选项：`--home DIR`、`--config PATH`、`--mixed-port PORT`、`--controller-port PORT`、`--secret SECRET`、`--geo-dir DIR`、`--auto-update MINUTES`、`--tun`。

默认内核通过 Blood workspace 直接链接 `marrow/` 包，在 Vena 进程内运行共享状态和 mixed 数据面，不再启动 mihomo 子进程或走 HTTP/WebSocket。当前 Marrow 后端支持 DIRECT/REJECT、SOCKS5、HTTP CONNECT、Shadowsocks 经典 AEAD、Trojan（TLS 1.3 代码路径）、策略组切换、热重载、延迟测试和优雅停止；已实测 Vena GUI 的 HTTP CONNECT 与 SOCKS5 转发（200/403 规则命中正常）。

构建、打包和运行均不再需要 mihomo；CLI/GUI 配置编辑校验已改用 Marrow；mihomo 可执行文件与下载脚本已移除。TUN 模式暂时不可用，待 Marrow TUN 实现。

工作区结构：`workspace.blood` 将 `vena` 根包、`marrow` 内核库包和 `marrow-cli` 独立 CLI 包放在同一 workspace 中。

### 配置 / 订阅 / profile

- 导入 Clash YAML 配置或 HTTP(S) 订阅；订阅下载使用系统 `curl`（系统 CA、重定向、gzip、30s 超时、8 MB 上限），不依赖 Blood 未审计 TLS
- 原 profile 只读；运行时生成 `~/.vena/config.yaml`：
  - loopback-only `external-controller`，每次随机 `secret`
  - 固定 loopback mixed 端口，`allow-lan: false`，`bind-address: 127.0.0.1`
  - `port/socks-port/redir-port/tproxy-port: 0`
  - 关闭 iptables，清空 `dns.listen`；TUN 仅在 `--tun` 或 GUI TUN 开关时启用
- 订阅刷新前保留 `<id>.yaml.bak`，并做基本 Clash YAML 校验
- 导入/编辑成功或失败会通过桌面通知提示（Linux `notify-send`/`dunstify`，macOS `osascript`，缺失时静默）

### 系统代理与 TUN（Linux）

- 系统代理后端：GNOME `gsettings` → KDE `kwriteconfig6/5` → systemd 用户环境（`environment.d` + `systemctl --user set-environment`）；macOS `networksetup`、Windows 注册表为命令式 best-effort 实现（未在对应平台实测）
- TUN：`--tun` 在运行时配置启用 mixed stack、`auto-route`、`auto-redirect`、`dns-hijack any:53`、`routing-mark: 2152`；`vena tun-setup`（或 `scripts/setup-tun.sh`）自动查找仓库/已安装的 mihomo，尝试加载 `tun` 模块并处理 `cap_net_admin` 和 `ip rule fwmark 0x868 lookup main pref 8999`，`--with-dns` 临时修改 `/etc/resolv.conf`，`--remove` 恢复系统状态（设置脚本也随 deb/rpm/tarball/AppImage 安装到 `/usr/share/vena/setup-tun.sh`）
- 退出时先 SIGTERM 让 mihomo 清理 TUN/路由，超时再强杀

### 托盘与全局快捷键

- `native/vena-tray.c` 使用 GTK3 + libayatana-appindicator：
  - StatusNotifierItem 托盘菜单（Show Vena / Toggle system proxy / Quit Vena）
  - X11 会话自动 `XGrabKey`：`Super+Shift+V` 显示窗口，`Super+Shift+P` 切换系统代理
  - Hyprland 会话启动时 `hyprctl keyword bind` 动态注册同样快捷键，退出时 `unbind`
  - 其他 Wayland 合成器优先使用 xdg-desktop-portal GlobalShortcuts 自动注册（GNOME/KDE 等支持 portal 的环境）；portal 不可用时仍可用 `vena shortcuts` 按提示手动配置（控制文件路径需与 `--home`/`XDG_CONFIG_HOME` 一致）
- Vena GUI 启动后自动拉起同目录/`bin`/`/usr/bin` 下的 `vena-tray`；托盘进程用 `flock` 保证单实例
- 不随系统登录自启动；需要时手动启动 Vena（或从应用菜单启动），退出 Vena 时托盘一起退出

## 安装

GitHub Releases 提供 Linux x86_64 安装包（`.deb`、`.rpm`、`vena-<ver>-linux-x86_64.tar.gz` 与 `SHA256SUMS.txt`）：

```sh
sudo dpkg -i vena_0.1.1_amd64.deb      # Debian/Ubuntu
sudo rpm -i vena-0.1.1-1.x86_64.rpm    # Fedora/RHEL
```

NixOS 用户（或 Nix + Home Manager）可直接使用 `linychuo/nix-packages` flake 中的预构建包，CI 会构建并推送到 Cachix：

```nix
inputs.nix-packages.url = "github:linychuo/nix-packages";
# 在 home-manager / nixos 配置中：
nixPackages.packages.x86_64-linux.vena
```

该 Nix 包内含 `vena`、`vena-tray`、图标，并通过 nixpkgs 提供 `mihomo`。

## 构建与运行

需要：

- Blood 编译器（在 v0.0.30 上验证）
- Clang 19+（`pkg/ui` 原生代码需要）
- wgpu-native **v29**（Linux x86_64 release）
- Wayland / XCB / xkbcommon / X11 / xcb-randr / FreeType / HarfBuzz / Fontconfig 开发头文件
- Linux 托盘助手还需要 GTK3、libayatana-appindicator、X11 开发包

Blood 会拒绝包根目录之外的原生 `#include`，所以需要先做一个合并 sysroot，并把编译器 wrapper 放在 `$prefix/bin/wgpu-clang`。仓库提供了脚本：

```sh
./scripts/build-all.sh          # 一键准备 sysroot、mihomo、vena-tray，并执行 check/test/build
./scripts/test-tray.sh          # -Werror 编译托盘助手并做 --help 冒烟测试

# 或分步执行：
./scripts/setup-linux-gui.sh     # 在带开发包的环境里生成 sysroot + wgpu-clang
./scripts/build-tray.sh          # 编译 bin/vena-tray（GTK3 + appindicator）

BLOOD_CPU=generic blood check
BLOOD_CPU=generic BLOOD_CC="$HOME/.local/share/vena-gui-sysroot/bin/wgpu-clang" blood build -o vena
BLOOD_CPU=generic BLOOD_CC="$HOME/.local/share/vena-gui-sysroot/bin/wgpu-clang" blood test
```

在 NixOS 上可直接进入开发 shell（`shell.nix` 已包含所需开发包），或临时运行：

```sh
nix-shell                    # 提供 clang、wgpu/wayland/GTK 等依赖
nix-shell -p clang vulkan-loader vulkan-headers mesa wayland libxkbcommon \
  libx11 libxcb xorgproto freetype harfbuzz fontconfig pkg-config unzip \
  --run ./scripts/setup-linux-gui.sh
```

本机已经生成的 sysroot 位于 `/tmp/opencode/tools/ui-sysroot2/`，wrapper 是 `/tmp/opencode/tools/ui-sysroot2/bin/wgpu-clang`。本机 CPU 无 AVX2，Blood 编译器需通过 QEMU + `BLOOD_CPU=generic` 构建。无硬件 Vulkan 时可用 Mesa lavapipe 验证 GUI：

```sh
VK_ICD_FILENAMES=/path/to/lvp_icd.x86_64.json VK_DRIVER_FILES=/path/to/lvp_icd.x86_64.json \
  ./vena
```

首次运行：

```sh
./vena import ~/.local/share/com.follow.clash/config.yaml --name flclash
./vena --mihomo ./bin/mihomo
```

## 打包

- `scripts/package-deb.sh 0.1.0 amd64`：生成 `build/deb/vena_0.1.0_amd64.deb`，包含 `vena`、`vena-tray`、`setup-tun.sh`、图标、桌面入口和 README
- `scripts/package-rpm.sh 0.1.0 x86_64`：用 `rpmbuild` 生成 RPM（`nix-shell -p rpm --run ...`）
- `scripts/package-appimage.sh 0.1.0 x86_64`：打包 AppDir/AppImage（需要 `appimagetool`，会复制非 glibc 依赖库；Vulkan ICD 仍由宿主驱动提供）
- macOS DMG / Windows 安装包与代码签名、Android/iOS 客户端：尚未实现；Blood `pkg/ui` 本身有 Android/iOS 入口，但当前仓库没有对应的构建机/SDK/签名配置

## 验证记录

- `blood check` 通过
- `blood test`：全部通过（GUI/模型相关离屏测试）
- 桌面 GUI 在 Hyprland + Wayland + Mesa lavapipe 上实测：
  - 窗口正常打开，五个页签均渲染（Dashboard / Proxies / Connections / Logs / Profiles）
  - Connections 页面通过本地慢速 HTTP 服务验证真实连接展示、端口、详情面板、断开按钮
  - 托盘 SNI 注册到 waybar 的 StatusNotifierWatcher，托盘菜单可写控制文件
  - Hyprland 下 `vena-tray` 启动注册 `Super+Shift+V/P`，退出时自动 unbind
  - 控制文件 `show` 被 GUI 消费；`quit` 让 GUI 正常退出并自动停止 mihomo、vena-tray，清理 Hyprland 绑定
  - 关闭窗口（`hyprctl dispatch closewindow` 模拟）后 Vena/mihomo 保持运行、窗口隐藏；`show` 可重新映射窗口
- 打包：已实际生成 `.deb`（约 19 MB）和 `.rpm`（约 26 MB）；AppImage 脚本已提供，但本机 nixpkgs 无 `appimagetool`，未实际打包
- 系统恢复：TUN capability / fwmark / resolv.conf 均未残留
- 新增自动测试：实例锁、内置编辑器保存/校验、GUI 删除确认、内置编辑器离屏渲染、托盘 `-Werror` 编译与 CLI 冒烟测试；Release 工作流现在会执行 `blood check`、`blood test` 与 `scripts/test-tray.sh`

## 已知限制

- Linux 桌面功能最完整；macOS/Windows 系统代理代码未在对应系统验证，托盘和安装包仅针对 Linux
- 全局快捷键在 X11、Hyprland 和支持 GlobalShortcuts portal 的 Wayland 合成器上自动注册；其余 Wayland 合成器需要按 `vena shortcuts` 手动配置
- YAML 编辑默认使用内置编辑器，也可通过 External 按钮继续调用 `$VISUAL`/`$EDITOR` + Marrow 校验
- Blood v0.0.30 的 `View.editor` 尚未内置鼠标滚轮滚动（上游 [#14703](https://github.com/anomalyco/blood/issues/14703)）；Vena 暂时把编辑器放进外层滚动容器，并按光标行号近似跟随。软换行的长行跟随可能不精确，等上游实现后会移除这层包装
- TUN 仍需一次交互式 root 授权（`vena tun-setup`），且仅支持 Linux
- macOS/Windows 安装包、移动端和 AppImage 仍未实际构建验证；真实 GPU/Vulkan 与托盘 C 代码仍以 Linux 手动验收为主
- 构建时 GUI 的原生头文件/sysroot 配置仍依赖脚本（`scripts/build-all.sh` / `shell.nix` 已简化入口）
