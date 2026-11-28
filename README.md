# Qt 拾色器

基于 Qt 6 Widgets 和 C++ 的 Windows 桌面拾色器，功能与紧凑布局参考 [Colorpicker 2.3.0](https://github.com/Toinane/colorpicker/tree/2.3.0)。

## 用 Qt Creator 打开

在 Qt Creator 中打开本目录的 `CMakeLists.txt`，选择 Qt 6.11.1 LLVM-MinGW 桌面 Kit，然后构建并运行 `ColorPicker`。

## 一键构建和打包

双击 `package.bat`。脚本会构建程序，在 `dist/ColorPicker` 中收集所需的 Qt DLL、Windows 平台插件和 LLVM-MinGW 运行库，并生成 `dist/ColorPicker-win64.zip`。可解压 ZIP 后运行其中的 `ColorPicker.exe`。

脚本默认使用 `D:\qt\6.11.1\llvm-mingw_64` 和 `D:\qt\Tools`。如果 Qt 安装在其他位置，可在运行前设置 `QT_ROOT`、`QT_TOOLS` 和 `LLVM_ROOT` 环境变量。脚本会临时映射一个可用的盘符来处理项目的中文路径，结束时移除映射。

## Windows x64 单文件版

用 MinGW-w64 13.1 和静态 Qt 6 SDK 执行 `package-static.ps1`，生成 `dist/ColorPicker-static-win64.exe`。EXE 内置 Qt Widgets、Windows 平台插件和编译器运行库，直接运行即可。

```powershell
.\package-static.ps1 -RunTests
.\package-static.ps1 -QtRoot 'D:\qt-static' -RunTests
.\package-static.ps1 -UpxPath 'D:\tools\upx.exe' -RunTests
```

默认 SDK 位置是 `build-qt-static/install`。脚本会检查 EXE 的 DLL 导入表。`-RunTests` 会在移除 Qt 和 MinGW 搜索路径后运行回归。

传入 [UPX](https://upx.github.io/) 的路径时，脚本同时生成可直接运行的 `dist/ColorPicker-static-win64-compressed.exe`，并校验压缩内容的完整性。

准备静态 SDK 时，使用同一套 MinGW 编译 [Qt Base 6.11.1 源码](https://download.qt.io/official_releases/qt/6.11/6.11.1/submodules/)，CMake 配置使用 `-DBUILD_SHARED_LIBS=OFF -DCMAKE_BUILD_TYPE=MinSizeRel -DFEATURE_optimize_size=ON`。可用 `-DINPUT_opengl=no` 关闭 OpenGL，也可关闭 Vulkan、SQL 和打印支持。关闭 Qt Network 时同时关闭 `windeployqt` 功能。Windows 字体组件保留默认配置。配置、构建、安装可参照 [Qt for Windows 源码构建文档](https://doc.qt.io/qt-6.11/windows-building.html)。

静态版 EXE 的体积包含内置运行库。对外分发需遵循所采用的 [Qt 许可证](https://www.qt.io/development/open-source-lgpl-obligations)。

## 功能

- 拖动 RGB 滑块或直接编辑 RGB、HEX 色值。HEX 旁的按钮可复制当前色值。
- 屏幕拾色时，放大镜显示光标附近的像素和 HEX 色值。左键或 Enter 选色，右键或 Esc 取消。在设置中可控制主窗口的实时颜色预览。
- 点击色阶按钮查看色相、自然色和明暗三排色块，点击色块应用颜色。
- 收藏本支持新建、重命名、删除分类，以及添加、复制和移除色块。点击色块即可应用，`Ctrl+S` 将当前颜色保存到所选分类。旧版收藏会载入「收藏」分类。
- 右键主窗口可以切换专注模式、读取剪贴板中的 HEX 或 RGB、生成随机颜色、反色或复制色值。在设置中可勾选、排序工具栏按钮及调整窗口按钮的位置和样式。
- 主窗口关闭后继续在系统托盘运行，单击托盘图标恢复窗口。右键菜单可取色、复制当前 HEX、打开收藏本及退出。
- Windows 同一会话内只运行一个拾色器实例。再次打开会唤回已有窗口。

### 全局快捷键

把鼠标指向颜色，按取色键保存到对应颜色槽。切换到需要输入色值的窗口，按同一槽的粘贴键即可输入 HEX 色值（如 `#12AB34`）。关闭主窗口到托盘后也可使用。

| 颜色槽 | 取色键 | 粘贴键 |
| --- | --- | --- |
| 1 | Ctrl+Alt+1 | Ctrl+Alt+Shift+1 |
| 2 | Ctrl+Alt+2 | Ctrl+Alt+Shift+2 |
| 3 | Ctrl+Alt+3 | Ctrl+Alt+Shift+3 |

按 Ctrl+Alt+Space 可从其他应用呼出拾色器。在「设置 → 快捷键」可以查看各槽色值，修改全局和应用内的每组快捷键，清空输入框即可停用对应按键。颜色槽会跨重启保留。粘贴会把对应色值放进剪贴板。如果目标窗口切换或 Windows 拒绝输入，可手动按 Ctrl+V。

### 主窗口快捷键

| 快捷键 | 操作 |
| --- | --- |
| `Ctrl+P` | 屏幕拾色 |
| `Ctrl+F` | 切换置顶 |
| `Ctrl+T` | 切换色阶 |
| `Ctrl+Shift+F` | 切换专注模式 |
| `Ctrl+Shift+B` | 打开颜色收藏本 |
| `Ctrl+S` | 收藏当前色 |
| `Ctrl+W` / `Ctrl+Shift+W` | 复制 HEX / RGB |
| `Ctrl+Shift+V` | 读取剪贴板颜色 |
| `Ctrl+M` / `Ctrl+N` | 随机颜色 / 反色 |
| `Ctrl+,` | 打开设置 |

## 拾色性能诊断

Windows 回归测试可以输出拾色启动耗时。启用 `COLORPICKER_BUILD_TESTS` 并完成构建后，在测试目录运行：

```powershell
$env:QT_LOGGING_RULES = 'colorpicker.performance.debug=true'
$env:QT_FORCE_STDERR_LOGGING = '1'
ctest --verbose
```

`picker_startup` 每次拾色输出一行：`delay_ms` 是计划等待，`wait_ms` 是截屏前实际耗时，`capture_ms` 是所有屏幕截图用时，`first_paint_ms` 是从触发到 Qt 完成遮罩首次绘制的耗时，不包含系统合成器最终呈现。日志默认关闭。
