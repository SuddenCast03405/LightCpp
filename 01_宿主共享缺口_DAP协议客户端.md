## 八、宿主共享缺口(非插件,单列)

| 项 | 状态 | 影响 |
|---|---|---|
| DAP 协议客户端 | ✅ 已实现(`DapProtocol` 负责 Content-Length 分帧/解析,`DebuggerController` 负责 initialize/launch/attach 与请求-响应路由,`DebugInspector` 通过 DAP 请求读取线程/栈/作用域/变量/寄存器/求值;支持 stdio 与 TCP 传输,插件通过 `DebuggerSupportProvider` 声明 `protocolKind`、传输方式与 launch 默认字段;支持适配器反向请求 `startDebugging`,按 js-debug 的父子会话模型建立第二条连接并把检查请求转到目标会话) | 第一节 js/ts/python(以及 Go/Delve)调试的根因已消除;debugpy、Delve、js-debug 均已用真实适配器本地验证 |

**宿主:0 项。**

---
