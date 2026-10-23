# Ubuntu 1.4.0 构建

使用 Qt 6.11.2 GCC x86_64、CMake 3.24+、Ninja 和 Cubism Native SDK。在工作区根目录执行，SDK 路径请替换为实际位置：

X11 输入穿透还需要 `libx11-dev`、`libxext-dev`；真实鼠标回归测试需要 `libxtst6`。这些开发头文件不需要安装到最终用户电脑上。

```bash
"$HOME/Qt/Tools/CMake/bin/cmake" -S github-source/src/desktop-app -B cache/ubuntu-gcc -G Ninja \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DCMAKE_PREFIX_PATH="$HOME/Qt/6.11.2/gcc_64" \
  -DWHALE_LIVE2D_SDK_ROOT=/path/to/CubismSdkForNative \
  -DWHALE_BUILD_GUI_TESTS=ON
"$HOME/Qt/Tools/CMake/bin/cmake" --build cache/ubuntu-gcc --parallel 6
```

图形测试需要运行中的 X11/XWayland 显示服务；为验证 Live2D 同时将授权运行资源 `Resources/`、`assets/` 放到构建目录，SDK 的 `Framework/src/Rendering/OpenGL/Shaders/Standard/` 内容放到构建目录 `FrameworkShaders/`。

```bash
QT_QPA_PLATFORM=xcb "$HOME/Qt/Tools/CMake/bin/ctest" --test-dir cache/ubuntu-gcc --output-on-failure
WHALE_LIVE2D_SDK_ROOT=/path/to/CubismSdkForNative \
WHALE_RUNTIME_APP="$PWD/releases/windows/WhaleMaid-for-Codex-Windows-x64-v1.4.0/WhaleMaid/app" \
bash github-source/packaging/linux/build-release.sh \
  "$HOME/Qt/6.11.2/gcc_64" "$PWD/cache/ubuntu-gcc" \
  "$PWD/releases/ubuntu/WhaleMaid-for-Codex-Ubuntu-x64-v1.4.0"
```

资源通过 `WHALE_RUNTIME_APP` 指定；只复制模型、纹理和字体，不复制 Windows 二进制。SDK 和运行资源无需放入 GitHub 源码目录。

测试覆盖连续缩小的固定左上角、菜单滑块的计时器路径、左右上边界与底部越界、相对位置映射、原屏幕不存在时的位置恢复。Windows 显示器切换和不同 DPI 的实机行为仍需在 Windows 重新构建后验证。

Linux 图形测试还通过 XTest 发送真实鼠标事件，验证透明区域点击下层窗口、人物单击、拖拽捕获、30%/75%/100% 缩放下的气泡定位及关闭按钮、思考气泡跟随和多通知逐个关闭，并确认显示区域未被裁切。测试会短暂移动鼠标，请等待结束后再操作桌面。可在构建目录额外执行 `QT_QPA_PLATFORM=xcb QT_SCALE_FACTOR=2 ./WhaleMaidGeometryTests nativeInputAndNotices` 检查高 DPI 坐标转换。
