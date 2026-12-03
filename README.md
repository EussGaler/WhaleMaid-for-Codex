# WhaleMaid-for-Codex

面向 Codex 的 Live2D 桌宠，支持 Windows 与 Ubuntu。角色会自动呼吸、眨眼并跟随鼠标，同时通过云朵气泡显示思考、工作、请求批准和任务结果。

**[下载 Windows v1.5.0](https://github.com/EussGaler/WhaleMaid-for-Codex/releases/download/v1.5.0/WhaleMaid-for-Codex-Windows-x64-v1.5.0-Setup.exe)** · **[全部版本](https://github.com/EussGaler/WhaleMaid-for-Codex/releases)**

## 效果预览

<img width="325" height="395" alt="WhaleMaid 桌宠与 Codex 状态气泡演示" src="https://github.com/user-attachments/assets/f84eb989-fe84-4540-a71b-729bf3262278" />

[观看演示视频](https://github.com/user-attachments/assets/e47c77d5-10ef-469a-a449-9d0ef0f2bcd4)

## 功能

- 原生 Live2D 渲染与物理效果，支持自动呼吸、自然眨眼和鼠标视线跟随。
- 显示“思考中”“工作中”“请求批准”“任务完成”“任务失败”，空闲时不常驻提示。
- 云朵气泡支持上方、左侧两种位置；保留状态队列、淡出、关闭按钮及“清除提示”。任务恢复思考或工作时，前一轮批准和结果提示自动淡出。
- 单击人物查看 Codex 剩余额度；再次单击或结果显示 3 秒后收起，拖动不会误触发查询。
- 支持拖动、锁定、15%–200% 滑块缩放，并记住窗口大小、位置和显示偏好。缩放上限同时受当前屏幕宽度限制。
- 鼠标响应区域按角色轮廓生成，透明区域可点击穿透到下方应用。
- 支持可关闭的开机启动、单实例运行；Windows v1.5.0 新增系统托盘与图形安装、卸载。

## 下载与兼容性

| 平台 | 推荐下载 | 要求 |
| --- | --- | --- |
| Windows | [v1.5.0 Setup.exe](https://github.com/EussGaler/WhaleMaid-for-Codex/releases/download/v1.5.0/WhaleMaid-for-Codex-Windows-x64-v1.5.0-Setup.exe) | Windows 10/11 x64、Windows PowerShell、可用的 OpenGL 显卡驱动 |
| Ubuntu | [v1.4.0 tar.gz](https://github.com/EussGaler/WhaleMaid-for-Codex/releases/download/v1.4.0/WhaleMaid-for-Codex-Ubuntu-x64-v1.4.0.tar.gz) | Ubuntu 22.04 x86_64，X11 或 XWayland、可用的 OpenGL 显卡驱动 |

Release 已包含 Qt 和 Live2D 等运行资源，普通用户无需安装 Qt、CMake、Python 或编译器。两种平台的安装包不能混用。

状态显示需要本机 Codex 桌面应用或 VS Code Codex 插件写入会话日志。额度查询还需要 Codex 登录及可用网络；使用 API Key 登录时可能没有订阅额度数据。

**本次 v1.5.0 仅发布 Windows 安装包。** Ubuntu 继续使用 v1.4.0，本次未重新构建或验证 Ubuntu；原生 Wayland 暂不在支持范围内。

## Windows 安装与使用

1. 下载并运行 `WhaleMaid-for-Codex-Windows-x64-v1.5.0-Setup.exe`。
2. 按图形向导完成安装，可选择创建桌面快捷方式。
3. 从开始菜单或桌面快捷方式启动。重复启动会恢复已有实例。

默认安装目录为 `%LOCALAPPDATA%\Programs\WhaleMaid`。更新时直接运行新版安装包，无需先卸载；窗口偏好和已有开机启动选择会保留。

### 托盘与右键菜单

- **隐藏到托盘**：右键人物选择此项，或关闭人物窗口。人物、气泡和额度面板一同收起，暂停动画与轮廓采样，Codex 状态监听继续运行。
- **显示桌宠**：双击托盘图标，或选择托盘菜单中的“显示桌宠”。托盘图标可能位于任务栏的“显示隐藏的图标”区域。
- **关于**：保留原有页面，可切换开机启动与“启用额度查询”，重启后保留选择。
- **退出**：彻底结束程序；再次使用时从快捷方式启动。隐藏到托盘与退出是两种不同操作。

隐藏期间不会累计气泡，恢复时仅展示当前仍有效的思考、工作或批准状态。人物右键菜单还可调整缩放、状态卡位置、锁定桌宠和清除提示。

桌面、程序、安装和卸载入口使用 Q 版眨眼托腮人物图标，托盘使用简化圆脸图标；中文字体随包提供，无需另行安装。

### 卸载

可从以下任一入口卸载：

- Windows“设置 → 应用 → 已安装的应用”；
- 开始菜单中的“卸载 WhaleMaid-for-Codex”；
- 安装目录中的 `uninstall.exe`。

卸载会移除程序、窗口偏好、自启动项及 WhaleMaid 自己的 Codex hooks，保留其他 hooks。修改 hooks 前会保存配置备份。安装目录下的 `uninstaller` 文件夹属于卸载程序，请勿单独删除。

安装和卸载日志位于 `%LOCALAPPDATA%\WhaleMaid\logs`。安装包尚未进行代码签名，Windows 可能显示未知发布者提示。

## Ubuntu 安装

1. 下载并完整解压 Ubuntu 的 `tar.gz` 包。
2. 运行 `安装WhaleMaid.sh`。
3. 日常启动使用 `启动WhaleMaid.sh`，卸载使用 `卸载WhaleMaid.sh`。

默认安装目录为 `~/.local/share/WhaleMaid`。首次安装默认启用开机启动，之后可在“关于”中关闭；升级保留已有选择。Ubuntu 主要通过 `~/.codex/sessions` 监听状态，具体功能以对应版本的 Release 说明为准。

## v1.5.0 更新

- Windows 改为图形安装向导，加入开始菜单、可选桌面快捷方式及标准卸载入口，提供 `uninstall.exe`。
- 新增系统托盘、双击恢复和明确的隐藏／退出操作；隐藏期间暂停模型绘制，保留状态监听。
- 更新桌面和托盘 Q 版图标，提供多尺寸 ICO，并减少透明留白以提高小尺寸辨识度。
- 修复中文 MSVC 编译输出导致的 Ninja 头文件依赖识别异常，解决增量构建可能产生的启动堆损坏。
- 修复安装脚本创建已有注册表项时可能重置偏好的问题，升级保留窗口设置和关闭自启动的选择。
- 补充纹理分配／上传失败及 OpenGL 资源异常处理。驱动返回内存不足或上下文丢失时暂停绘制，必要时重新启动桌宠。

此前发生在 NVIDIA OpenGL 驱动内的偶发访问异常尚未确定唯一根因，不能保证本版本彻底消除该问题。Codex 日志格式可能随版本变化；如状态无法同步，请附上桌宠版本、系统、Codex 使用方式和复现步骤反馈。

## 状态与隐私

状态显示依赖本机会话日志和可用的桌面端日志／hooks。历史会话通过近期目录快速发现和后台历史扫描接入，不全量重放旧完成通知；首次恢复长期闲置会话可能有一个扫描周期的延迟。

桌宠不会将提示词、回复、工具参数、密钥或文件内容上传到网络。额度查询通过本机 Codex app-server 读取账号额度，不创建聊天或调用模型；安装和卸载会修改本地 WhaleMaid 接入配置。

高级用户可通过 `CODEX_CLI_PATH` 指定 Codex 程序，通过 `CODEX_HOME` 指定实际使用的会话目录。

## 源码构建

普通用户直接下载 Release。开发需要 C++20、CMake 3.24+、Qt 6.7+（Widgets、OpenGLWidgets、OpenGL、Network、Test）、Cubism SDK for Native，以及获得使用授权的模型和字体等资源。

在 Visual Studio 的 x64 开发者终端中构建 Windows 版：

```powershell
cmake -S src/desktop-app -B build -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH="D:\Qt\6.7.2\msvc2019_64" `
  -DWHALE_LIVE2D_SDK_ROOT="D:\SDK\CubismSdkForNative-5-r.5"
cmake --build build
ctest --test-dir build --output-on-failure
```

运行资源放在 `src/desktop-app/assets/` 和 `src/desktop-app/Resources/WhaleMaid/`；Cubism SDK 与 Qt 不包含在源码仓库中。源码构建不等于完整运行包，发布前还需部署 Qt DLL、插件、模型和着色器资源。

- [应用构建说明](src/desktop-app/README.md)
- [Windows 图形安装包构建](packaging/windows/installer/BUILD.md)
- [Ubuntu 构建与打包](packaging/linux/BUILD.md)

```text
src/desktop-app/           Qt / C++ 与 Live2D 集成源码、应用图标、测试
packaging/windows/        Windows 接入脚本与 Inno Setup 安装包工程
packaging/linux/          Ubuntu 安装脚本与发布构建脚本
```

## 作者与许可

作者：[EussGaler](https://github.com/EussGaler) · [个人主页](https://eussgaler.github.io/eussgaler-notes/)

女仆鲸鱼人设来自 bilibili [@ZipZipPipe](https://space.bilibili.com/4168597)，感谢 [@XYDSYZ](https://github.com/XYDSYZ) 的测试与修改意见。

原创代码采用 [PolyForm Noncommercial License 1.0.0](LICENSE)，允许非商业使用、修改和分发；角色、纹理与美术素材采用 CC BY-NC-SA 4.0。商业使用须另行取得授权。Qt、Live2D 等第三方组件遵循各自许可证。本项目是公开源码的非商业项目，不属于 OSI 定义的开源软件。
