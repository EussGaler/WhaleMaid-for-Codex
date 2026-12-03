# Windows 安装包构建

先使用 Qt 6.7+、MSVC、Cubism SDK 编译 `src/desktop-app`。除桌宠和 Hook 外，构建会生成无 Qt 依赖的 `uninstall.exe` 启动器。

准备 Payload 目录：`app/` 存放部署过 Qt DLL、插件、字体、模型与着色器的桌宠程序；`scripts/` 使用 `packaging/windows/scripts`；根目录放构建得到的 `uninstall.exe`。

安装 Inno Setup 6，然后运行：

```powershell
.\build-installer.ps1 -Payload "D:\release\WhaleMaid" -Output "D:\release"
```

编译器装在其他位置时使用 `-Compiler` 指定 ISCC.exe。中文语言文件随源码提供。普通用户不需要安装 Inno Setup。

安装器负责复制文件、生成 Windows 卸载注册项和快捷方式；PowerShell 脚本以 `-IntegrationOnly` 接入或清理 Codex、自启动与窗口偏好。确认卸载后才执行清理。安装目录的 `uninstall.exe` 打开 `uninstaller/unins000.exe`，后者和 `.dat` 文件由 Inno Setup 安装时生成，不能从安装目录中单独删掉。

升级沿用固定 AppId 与安装目录，保留已存在的偏好、自启动选择和其他 Run 项。脚本只在注册表项不存在时创建，避免 `New-Item -Force` 重置已有项。

测试安装可向 ISCC 传入 `/DInstallerTest` 使用独立 AppId，配合 `WHALEMAID_TEST_SETTINGS_KEY`、`WHALEMAID_TEST_RUN_KEY` 和 `WHALEMAID_TEST_IPC_NAME` 隔离注册表与 IPC。正常发行不要传测试参数。
