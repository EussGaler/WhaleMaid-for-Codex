# WhaleMaid-for-Codex

WhaleMaid-for-Codex 是面向 Windows 和 Ubuntu Codex 环境的 Live2D 桌宠。角色会自动呼吸、眨眼并跟随鼠标视线，同时显示 Codex 当前的思考、工作、批准和任务结果状态。

本项目公开源码并允许非商业学习、修改和二次开发，但不允许未经授权的商业使用。它不是采用 OSI 认可许可证的开源软件。女仆鲸鱼人设来自 bilibili: [@ZipZipPipe](https://space.bilibili.com/4168597)。感谢 [@XYDSYZ](https://github.com/XYDSYZ) 的测试与修改意见。

~~至于为什么要让大肥鱼夺舍Codex，本来想做dsh的，但是涨价后完全用不起了！~~

## 功能

- 单击人物查看 Codex 剩余额度，再次单击或结果显示3秒后收起；拖动不触发查询，锁定后仍可单击；
- 蓝白色右键菜单与独立额度面板，不改变人物尺寸或原有状态卡队列；
- 原生 Live2D 模型渲染与物理效果；
- 眼球、头部和身体跟随鼠标；
- 自动呼吸与自然眨眼；
- 显示思考中、工作中、请求批准、任务完成和任务失败；
- 点击查询剩余 Codex 额度；
- 云朵状状态卡可显示在角色上方或左侧，随角色同比缩放且不会缩放或闪烁人物；
- 支持拖动、15%–200% 滑块缩放、锁定桌宠和清除提示；
- 自动记住上次退出时的窗口大小、位置、锁定状态和状态卡显示位置；
- 支持可关闭的开机启动、单实例运行和安全卸载；
- 本地读取 Codex 状态，但不会上传提示词、回复或文件内容。

### 效果预览

<img width="325" height="395" alt="演示图片" src="https://github.com/user-attachments/assets/f84eb989-fe84-4540-a71b-729bf3262278" />

https://github.com/user-attachments/assets/e47c77d5-10ef-469a-a449-9d0ef0f2bcd4

## 下载哪个版本

| 使用环境 | 下载文件 | 说明 |
| --- | --- | --- |
| Windows 10/11 x64 | `WhaleMaid-for-Codex-Windows-x64-v1.4.0.zip` | 完整解压后进入 `WhaleMaid` 文件夹，双击 `安装WhaleMaid.cmd`，无需安装开发环境 |
| Ubuntu 22.04 x86_64 | `WhaleMaid-for-Codex-Ubuntu-x64-v1.4.0` 文件夹 | 构建及默认自动测试通过，待手动验收；运行 `安装WhaleMaid.sh`，支持 X11/XWayland |
| 二次开发 | 当前仓库 v1.4.0 源码 | 同一套跨平台 C++/Qt 源码，可分别构建 Windows 与 Ubuntu 版本 |

### v1.4.0 更新与使用

- “关于”新增 **启用额度查询**，默认开启，关闭后单击人物不再打开面板或发起查询，重启后保留选择。
- 额度面板贴近人物的可见轮廓，标题、数值和进度条采用统一间距；显示和收起使用450毫秒淡入淡出，结果停留3秒后开始淡出。中文菜单使用随包附带的站酷快乐体，无需用户安装字体；小号日期及数字使用系统字体保证可读性。
- Windows 和 Ubuntu X11/XWayland 的鼠标响应区域根据模型实际透明度生成，并向内收缩约2个逻辑像素。透明背景可穿透点击到下方应用，人物显示不会被裁切；拖拽开始后保留拖拽捕获。轮廓每250毫秒更新一次，快速动画边缘可能有短暂偏差。Ubuntu 使用 X11 Shape 的输入区域，不裁切显示区域；原生 Wayland 不在支持范围内。
- 单击人物显示独立蓝白额度面板，再次单击关闭；有效结果或错误显示3秒后收起。查询最长12秒，成功数据缓存30秒。拖拽越过系统阈值后不会误触发查询，锁定只限制拖动。
- 通过本机 Codex app-server 的 `account/read` 与 `account/rateLimits/read` 读取数据，不创建聊天、不调用模型、不读取或记录登录令牌。额度查询需要 Codex 登录与网络；状态监听和模型动画仍独立工作。
- 按接口实际返回的窗口显示剩余百分比及本地重置时间，不强制两个窗口；API Key登录、未登录、无数据、查询失败分别提示。配色为蓝色，不代表读取DeepSeek余额。
- 自动寻找本机Codex程序；高级用户可通过`CODEX_CLI_PATH`指定路径，`CODEX_HOME`应与实际使用的账号/日志目录一致。不附带Node.js、Python或新的登录界面。
- 额度面板不进入任务状态队列；避开人物和状态卡，空间不足时隐藏额度面板，优先保护任务提示。开始拖拽时收起面板。
- 右键菜单采用圆角、蓝白配色、悬停高亮和蓝色滑块；保持原有功能顺序。
- 老会话不再受30天创建日期限制：保留近期目录快速发现，后台每15秒检查全历史文件元数据；超过5000个文件时延长为60秒，单次扫描未完成不会重复启动。已发现会话每250毫秒检查增量，文件大小未变不打开正文。首次恢复长期闲置会话可能延迟一个历史扫描周期。
- 历史扫描只读取路径、时间和大小，不全量读取聊天正文；旧历史完成通知不重放。仅覆盖本地实际写入会话日志的任务。

已生成 Ubuntu v1.4.0 测试版本，待用户手动验收；旧安装版本需要更新才能获得新功能。Ubuntu 已接入模型透明区域点击穿透，并统一气泡与人物的 X11 定位和堆叠方式。真实账号额度查询需手动验证。以下 v1.3.4 记录为历史说明。

### v1.3.4 更新

- 窗口固定左上角缩放；放大触及右边界时做最小位置校正，缩放上限受屏幕宽度限制。
- 窗口向左、右、上方最多移出自身尺寸的 2/3；向下最少保留顶部约 11.5% 高度（原底部保留高度的一半），边界随缩放同步变化。
- 保存显示屏内的相对位置，监听分辨率、显示屏拔插及可用区域变化；原屏幕不可用时恢复到主屏幕。
- 增加不抢焦点的窗口层级恢复，保留拖出屏幕、只露出头部的用法；退出全屏后重新提升人物和气泡窗口的层级。
- 增加透明人物窗口的重绘请求与 OpenGL 上下文销毁时的资源清理。
- 限制恢复绘制后单帧动画时间，避免长时间暂停对 Live2D 物理计算造成冲击。
- 全屏切换后模型消失的问题仍需在原先触发问题的应用上复现验证。

Ubuntu v1.3.4 包含以上位置与缩放修复。已有 Windows v1.3.4 二进制早于这些修复，需要用当前源码重新构建后才能包含它们。窗口层级恢复逻辑仅在 Windows 生效。

### 平台说明

Windows 版本支持 **Windows 10/11 x64**，可配合 **ChatGPT Work 或 VS Code 中的 Codex 插件**使用。

Ubuntu 版本支持 **Ubuntu 22.04 x86_64**，支持 **VS Code 中的 Codex 插件**，需要 X11 或 XWayland。纯原生 Wayland 暂不属于本版本的正式支持范围。

Windows 与 Ubuntu Release 都已经包含普通用户运行所需的 Qt、Live2D 运行资源和 WhaleMaid 程序，不需要另行安装 Qt、CMake 或编译器。Windows 包不能直接用于 Ubuntu，Ubuntu 包也不能直接用于 Windows。

## 系统要求

### Ubuntu Release

- Ubuntu 22.04 Desktop x86_64；
- X11，或 Wayland 会话中的 XWayland；
- 可用的 OpenGL 显卡驱动；
- Codex 会话保存在 `~/.codex/sessions`。

Ubuntu Release 已包含 Qt、Live2D Cubism Core 和运行资源。普通用户不需要安装 Qt、Cubism SDK、CMake 或编译器。纯原生 Wayland 不属于本版本的支持目标。

### Windows Release

- Windows 10 或 Windows 11，x64；
- 已安装并能正常使用 Codex 桌面应用或 VS Code 插件；
- Windows PowerShell；
- 可用的 OpenGL 显卡驱动。

Windows Release 已包含 Qt、Microsoft Visual C++ Runtime、Live2D 运行资源和 WhaleMaid 程序。普通用户无需另行安装开发环境。

## Ubuntu 安装

1. 从 GitHub Releases 下载 `WhaleMaid-for-Codex-Ubuntu-x64-v1.3.4.tar.gz`；
2. 完整解压并运行 `安装WhaleMaid.sh`；
3. 使用 `启动WhaleMaid.sh` 手动启动，使用 `卸载WhaleMaid.sh` 安全卸载。

默认安装位置为 `~/.local/share/WhaleMaid`。首次安装默认启用开机启动，之后可以在“关于”窗口中关闭；更新时保留已有选择。Linux 不使用早期 Windows Hook，而是直接监听 `~/.codex/sessions` 会话文件。旧版仅发现最近30天的目录；当前v1.4.0源码增加全历史后台发现，Ubuntu需重新构建才能获得此功能。

Ubuntu 版与 Windows 版共用 Live2D 渲染、鼠标视线跟随、状态卡、窗口偏好和 Codex 会话监听逻辑。平台差异主要集中在安装脚本、开机启动方式、单实例通信和状态文件位置。Ubuntu 支持目标是 Ubuntu 22.04 x86_64；其他发行版或纯原生 Wayland 环境尚未作为正式支持范围。

## Windows 安装

1. 从 GitHub Releases 下载 `WhaleMaid-for-Codex-Windows-x64-vX.Y.Z.zip`。
2. 将 ZIP 完整解压到普通文件夹。不要在压缩包预览窗口中直接运行。
3. 双击 **`安装WhaleMaid.cmd`**。
4. 等待窗口显示 `SUCCESS - WhaleMaid installation completed.`。
5. 阅读结果后，点击窗口右上角 `×` 手动关闭。
6. 回到 Codex 正常使用，无需重启 Codex 或创建专用对话。

安装程序会：

- 将完整运行程序复制到当前用户的本地程序目录；
- 将 WhaleMaid 状态 Hooks 合并到现有 Codex 配置，并保留其他 Hooks；
- 首次安装默认开启开机启动，更新时保留用户已有选择；
- 启动桌宠。

默认安装位置：

```text
C:\Users\你的用户名\AppData\Local\Programs\WhaleMaid\app
```

安装日志：

```text
C:\Users\你的用户名\AppData\Local\WhaleMaid\logs\installer.log
```

## 安装包与已安装程序

解压后的文件夹是安装介质；`AppData\Local\Programs\WhaleMaid` 中的是正式运行副本。两处包含重复的 `app` 文件是正常现象。

Codex Hooks、开机启动和日常运行均指向正式安装目录。因此移动或删除解压目录不会影响已经安装的桌宠，但会同时删除启动和卸载 CMD；需要时可以重新下载 Release 包。

## 使用

安装后 WhaleMaid 会随 Windows 登录自动启动。手动退出后，可双击 Release 包中的 **`启动WhaleMaid.cmd`** 重新启动。重复启动不会产生多个桌宠实例。

右键角色可以：

- 使用 15%–200% 滑块调整窗口大小；
- 在“显示位置”中选择状态卡显示在角色“上方”或“左侧”；
- 锁定或解锁桌宠；
- 清除全部状态提示；
- 查看关于信息；
- 退出 WhaleMaid。

选择右键菜单中的 **“关于”**，可以使用 **“开机时自动启动 WhaleMaid”** 复选框。修改会立即生效，安装新版本时会保留用户的选择。

空闲时角色头上不显示状态卡。普通状态会在后续状态出现后淡出；“请求批准”“任务完成”和“任务失败”需要点击卡片右上角 `×`，或使用右键菜单中的“清除提示”。

每次主任务只会显示一次“任务完成”或“任务失败”。Codex 内部用于审批检查的 guardian 子任务不会生成完成提示；每次实际出现的权限确认界面都会显示“请求批准”。

## 更新

1. 下载并完整解压新版本；
2. 双击新版 `安装WhaleMaid.cmd`；
3. 安装程序会关闭旧进程、替换运行文件并更新 WhaleMaid 自己的 Hooks；
4. 其他 Codex Hooks 和设置会被保留。

## 卸载

1. 双击 **`卸载WhaleMaid.cmd`**；
2. 按 `Y` 确认；
3. 等待窗口显示卸载成功；
4. 点击窗口右上角 `×` 手动关闭。

卸载程序只移除 WhaleMaid 程序、开机启动项和 WhaleMaid 自己的 Hooks。修改 Hooks 前会生成带时间戳的配置备份。

## 隐私

- WhaleMaid 与状态桥接仅在本机通信；
- 程序只处理任务生命周期、状态类型和任务标识；
- 不会将提示词、回复、工具参数、密钥或文件内容发送到网络；
- 安装和卸载会保留用户原有的其他 Codex Hooks。

## 源码构建

普通用户不需要执行本节。

Windows 构建环境：

- Visual Studio 2022，包含“使用 C++ 的桌面开发”；
- CMake 3.24 或更高版本；
- Qt 6.7.x MSVC 64-bit，包含 Widgets、OpenGL、Network 和 Test；
- Live2D Cubism SDK for Native 5-r.5；
- 已获授权的 WhaleMaid Live2D 模型资源。

```powershell
cmake -S .\src\desktop-app -B .\build -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH="D:\Qt\6.7.2\msvc2019_64" `
  -DWHALE_LIVE2D_SDK_ROOT="D:\SDK\CubismSdkForNative-5-r.5"

cmake --build .\build
ctest --test-dir .\build --output-on-failure
```

Ubuntu 22.04 开发构建环境：Qt 6.11.2 GCC x86_64、CMake、Ninja、OpenGL 开发包，以及 Cubism SDK for Native。示例：

```bash
cmake -S src/desktop-app -B src/desktop-app/build -G Ninja \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DCMAKE_PREFIX_PATH="$HOME/Qt/6.11.2/gcc_64" \
  -DWHALE_LIVE2D_SDK_ROOT=/path/to/CubismSdkForNative-5-r.5
cmake --build src/desktop-app/build --parallel
ctest --test-dir src/desktop-app/build --output-on-failure
```

生成 Ubuntu Release：

```bash
./packaging/linux/build-release.sh \
  "$HOME/Qt/6.11.2/gcc_64" \
  "$PWD/src/desktop-app/build"
```

源码仓库不包含 Qt、Live2D Cubism SDK/Core 或未确认可再分发的角色资源。Windows Release 则面向普通用户提供已经部署的运行包。

## 项目结构

源码仓库：

```text
src\desktop-app\          C++、Qt 与 Live2D 集成源码
packaging\windows\        Windows 安装、启动和卸载脚本
packaging/linux/           Ubuntu 安装、启动、卸载与发布构建脚本
README.md                  项目说明
LICENSE                    许可证
```

GitHub Release 压缩包：

```text
app\                       已部署的 Windows 运行程序
scripts\                   PowerShell 安装脚本
安装WhaleMaid.cmd           安装入口
启动WhaleMaid.cmd           启动入口
卸载WhaleMaid.cmd           卸载入口
README.md
LICENSE
```

## 许可

WhaleMaid 采用分层授权：

- 原创程序代码采用 PolyForm Noncommercial License 1.0.0，允许非商业使用、修改和分发；
- Live2D 角色、纹理和美术素材采用 CC BY-NC-SA 4.0，允许署名的非商业二次创作，并要求以相同方式共享；
- Qt、Live2D Cubism SDK/Core、Microsoft Runtime 等第三方组件继续遵循各自许可证。

“商业使用”包括但不限于销售软件或衍生版本、收费分发、集成到收费产品或服务，以及以预期商业应用为目的的使用。
