| gdb | 专用参数设置页(启动参数/符号路径/环境/pretty 开关)✅ | 1 |
| lldb | 同上 ✅ | 1 |
| cdb | 同上 ✅（pretty 开关置灰，cdb 走 natvis） | 1 |

> 实现位置：设置对话框「Debugger」页（`SettingsDialog::buildDebuggerPage`）按后端切换
> `preferences.json` 的 `debugger.gdb` / `debugger.lldb` / `debugger.cdb`；映射逻辑在
> `src/LightCppApp/Source/Debug/DebuggerSettings.cpp`，启动/附加前由
> `MainWindow::applyDebuggerUserSettings` 推入 `DebuggerController`。
> 测试：`tests/LightCppAppTests/DebuggerSettingsTests.cpp`、`DebuggerControllerTests.cpp`、
> `SettingsDialogTests.cpp`、`tests/LightCppSettingsTests/SettingsTests.cpp`。
> 三后端的参数/环境/符号命令**尚未在真机 GDB / LLDB / cdb 上联调**（离线测试用虚假调试器验证）。
> ⚠️ gdb/lldb/cdb 各 1 项:断点高级功能与 8 页签视图**真机联调验证未完成**(代码已接线)。
> 已实现(不计):条件/日志/忽略次数/一次性/函数/地址/内存断点、进程附加/core/远程(gdbserver)、暂停(exec-interrupt)、8 页签视图。

**调试器域合计:符号层 19 + 设置页 3 + vs-debugger 1 = 23 项。**

---
