# WhaleMaid-for-Codex Ubuntu x64 v1.4.0

此目录是面向 Ubuntu 22.04 x86_64 的完整 Release。它内置 Qt 6、Live2D Cubism Core、角色资源和运行脚本，不需要安装 Qt、Cubism SDK、CMake 或编译器。

## 系统要求

v1.4.0 新增单击人物显示额度面板、“关于”中的额度查询开关、蓝白右键菜单和全历史会话发现。额度查询需要可用且已登录的 Codex 程序；可通过 `CODEX_CLI_PATH` 指定路径。本包不包含 Codex、Node.js 或登录信息。

保留当前源码的位置规则：记录屏幕内相对位置；缩放固定左上角，触及边界时校正。窗口向左、右、上方最多移出自身尺寸的 2/3，向下至少保留顶部约 11.5% 高度。Ubuntu 使用 X11 Shape 输入区域实现透明区穿透和轮廓内缩约2个逻辑像素，不裁切人物画面；气泡与人物采用相同的 X11 窗口定位方式，避免气泡偏移或关闭按钮被人物窗口遮挡。

同时包含 OpenGL 上下文销毁时的资源清理，以及暂停绘制后恢复时的动画时间步长限制。

- Ubuntu 22.04 Desktop x86_64；
- X11 会话，或 Wayland 会话中的 XWayland；
- 可正常使用的 OpenGL 显卡驱动；
- 已安装并使用 Codex CLI、Codex 桌面端或 VS Code 中的 Codex，会话保存在 `~/.codex/sessions`。

不支持纯原生 Wayland 模式。Ubuntu Desktop 自带的系统图形库和显卡驱动属于操作系统前置环境，不随本包替换。

## 三个快捷入口

- `安装WhaleMaid.sh`：安装到当前用户目录、创建应用菜单入口、首次安装默认启用开机启动，并启动桌宠；
- `启动WhaleMaid.sh`：启动或唤醒已安装的桌宠；
- `卸载WhaleMaid.sh`：移除程序、应用菜单入口、自启动和 WhaleMaid 本地状态。

使用完整发布文件夹；若下载的是压缩包，先完整解压。然后在文件管理器中运行相应脚本；也可在此目录执行：

```bash
./安装WhaleMaid.sh
./启动WhaleMaid.sh
./卸载WhaleMaid.sh
```

若从不保留可执行权限的压缩格式解压，请先执行：

```bash
chmod +x ./*.sh ./scripts/*.sh
```

默认安装目录为 `~/.local/share/WhaleMaid`，日志目录为 `~/.local/state/WhaleMaid/logs`。安装后可以移动或删除解压目录；启动和卸载入口也会出现在桌面环境的应用菜单中。

WhaleMaid 读取本机 Codex 会话日志。近期目录快速发现之外，每 15 秒扫描全历史文件元数据，超过 5000 个文件时延长到 60 秒；首次恢复旧会话可能需要等待一个扫描周期。`CODEX_HOME` 可指定 Codex 数据目录。不上传提示词、回复或项目文件。

许可信息见 `LICENSE`、`NOTICE.md`、`ASSETS-LICENSE.md` 和 `licenses/`。
