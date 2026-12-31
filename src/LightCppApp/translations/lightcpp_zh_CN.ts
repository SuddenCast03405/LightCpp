<?xml version="1.0" encoding="utf-8"?>
<!DOCTYPE TS>
<TS version="2.1" language="zh_CN">
<context>
    <name>AnalysisPanel</name>
    <message>
        <location filename="../Source/AnalysisPanel.cpp" line="+45"/>
        <source>%1 is not installed; skipped.</source>
        <translation>%1 未安装，已跳过。</translation>
    </message>
    <message>
        <location line="+13"/>
        <source>Cppcheck</source>
        <translation>Cppcheck</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>clang-tidy</source>
        <translation>clang-tidy</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>scan-build</source>
        <translation>scan-build</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Clang Static Analyzer, driven through the build (needs a build command)</source>
        <translation>Clang 静态分析器，通过构建系统驱动（需要构建命令）</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>PVS-Studio</source>
        <translation>PVS-Studio</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Analyse a build log produced by pvs-studio-analyzer</source>
        <translation>分析 pvs-studio-analyzer 生成的构建日志</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Coverity</source>
        <translation>Coverity</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>cov-build + cov-analyze + cov-format-errors --csv-output</source>
        <translation>cov-build + cov-analyze + cov-format-errors --csv-output</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Complexity (local)</source>
        <translation>复杂度（本地）</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Analyse</source>
        <translation>分析</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Stop</source>
        <translation>停止</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>All findings</source>
        <translation>所有发现</translation>
    </message>
    <message>
        <location line="+27"/>
        <source>clang-tidy checks:</source>
        <translation>clang-tidy 检查项：</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>Write .clang-tidy...</source>
        <translation>写入 .clang-tidy...</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Write the selected rule set into the project so every tool and editor agrees with this panel</source>
        <translation>将所选规则集写入项目，使所有工具和编辑器与本面板保持一致</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Open a project first: the file belongs at its root.</source>
        <translation>请先打开项目：该文件应位于项目根目录。</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>Overwrite .clang-tidy?</source>
        <translation>覆盖 .clang-tidy？</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>%1 already exists. Replace it with the %2 rule set?</source>
        <translation>%1 已存在。要替换为 %2 规则集吗？</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Cannot write %1</source>
        <translation>无法写入 %1</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>Wrote %1</source>
        <translation>已写入 %1</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>Build command:</source>
        <translation>构建命令：</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>cmake --build build   (used by scan-build)</source>
        <translation>cmake --build build   （供 scan-build 使用）</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Message</source>
        <translation>消息</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Category</source>
        <translation>类别</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Tool</source>
        <translation>工具</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Location</source>
        <translation>位置</translation>
    </message>
    <message>
        <location line="+20"/>
        <source>No analysis yet.</source>
        <translation>尚未分析。</translation>
    </message>
    <message>
        <location line="+20"/>
        <source>%1 source file(s) in %2</source>
        <translation>在 %2 中有 %1 个源文件</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>(no project)</source>
        <translation>（无项目）</translation>
    </message>
    <message>
        <location line="+75"/>
        <source>cppcheck not found on PATH; skipped.</source>
        <translation>PATH 中未找到 cppcheck，已跳过。</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>$ cppcheck %1</source>
        <translation>$ cppcheck %1</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>clang-tidy not found; skipped.</source>
        <translation>未找到 clang-tidy，已跳过。</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>$ clang-tidy %1</source>
        <translation>$ clang-tidy %1</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>scan-build not found; skipped.</source>
        <translation>未找到 scan-build，已跳过。</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>scan-build needs a build command; skipped.</source>
        <translation>scan-build 需要构建命令，已跳过。</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>$ scan-build %1</source>
        <translation>$ scan-build %1</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>PVS-Studio not found; skipped.</source>
        <translation>未找到 PVS-Studio，已跳过。</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>PVS-Studio: %1 does not exist. Create it with `pvs-studio-analyzer trace -- &lt;build command&gt;` first.</source>
        <translation>PVS-Studio：%1 不存在。请先使用 `pvs-studio-analyzer trace -- &lt;构建命令&gt;` 创建它。</translation>
    </message>
    <message>
        <location line="+10"/>
        <source>$ pvs-studio-analyzer %1</source>
        <translation>$ pvs-studio-analyzer %1</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Coverity not found; skipped.</source>
        <translation>未找到 Coverity，已跳过。</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>Coverity needs a build command; skipped.</source>
        <translation>Coverity 需要构建命令，已跳过。</translation>
    </message>
    <message>
        <location line="+14"/>
        <source>$ %1</source>
        <translation>$ %1</translation>
    </message>
</context>
<context>
    <name>CommandPalette</name>
    <message>
        <location filename="../Source/CommandPalette.cpp" line="+63"/>
        <source>Command Palette</source>
        <translation>命令面板</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>Type a command…</source>
        <translation>输入命令…</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Enter runs the selection · Esc closes</source>
        <translation>回车运行所选命令 · Esc 关闭</translation>
    </message>
</context>
<context>
    <name>DebugViewsPanel</name>
    <message>
        <location filename="../Source/DebugViewsPanel.cpp" line="+102"/>
        <source>Locals</source>
        <translation>局部变量</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Watch</source>
        <translation>监视</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Stack</source>
        <translation>调用栈</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Threads</source>
        <translation>线程</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Registers</source>
        <translation>寄存器</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Memory</source>
        <translation>内存</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Code</source>
        <translation>代码</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Breakpoints</source>
        <translation>断点</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>No session.</source>
        <translation>无会话。</translation>
    </message>
    <message>
        <location line="+14"/>
        <location line="+112"/>
        <source>Name</source>
        <translation>名称</translation>
    </message>
    <message>
        <location line="-112"/>
        <location line="+40"/>
        <location line="+90"/>
        <source>Value</source>
        <translation>值</translation>
    </message>
    <message>
        <location line="-130"/>
        <location line="+40"/>
        <source>Type</source>
        <translation>类型</translation>
    </message>
    <message>
        <location line="-33"/>
        <source>Evaluate expression…</source>
        <translation>计算表达式…</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Evaluate</source>
        <translation>计算</translation>
    </message>
    <message>
        <location line="+32"/>
        <source>Expression</source>
        <translation>表达式</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>Watch expression (e.g. *ptr, vec)</source>
        <translation>监视表达式（例如 *ptr, vec）</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Add</source>
        <translation>添加</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Remove</source>
        <translation>移除</translation>
    </message>
    <message>
        <location line="+38"/>
        <location line="+86"/>
        <location line="+305"/>
        <source>Function</source>
        <translation>函数</translation>
    </message>
    <message>
        <location line="-391"/>
        <location line="+409"/>
        <source>Location</source>
        <translation>位置</translation>
    </message>
    <message>
        <location line="-409"/>
        <location line="+39"/>
        <source>#</source>
        <translation>#</translation>
    </message>
    <message>
        <location line="-18"/>
        <source>Id</source>
        <translation>ID</translation>
    </message>
    <message>
        <location line="+0"/>
        <location line="+105"/>
        <source>State</source>
        <translation>状态</translation>
    </message>
    <message>
        <location line="-105"/>
        <source>Where</source>
        <translation>所在位置</translation>
    </message>
    <message>
        <location line="+18"/>
        <source>Register</source>
        <translation>寄存器</translation>
    </message>
    <message>
        <location line="+16"/>
        <source>Address or expression, e.g. $rsp</source>
        <translation>地址或表达式，例如 $rsp</translation>
    </message>
    <message>
        <location line="+5"/>
        <source> bytes</source>
        <translation> 字节</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Read</source>
        <translation>读取</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>At stack pointer</source>
        <translation>位于栈指针</translation>
    </message>
    <message>
        <location line="+7"/>
        <location line="+17"/>
        <location line="+306"/>
        <source>Address</source>
        <translation>地址</translation>
    </message>
    <message>
        <location line="-323"/>
        <source>Bytes</source>
        <translation>字节</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>ASCII</source>
        <translation>ASCII</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>Instruction</source>
        <translation>指令</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>At program counter</source>
        <translation>位于程序计数器</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>At current function</source>
        <translation>位于当前函数</translation>
    </message>
    <message>
        <location line="+35"/>
        <location line="+365"/>
        <source>Breakpoint</source>
        <translation>断点</translation>
    </message>
    <message>
        <location line="-357"/>
        <source>New…</source>
        <translation>新建…</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Edit…</source>
        <translation>编辑…</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Delete</source>
        <translation>删除</translation>
    </message>
    <message>
        <location line="+21"/>
        <source>Session running.</source>
        <translation>会话运行中。</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Paused.</source>
        <translation>已暂停。</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Paused at %1:%2</source>
        <translation>暂停于 %1:%2</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Session ended.</source>
        <translation>会话已结束。</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>armed #%1</source>
        <translation>已布防 #%1</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>pending</source>
        <translation>待处理</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>disabled</source>
        <translation>已禁用</translation>
    </message>
    <message>
        <location line="+29"/>
        <source>No frames (the target is not stopped).</source>
        <translation>无栈帧（目标未停止）。</translation>
    </message>
    <message>
        <location line="+32"/>
        <source>(no locals in this frame)</source>
        <translation>（此栈帧无局部变量）</translation>
    </message>
    <message>
        <location line="+142"/>
        <location line="+48"/>
        <location line="+21"/>
        <source>New breakpoint</source>
        <translation>新建断点</translation>
    </message>
    <message>
        <location line="-65"/>
        <source>Line (file:line)</source>
        <translation>行（文件:行）</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Memory (watch)</source>
        <translation>内存（监视）</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>file.cpp:12 / main / 0x401000 / &amp;counter</source>
        <translation>file.cpp:12 / main / 0x401000 / &amp;counter</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>i &gt; 3 (empty = always)</source>
        <translation>i &gt; 3（留空 = 总是）</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Temporary (delete after first hit)</source>
        <translation>临时（首次命中后删除）</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Logpoint (print and continue)</source>
        <translation>日志点（打印并继续）</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Log message, e.g. i = {i}</source>
        <translation>日志消息，例如 i = {i}</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Kind</source>
        <translation>种类</translation>
    </message>
    <message>
        <location line="+2"/>
        <location line="+82"/>
        <source>Condition</source>
        <translation>条件</translation>
    </message>
    <message>
        <location line="-81"/>
        <location line="+82"/>
        <source>Ignore count</source>
        <translation>忽略计数</translation>
    </message>
    <message>
        <location line="-79"/>
        <source>Log message</source>
        <translation>日志消息</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Watch size</source>
        <translation>监视大小</translation>
    </message>
    <message>
        <location line="+20"/>
        <source>A line breakpoint needs file:line.</source>
        <translation>行断点需要 文件:行。</translation>
    </message>
    <message>
        <location line="+20"/>
        <source>A location is required.</source>
        <translation>需要提供位置。</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Breakpoint added: %1</source>
        <translation>已添加断点：%1</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>Edit breakpoint</source>
        <translation>编辑断点</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Enabled</source>
        <translation>已启用</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Temporary</source>
        <translation>临时</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Logpoint</source>
        <translation>日志点</translation>
    </message>
</context>
<context>
    <name>FileExplorer</name>
    <message>
        <location filename="../Source/FileExplorer.cpp" line="+23"/>
        <source>EXPLORER</source>
        <translation>资源管理器</translation>
    </message>
    <message>
        <location line="+150"/>
        <location line="+7"/>
        <source>New File</source>
        <translation>新建文件</translation>
    </message>
    <message>
        <location line="-7"/>
        <source>File name:</source>
        <translation>文件名：</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Could not create the file &quot;%1&quot;: %2</source>
        <translation>无法创建文件“%1”：%2</translation>
    </message>
    <message>
        <location line="+9"/>
        <location line="+7"/>
        <source>New Folder</source>
        <translation>新建文件夹</translation>
    </message>
    <message>
        <location line="-7"/>
        <source>Folder name:</source>
        <translation>文件夹名：</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Could not create the folder &quot;%1&quot;: %2</source>
        <translation>无法创建文件夹“%1”：%2</translation>
    </message>
    <message>
        <location line="+13"/>
        <location line="+7"/>
        <source>Rename</source>
        <translation>重命名</translation>
    </message>
    <message>
        <location line="-7"/>
        <source>New name:</source>
        <translation>新名称：</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Could not rename &quot;%1&quot;: %2</source>
        <translation>无法重命名“%1”：%2</translation>
    </message>
    <message>
        <location line="+13"/>
        <source>Move the folder &quot;%1&quot; and everything in it to the trash?</source>
        <translation>要将文件夹“%1”及其中的所有内容移到回收站吗？</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Move the file &quot;%1&quot; to the trash?</source>
        <translation>要将文件“%1”移到回收站吗？</translation>
    </message>
    <message>
        <location line="+2"/>
        <location line="+7"/>
        <location line="+50"/>
        <source>Delete</source>
        <translation>删除</translation>
    </message>
    <message>
        <location line="-49"/>
        <source>Could not delete &quot;%1&quot;: %2</source>
        <translation>无法删除“%1”：%2</translation>
    </message>
    <message>
        <location line="+27"/>
        <location line="+6"/>
        <location line="+6"/>
        <source>New File...</source>
        <translation>新建文件...</translation>
    </message>
    <message>
        <location line="-10"/>
        <location line="+6"/>
        <location line="+6"/>
        <source>New Folder...</source>
        <translation>新建文件夹...</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Rename...</source>
        <translation>重命名...</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Format This Folder</source>
        <translation>格式化此文件夹</translation>
    </message>
</context>
<context>
    <name>FindBar</name>
    <message>
        <location filename="../Source/FindBar.cpp" line="+40"/>
        <source>Find</source>
        <translation>查找</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>.*</source>
        <translation>.*</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Treat the pattern as a regular expression</source>
        <translation>将模式视为正则表达式</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Aa</source>
        <translation>Aa</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Match case</source>
        <translation>区分大小写</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>W</source>
        <translation>W</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Whole words only</source>
        <translation>仅整词匹配</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Previous</source>
        <translation>上一个</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Next</source>
        <translation>下一个</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Replace with</source>
        <translation>替换为</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Replace</source>
        <translation>替换</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Replace All</source>
        <translation>全部替换</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Close</source>
        <translation>关闭</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Close (Esc)</source>
        <translation>关闭 (Esc)</translation>
    </message>
    <message>
        <location line="+145"/>
        <location line="+99"/>
        <location line="+113"/>
        <source>bad regex</source>
        <translation>正则表达式无效</translation>
    </message>
    <message>
        <location line="-168"/>
        <location line="+98"/>
        <location line="+100"/>
        <source>not found</source>
        <translation>未找到</translation>
    </message>
    <message>
        <location line="-74"/>
        <source>%1 replaced</source>
        <translation>已替换 %1 处</translation>
    </message>
    <message>
        <location line="+79"/>
        <source>%1+</source>
        <translation>%1+</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>%1 matches</source>
        <translation>%1 处匹配</translation>
    </message>
</context>
<context>
    <name>GitBranchDialog</name>
    <message>
        <location filename="../Source/GitBranchDialog.cpp" line="+58"/>
        <source>Git Branches</source>
        <translation>Git 分支</translation>
    </message>
    <message>
        <location line="+40"/>
        <source>Abort</source>
        <translation>中止</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Continue</source>
        <translation>继续</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Refresh</source>
        <translation>刷新</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>Branches</source>
        <translation>分支</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Tags</source>
        <translation>标签</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Remotes</source>
        <translation>远程</translation>
    </message>
    <message>
        <location line="+1"/>
        <location line="+581"/>
        <source>Stash</source>
        <translation>贮藏</translation>
    </message>
    <message>
        <location line="-580"/>
        <source>Submodules</source>
        <translation>子模块</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Worktrees</source>
        <translation>工作树</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Conflicts</source>
        <translation>冲突</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Signing &amp;&amp; Auth</source>
        <translation>签名与认证</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Close</source>
        <translation>关闭</translation>
    </message>
    <message>
        <location line="+13"/>
        <location line="+114"/>
        <location line="+57"/>
        <source>Branch</source>
        <translation>分支</translation>
    </message>
    <message>
        <location line="-171"/>
        <source>Upstream</source>
        <translation>上游</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Ahead</source>
        <translation>领先</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Behind</source>
        <translation>落后</translation>
    </message>
    <message>
        <location line="+0"/>
        <location line="+42"/>
        <source>Subject</source>
        <translation>主题</translation>
    </message>
    <message>
        <location line="-37"/>
        <source>Checkout</source>
        <translation>检出</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>New branch name</source>
        <translation>新分支名称</translation>
    </message>
    <message>
        <location line="+1"/>
        <location line="+41"/>
        <source>Create</source>
        <translation>创建</translation>
    </message>
    <message>
        <location line="-40"/>
        <source>Force delete</source>
        <translation>强制删除</translation>
    </message>
    <message>
        <location line="+1"/>
        <location line="+40"/>
        <source>Delete</source>
        <translation>删除</translation>
    </message>
    <message>
        <location line="-39"/>
        <source>Rename</source>
        <translation>重命名</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Merge into current</source>
        <translation>合并到当前分支</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Rebase current onto</source>
        <translation>将当前分支变基到</translation>
    </message>
    <message>
        <location line="+29"/>
        <source>Tag</source>
        <translation>标签</translation>
    </message>
    <message>
        <location line="+0"/>
        <location line="+98"/>
        <source>Commit</source>
        <translation>提交</translation>
    </message>
    <message>
        <location line="-92"/>
        <source>New tag name</source>
        <translation>新标签名称</translation>
    </message>
    <message>
        <location line="+19"/>
        <source>Remote</source>
        <translation>远程</translation>
    </message>
    <message>
        <location line="+0"/>
        <location line="+12"/>
        <source>Fetch</source>
        <translation>获取</translation>
    </message>
    <message>
        <location line="-12"/>
        <location line="+14"/>
        <source>Push</source>
        <translation>推送</translation>
    </message>
    <message>
        <location line="-8"/>
        <source>name</source>
        <translation>名称</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>url</source>
        <translation>URL</translation>
    </message>
    <message>
        <location line="+1"/>
        <location line="+73"/>
        <location line="+31"/>
        <source>Add</source>
        <translation>添加</translation>
    </message>
    <message>
        <location line="-103"/>
        <source>Set URL</source>
        <translation>设置 URL</translation>
    </message>
    <message>
        <location line="+1"/>
        <location line="+104"/>
        <source>Remove</source>
        <translation>移除</translation>
    </message>
    <message>
        <location line="-102"/>
        <source>Pull</source>
        <translation>拉取</translation>
    </message>
    <message>
        <location line="+34"/>
        <source>#</source>
        <translation>#</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Message</source>
        <translation>消息</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Stash current changes</source>
        <translation>贮藏当前更改</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Pop</source>
        <translation>弹出</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Drop</source>
        <translation>丢弃</translation>
    </message>
    <message>
        <location line="+19"/>
        <location line="+31"/>
        <location line="+30"/>
        <source>Path</source>
        <translation>路径</translation>
    </message>
    <message>
        <location line="-61"/>
        <location line="+61"/>
        <source>Status</source>
        <translation>状态</translation>
    </message>
    <message>
        <location line="-61"/>
        <source>Describe</source>
        <translation>描述</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>repository URL</source>
        <translation>仓库 URL</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>path (optional)</source>
        <translation>路径（可选）</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Init + Update</source>
        <translation>初始化并更新</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Update recursive</source>
        <translation>递归更新</translation>
    </message>
    <message>
        <location line="+20"/>
        <source>HEAD</source>
        <translation>HEAD</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>State</source>
        <translation>状态</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>new worktree path</source>
        <translation>新工作树路径</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>branch (optional)</source>
        <translation>分支（可选）</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Force remove</source>
        <translation>强制移除</translation>
    </message>
    <message>
        <location line="+25"/>
        <source>Accept Ours</source>
        <translation>接受我方</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Accept Theirs</source>
        <translation>接受对方</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Open File</source>
        <translation>打开文件</translation>
    </message>
    <message>
        <location line="+22"/>
        <source>What git will use for signed commits and for authenticating a fetch or push. These values come from git&apos;s own configuration; edit them with `git config` (the IDE does not rewrite them).</source>
        <translation>git 用于签名提交以及认证 fetch/push 的值。这些值来自 git 自身的配置；请用 `git config` 修改（IDE 不会改写它们）。</translation>
    </message>
    <message>
        <location line="+107"/>
        <source>not initialised</source>
        <translation>未初始化</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>commit differs</source>
        <translation>提交不同</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>conflict</source>
        <translation>冲突</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>in sync</source>
        <translation>已同步</translation>
    </message>
    <message>
        <location line="+21"/>
        <source>main</source>
        <translation>main</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>bare</source>
        <translation>裸仓库</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>detached</source>
        <translation>分离头指针</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>locked</source>
        <translation>已锁定</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>prunable</source>
        <translation>可清理</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>(detached)</source>
        <translation>（分离）</translation>
    </message>
    <message>
        <location line="+29"/>
        <source>user.name:   %1</source>
        <translation>user.name:   %1</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>user.email:  %1</source>
        <translation>user.email:  %1</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Signed commits: %1</source>
        <translation>签名提交：%1</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>on by default</source>
        <translation>默认开启</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>off by default</source>
        <translation>默认关闭</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Signing key:    %1</source>
        <translation>签名密钥：    %1</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>(default key)</source>
        <translation>（默认密钥）</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Signing format: %1</source>
        <translation>签名格式：%1</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Signing program:%1</source>
        <translation>签名程序：%1</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Authentication / transport configuration:</source>
        <translation>认证/传输配置：</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>(no credential helper, ssh command or URL rule configured)</source>
        <translation>（未配置凭据助手、ssh 命令或 URL 规则）</translation>
    </message>
    <message>
        <location line="+23"/>
        <source>No operation in progress.</source>
        <translation>没有正在进行的操作。</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>%1 in progress.</source>
        <translation>正在执行 %1。</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>No conflicts.</source>
        <translation>无冲突。</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>%1 conflicted file(s): %2</source>
        <translation>有 %1 个冲突文件：%2</translation>
    </message>
    <message>
        <location line="+36"/>
        <source>Delete branch</source>
        <translation>删除分支</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Delete branch &quot;%1&quot;?</source>
        <translation>删除分支“%1”？</translation>
    </message>
    <message>
        <location line="+36"/>
        <source>Create tag</source>
        <translation>创建标签</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Annotation (empty = lightweight tag):</source>
        <translation>注释（留空 = 轻量标签）：</translation>
    </message>
    <message>
        <location line="+23"/>
        <source>Message:</source>
        <translation>消息：</translation>
    </message>
    <message>
        <location line="+46"/>
        <source>Remove remote</source>
        <translation>移除远程</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Remove the remote &quot;%1&quot;?</source>
        <translation>移除远程“%1”？</translation>
    </message>
    <message>
        <location line="+16"/>
        <source>Set remote URL</source>
        <translation>设置远程 URL</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>URL for &quot;%1&quot;:</source>
        <translation>“%1”的 URL：</translation>
    </message>
    <message>
        <location line="+18"/>
        <source>Rename branch</source>
        <translation>重命名分支</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>New name for &quot;%1&quot;:</source>
        <translation>“%1”的新名称：</translation>
    </message>
    <message>
        <location line="+48"/>
        <source>Remove worktree</source>
        <translation>移除工作树</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Remove the worktree at
%1?</source>
        <translation>移除位于
%1 的工作树？</translation>
    </message>
</context>
<context>
    <name>GitHistoryDialog</name>
    <message>
        <location filename="../Source/GitHistoryDialog.cpp" line="+35"/>
        <source>Git History</source>
        <translation>Git 历史</translation>
    </message>
    <message>
        <location line="+35"/>
        <source>Refresh</source>
        <translation>刷新</translation>
    </message>
    <message>
        <location line="+10"/>
        <source>Commit</source>
        <translation>提交</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Date</source>
        <translation>日期</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Author</source>
        <translation>作者</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Subject</source>
        <translation>主题</translation>
    </message>
    <message>
        <location line="+20"/>
        <source>Cherry-pick</source>
        <translation>拣选（cherry-pick）</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Revert</source>
        <translation>还原（revert）</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Close</source>
        <translation>关闭</translation>
    </message>
    <message numerus="yes">
        <location line="+61"/>
        <source>%n commit(s)</source>
        <translation>
            <numerusform>%n 个提交</numerusform>
        </translation>
    </message>
    <message>
        <location line="+26"/>
        <source>

[truncated — the diff is larger than %1 bytes]</source>
        <translation>

[已截断——差异大于 %1 字节]</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>git cherry-pick %1</source>
        <translation>git cherry-pick %1</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>git revert %1</source>
        <translation>git revert %1</translation>
    </message>
    <message>
        <source>Loading...</source>
        <translation>正在加载...</translation>
    </message>
    <message>
        <source>Cherry-pick commit</source>
        <translation>拣选提交（Cherry-pick）</translation>
    </message>
    <message>
        <source>Revert commit</source>
        <translation>还原提交（Revert）</translation>
    </message>
    <message>
        <source>Apply commit %1 on top of the current branch?
This changes the working tree and the current branch.</source>
        <translation>将提交 %1 应用到当前分支之上？
这会修改工作树和当前分支。</translation>
    </message>
    <message>
        <source>Create a commit that undoes commit %1?
This changes the working tree and adds a commit to the branch.</source>
        <translation>创建一个撤销提交 %1 的提交？
这会修改工作树并在分支上新增一个提交。</translation>
    </message>
</context>
<context>
    <name>GitInitWizard</name>
    <message>
        <location filename="../Source/GitInitWizard.cpp" line="+28"/>
        <location line="+37"/>
        <source>Repository Folder</source>
        <translation>仓库文件夹</translation>
    </message>
    <message>
        <location line="-36"/>
        <source>Choose the folder where the repository will live. For a clone, this is the folder to clone into.</source>
        <translation>选择仓库所在的文件夹。对于克隆，这是要克隆到的目标文件夹。</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Folder path — use Browse or Open Project to pick one</source>
        <translation>文件夹路径——使用“浏览”或“打开项目”选择</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Browse...</source>
        <translation>浏览...</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Open Project...</source>
        <translation>打开项目...</translation>
    </message>
    <message>
        <location line="+53"/>
        <source>No folder is open. Pick a folder, or choose a project file to use its folder.</source>
        <translation>未打开文件夹。请选择一个文件夹，或选择一个项目文件以使用其所在文件夹。</translation>
    </message>
    <message>
        <location line="-22"/>
        <source>Open Project</source>
        <translation>打开项目</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Project Files (CMakeLists.txt *.cmake);;All Files (*)</source>
        <translation>项目文件 (CMakeLists.txt *.cmake);;所有文件 (*)</translation>
    </message>
    <message>
        <location line="+23"/>
        <source>Using %1.</source>
        <translation>使用 %1。</translation>
    </message>
    <message>
        <location line="+30"/>
        <source>Repository Type</source>
        <translation>仓库类型</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Create a new local repository, or clone an existing remote repository.</source>
        <translation>创建新的本地仓库，或克隆已有的远程仓库。</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Create a new local repository</source>
        <translation>创建新的本地仓库</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Clone a remote repository</source>
        <translation>克隆远程仓库</translation>
    </message>
    <message>
        <location line="+21"/>
        <source>Options</source>
        <translation>选项</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Configure the remote, the initial branch and the optional first commit.</source>
        <translation>配置远程地址、初始分支和可选的首次提交。</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>Remote URL:</source>
        <translation>远程 URL：</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Initial branch:</source>
        <translation>初始分支：</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Create an initial commit</source>
        <translation>创建初始提交</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Add README.md</source>
        <translation>添加 README.md</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Add .gitignore</source>
        <translation>添加 .gitignore</translation>
    </message>
    <message>
        <location line="+59"/>
        <source>Summary</source>
        <translation>摘要</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Review the settings, then click Finish.</source>
        <translation>检查设置，然后单击“完成”。</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>Action: clone a remote repository</source>
        <translation>操作：克隆远程仓库</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Remote URL: %1</source>
        <translation>远程 URL：%1</translation>
    </message>
    <message>
        <location line="+1"/>
        <location line="+8"/>
        <source>Folder: %1</source>
        <translation>文件夹：%1</translation>
    </message>
    <message>
        <location line="-6"/>
        <source>Branch: %1</source>
        <translation>分支：%1</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>(remote default)</source>
        <translation>（远程默认）</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Action: create a local repository</source>
        <translation>操作：创建本地仓库</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Initial branch: %1</source>
        <translation>初始分支：%1</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>(git default)</source>
        <translation>（git 默认）</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>Files: %1</source>
        <translation>文件：%1</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>(none)</source>
        <translation>（无）</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Initial commit: %1</source>
        <translation>初始提交：%1</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>yes</source>
        <translation>是</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>no</source>
        <translation>否</translation>
    </message>
</context>
<context>
    <name>I18n</name>
    <message>
        <location filename="../Source/Translation.cpp" line="+54"/>
        <source>Follow system language</source>
        <translation>跟随系统语言</translation>
    </message>
</context>
<context>
    <name>About</name>
    <message>
        <location filename="../Source/AboutInfo.cpp" line="+64"/>
        <source>A lightweight IDE built on Qt 6 Widgets with a plugin ecosystem kernel.</source>
        <translation>基于 Qt 6 Widgets 的轻量级 IDE，插件生态内核。</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Version</source>
        <translation>版本</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Qt version</source>
        <translation>Qt 版本</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Qt ABI</source>
        <translation>Qt ABI</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>IDE build compiler</source>
        <translation>IDE 构建编译器</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>The compiler that built this IDE could not be determined.</source>
        <translation>无法确定编译本 IDE 的编译器。</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>Compiler (no details provided)</source>
        <translation>编译器（未提供详情）</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Compiler</source>
        <translation>编译器</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Compiler ABI</source>
        <translation>编译器 ABI</translation>
    </message>
    <message>
        <location line="+1"/>
        <location line="+2"/>
        <source>Unknown</source>
        <translation>未知</translation>
    </message>
    <message>
        <location line="-1"/>
        <source>Compiler version</source>
        <translation>编译器版本</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Target platform</source>
        <translation>目标平台</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Path</source>
        <translation>路径</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Compiler -v output</source>
        <translation>编译器 -v 输出</translation>
    </message>
    <message>
        <source>Project</source>
        <translation>项目</translation>
    </message>
    <message>
        <source>License</source>
        <translation>许可证</translation>
    </message>
    <message>
        <source>Project homepage</source>
        <translation>项目主页</translation>
    </message>
    <message>
        <source>Documentation</source>
        <translation>文档</translation>
    </message>
    <message>
        <source>Updates</source>
        <translation>更新</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::AttachDialog</name>
    <message>
        <location filename="../Source/AttachDialog.cpp" line="+20"/>
        <source>Attach to Process or Core</source>
        <translation>附加到进程或核心转储</translation>
    </message>
    <message>
        <location line="+10"/>
        <source>Running process</source>
        <translation>运行中的进程</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Core file / dump</source>
        <translation>核心文件 / 转储</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Remote target</source>
        <translation>远程目标</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Attach to:</source>
        <translation>附加到：</translation>
    </message>
    <message>
        <location line="+2"/>
        <location line="+109"/>
        <source>Process ID:</source>
        <translation>进程 ID：</translation>
    </message>
    <message>
        <location line="-88"/>
        <source>Executable:</source>
        <translation>可执行文件：</translation>
    </message>
    <message>
        <location line="+29"/>
        <source>Select a core file</source>
        <translation>选择核心文件</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Core files (*.core core.* *.dmp *.mdmp);;All files (*)</source>
        <translation>核心文件 (*.core core.* *.dmp *.mdmp);;所有文件 (*)</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>Select the executable to read symbols from</source>
        <translation>选择用于读取符号的可执行文件</translation>
    </message>
    <message>
        <location line="+42"/>
        <source>e.g. 1234</source>
        <translation>例如 1234</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>optional — symbols for a nicer backtrace</source>
        <translation>可选 — 用于获得更清晰的回溯</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>The program keeps running and is stopped where it is. Its executable is read for symbol names.</source>
        <translation>程序继续运行并在当前位置停止。将读取其可执行文件以获取符号名。</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Core file:</source>
        <translation>核心文件：</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>path to the core / .dmp file</source>
        <translation>核心 / .dmp 文件路径</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>required — the binary that produced the core</source>
        <translation>必需 — 生成该核心转储的二进制文件</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>A post-mortem image: the program is not running, it died. Frames resolve against the executable.</source>
        <translation>事后转储映像：程序已不在运行，已经终止。栈帧根据可执行文件解析。</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Connection:</source>
        <translation>连接：</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>host:port (gdbserver) or a device path</source>
        <translation>host:port（gdbserver）或设备路径</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>required — the binary running on the target</source>
        <translation>必需 — 目标上运行的二进制文件</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Connects to a debug stub such as gdbserver already listening on the target.</source>
        <translation>连接到已在目标上监听的调试存根（如 gdbserver）。</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::BatchFormatter</name>
    <message>
        <location filename="../Source/BatchFormatter.cpp" line="+77"/>
        <source>No formatter plugin is loaded.</source>
        <translation>未加载格式化插件。</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>The formatter executable was not found.</source>
        <translation>未找到格式化程序可执行文件。</translation>
    </message>
    <message>
        <location line="+69"/>
        <source>%1: could not start the formatter (%2)</source>
        <translation>%1：无法启动格式化程序（%2）</translation>
    </message>
    <message>
        <location line="+33"/>
        <source>%1: timed out</source>
        <translation>%1：超时</translation>
    </message>
    <message>
        <location line="+7"/>
        <location line="+11"/>
        <source>%1: %2</source>
        <translation>%1：%2</translation>
    </message>
    <message>
        <location line="-1"/>
        <source>%1: the formatter exited with code %2</source>
        <translation>%1：格式化程序以代码 %2 退出</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::ClassPage</name>
    <message>
        <location filename="../Source/ProjectWizard.cpp" line="+558"/>
        <source>Class information</source>
        <translation>类信息</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Choose the class to generate skeleton source files for.</source>
        <translation>指定要为哪个类生成骨架源代码文件。</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Class name:</source>
        <translation>类名：</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Base class:</source>
        <translation>基类：</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Header file:</source>
        <translation>头文件：</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Source file:</source>
        <translation>源文件：</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Generate form</source>
        <translation>生成窗体</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Form file:</source>
        <translation>窗体文件：</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::CodeFormatter</name>
    <message>
        <location filename="../Source/CodeFormatter.cpp" line="+83"/>
        <source>No formatter plugin is loaded.</source>
        <translation>未加载格式化插件。</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>The formatter executable was not found.</source>
        <translation>未找到格式化程序可执行文件。</translation>
    </message>
    <message>
        <location line="+31"/>
        <source>The formatter did not finish within %1 seconds.</source>
        <translation>格式化程序未在 %1 秒内完成。</translation>
    </message>
    <message>
        <location line="+15"/>
        <source>The formatter could not be started (%1).</source>
        <translation>无法启动格式化程序（%1）。</translation>
    </message>
    <message>
        <location line="+26"/>
        <source>The formatter exited with code %1.</source>
        <translation>格式化程序以代码 %1 退出。</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>The formatter failed: %1</source>
        <translation>格式化失败：%1</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::DebugInspector</name>
    <message>
        <location filename="../Source/DebugInspector.cpp" line="+24"/>
        <source>the debugger did not answer within 5 s</source>
        <translation>调试器在 5 秒内未响应</translation>
    </message>
    <message>
        <location line="+27"/>
        <location line="+80"/>
        <location line="+4"/>
        <location line="+19"/>
        <location line="+121"/>
        <source>inspect</source>
        <translation>检查</translation>
    </message>
    <message>
        <location line="-224"/>
        <source>the debug session ended</source>
        <translation>调试会话已结束</translation>
    </message>
    <message>
        <location line="+80"/>
        <source>no debug session is running</source>
        <translation>没有正在运行的调试会话</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>the debugger plugin does not provide an inspection dialect</source>
        <translation>调试器插件未提供检查方言</translation>
    </message>
    <message>
        <location line="+19"/>
        <source>this debugger cannot answer that request</source>
        <translation>此调试器无法响应该请求</translation>
    </message>
    <message>
        <location line="+121"/>
        <source>the debugger answered a newer request first</source>
        <translation>调试器先响应了更新的请求</translation>
    </message>
    <message>
        <location line="+152"/>
        <source>reading %1 value(s)...</source>
        <translation>正在读取 %1 个值...</translation>
    </message>
    <message>
        <location line="+14"/>
        <source>the debugger refused the value expansion</source>
        <translation>调试器拒绝了值展开</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::DebugLogWindow</name>
    <message>
        <location filename="../Source/DebugLogWindow.cpp" line="+40"/>
        <source>Debug Console</source>
        <translation>调试控制台</translation>
    </message>
    <message>
        <location line="+28"/>
        <source>filter lines (substring, case-insensitive)</source>
        <translation>筛选行（子串，不区分大小写）</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>hide library loads</source>
        <translation>隐藏库加载</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>follow</source>
        <translation>跟随</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Scroll to the newest line as it arrives</source>
        <translation>在新行到达时滚动到最新行</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Clear</source>
        <translation>清除</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Discard the transcript</source>
        <translation>丢弃记录</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Save...</source>
        <translation>保存...</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Write the visible lines to a file</source>
        <translation>将可见行写入文件</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::DebugView</name>
    <message>
        <location filename="../Source/DebugView.cpp" line="+59"/>
        <source>Continue</source>
        <translation>继续</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Resume the stopped program</source>
        <translation>恢复已停止的程序</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Pause</source>
        <translation>暂停</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Stop the running program where it is</source>
        <translation>在当前位置停止正在运行的程序</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Attach...</source>
        <translation>附加...</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Console</source>
        <translation>控制台</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Open the debugger&apos;s raw output</source>
        <translation>打开调试器的原始输出</translation>
    </message>
    <message>
        <location line="+39"/>
        <source>Name</source>
        <translation>名称</translation>
    </message>
    <message>
        <location line="+0"/>
        <location line="+27"/>
        <location line="+73"/>
        <source>Value</source>
        <translation>值</translation>
    </message>
    <message>
        <location line="-100"/>
        <source>Type</source>
        <translation>类型</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>Variables</source>
        <translation>变量</translation>
    </message>
    <message>
        <location line="+10"/>
        <source>Expression</source>
        <translation>表达式</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>expression to watch</source>
        <translation>要监视的表达式</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Watch this expression</source>
        <translation>监视此表达式</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Watch</source>
        <translation>监视</translation>
    </message>
    <message>
        <location line="+26"/>
        <source>Function</source>
        <translation>函数</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Location</source>
        <translation>位置</translation>
    </message>
    <message>
        <location line="+16"/>
        <source>Call Stack</source>
        <translation>调用栈</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Register</source>
        <translation>寄存器</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>Registers</source>
        <translation>寄存器</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>address or expression (empty = wherever the program stopped)</source>
        <translation>地址或表达式（留空 = 程序停止的位置）</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Read</source>
        <translation>读取</translation>
    </message>
    <message>
        <location line="+14"/>
        <source>Memory</source>
        <translation>内存</translation>
    </message>
    <message>
        <location line="+18"/>
        <source>function or address (empty = the current frame)</source>
        <translation>函数或地址（留空 = 当前栈帧）</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Show</source>
        <translation>显示</translation>
    </message>
    <message>
        <location line="+14"/>
        <source>Disassembly</source>
        <translation>反汇编</translation>
    </message>
    <message>
        <location line="+78"/>
        <source>(unknown)</source>
        <translation>（未知）</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>(no source)</source>
        <translation>（无源码）</translation>
    </message>
    <message>
        <location line="+40"/>
        <source>Threads: %1</source>
        <translation>线程：%1</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>at the current instruction</source>
        <translation>位于当前指令</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>at %1</source>
        <translation>位于 %1</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>current frame</source>
        <translation>当前栈帧</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>%1</source>
        <translation>%1</translation>
    </message>
    <message>
        <location line="+31"/>
        <source>(not read yet)</source>
        <translation>（尚未读取）</translation>
    </message>
    <message>
        <location line="+35"/>
        <source>(no session)</source>
        <translation>（无会话）</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>No debug session is running.</source>
        <translation>没有正在运行的调试会话。</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::DebuggerController</name>
    <message>
        <location filename="../Source/DebuggerController.cpp" line="+159"/>
        <source>this debugger cannot attach that way</source>
        <translation>此调试器不支持该附加方式</translation>
    </message>
    <message>
        <location line="+22"/>
        <source>debugger not usable: %1</source>
        <translation>调试器不可用：%1</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>debug target not found: %1</source>
        <translation>未找到调试目标：%1</translation>
    </message>
    <message>
        <location line="+41"/>
        <source>failed to start debugger: %1</source>
        <translation>启动调试器失败：%1</translation>
    </message>
    <message>
        <location line="+30"/>
        <source>--- %1 debugging %2 ---</source>
        <translation>--- %1 正在调试 %2 ---</translation>
    </message>
    <message>
        <location line="+99"/>
        <source>--- debug session ended ---</source>
        <translation>--- 调试会话已结束 ---</translation>
    </message>
    <message>
        <location line="+39"/>
        <source>debugger did not start</source>
        <translation>调试器未启动</translation>
    </message>
    <message>
        <location line="+152"/>
        <source>interrupt requested</source>
        <translation>已请求中断</translation>
    </message>
    <message>
        <location line="+290"/>
        <location line="+125"/>
        <location line="+41"/>
        <source>target exited</source>
        <translation>目标已退出</translation>
    </message>
    <message>
        <location line="-110"/>
        <source>debugger breakpoint command failed: %1</source>
        <translation>调试器断点命令失败：%1</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>debugger command failed: %1</source>
        <translation>调试器命令失败：%1</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::GitInitWizard</name>
    <message>
        <location filename="../Source/GitInitWizard.cpp" line="+17"/>
        <location line="+77"/>
        <source>Initialise Git Repository</source>
        <translation>初始化 Git 仓库</translation>
    </message>
    <message>
        <location line="-54"/>
        <location line="+23"/>
        <source>Clone Options</source>
        <translation>克隆选项</translation>
    </message>
    <message>
        <location line="-22"/>
        <location line="+6"/>
        <location line="+17"/>
        <source>Repository Options</source>
        <translation>仓库选项</translation>
    </message>
    <message>
        <location line="+31"/>
        <source>Choose an existing folder for the new repository.</source>
        <translation>请为新仓库选择一个已存在的文件夹。</translation>
    </message>
    <message>
        <location line="+10"/>
        <location line="+7"/>
        <location line="+6"/>
        <source>Clone Repository</source>
        <translation>克隆仓库</translation>
    </message>
    <message>
        <location line="-12"/>
        <source>The target is not a folder:
%1</source>
        <translation>目标不是文件夹：
%1</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>The target folder is not empty:
%1</source>
        <translation>目标文件夹不为空：
%1</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Enter a repository URL.</source>
        <translation>请输入仓库 URL。</translation>
    </message>
    <message>
        <location line="+10"/>
        <source>Git Branch</source>
        <translation>Git 分支</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Enter a branch name without spaces; it must not start with &apos;-&apos;.</source>
        <translation>请输入不含空格的分支名；且不能以“-”开头。</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::KitPage</name>
    <message>
        <location filename="../Source/ProjectWizard.cpp" line="+124"/>
        <source>Choose build kits</source>
        <translation>选择构建套件</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>These kits are available for the project. Select the kits and build configurations to use.</source>
        <translation>下列套件可用于项目。选择要使用的套件和构建配置。</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Hide unsuitable kits</source>
        <translation>隐藏不适用的套件</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Select all kits</source>
        <translation>全选套件</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Filter kits by name…</source>
        <translation>按名称筛选套件…</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>Kit / configuration</source>
        <translation>套件 / 配置</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Build directory / details</source>
        <translation>构建目录 / 详情</translation>
    </message>
    <message>
        <location line="+83"/>
        <source>No build kits are available. Configure toolchains and kits in Settings.</source>
        <translation>没有可用的构建套件。请在设置中配置工具链和套件。</translation>
    </message>
    <message>
        <source>Select first suitable kit</source>
        <translation>选择首个合适套件</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::LanguageServerClient</name>
    <message>
        <location filename="../Source/LanguageServerClient.cpp" line="+233"/>
        <source>no language server is configured for this file</source>
        <translation>未为此文件配置语言服务器</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>language server not found: %1</source>
        <translation>未找到语言服务器：%1</translation>
    </message>
    <message>
        <location line="+49"/>
        <source>failed to start language server: %1</source>
        <translation>启动语言服务器失败：%1</translation>
    </message>
    <message>
        <location line="+45"/>
        <source>language server exited during start-up (exit code %1)</source>
        <translation>语言服务器在启动期间退出（退出码 %1）</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>language server exited (exit code %1)</source>
        <translation>语言服务器已退出（退出码 %1）</translation>
    </message>
    <message>
        <location line="+738"/>
        <source>language server rejected initialize: %1</source>
        <translation>语言服务器拒绝初始化：%1</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::LibClangCompleter</name>
    <message>
        <location filename="../Source/LibClangCompleter.cpp" line="+141"/>
        <source>libclang: cannot load %1: %2</source>
        <translation>libclang：无法加载 %1：%2</translation>
    </message>
    <message>
        <location line="+49"/>
        <source>libclang: %1 is missing export %2</source>
        <translation>libclang：%1 缺少导出 %2</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>libclang: could not create the completion index</source>
        <translation>libclang：无法创建补全索引</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>libclang loaded: %1</source>
        <translation>已加载 libclang：%1</translation>
    </message>
    <message>
        <location line="+30"/>
        <location line="+92"/>
        <source>libclang is not loaded</source>
        <translation>libclang 未加载</translation>
    </message>
    <message>
        <location line="+31"/>
        <source>libclang: parse failed with error %1</source>
        <translation>libclang：解析失败，错误 %1</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>libclang: completion failed</source>
        <translation>libclang：补全失败</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::ManagementPage</name>
    <message>
        <location filename="../Source/ProjectWizard.cpp" line="+83"/>
        <source>Project management</source>
        <translation>项目管理</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Choose version control and review the files that will be created.</source>
        <translation>选择版本控制并检查将要创建的文件。</translation>
    </message>
    <message>
        <location line="+7"/>
        <location line="+8"/>
        <source>&lt;None&gt;</source>
        <translation>&lt;无&gt;</translation>
    </message>
    <message>
        <location line="-4"/>
        <source>Add as a subproject to:</source>
        <translation>作为子项目添加到项目中:</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Git</source>
        <translation>Git</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Add to version control (&amp;V):</source>
        <translation>添加到版本控制系统(&amp;V):</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Files to add</source>
        <translation>要添加的文件</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::PluginSettingsPage</name>
    <message>
        <location filename="../Source/PluginSettingsPage.cpp" line="+35"/>
        <source>Toolchains</source>
        <translation>工具链</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Executables this language&apos;s plugins use. Empty means the IDE resolves the tool from the active kit and PATH.</source>
        <translation>该语言插件使用的可执行文件。留空表示由 IDE 从当前套件和 PATH 解析。</translation>
    </message>
    <message>
        <location line="+160"/>
        <location line="+7"/>
        <source>Choose a folder</source>
        <translation>选择文件夹</translation>
    </message>
    <message>
        <location line="-6"/>
        <location line="+8"/>
        <source>Choose a file</source>
        <translation>选择文件</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Download...</source>
        <translation>下载...</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Download this tool. The IDE asks before opening the link and saves it under the executable&apos;s tools/ folder by default.</source>
        <translation>下载该工具。IDE 会先询问，默认保存到可执行文件目录下的 tools/。</translation>
    </message>
    <message>
        <source>Executable overrides</source>
        <translation>可执行文件覆盖</translation>
    </message>
    <message>
        <source>Optional per-tool executable paths that override the active kit's toolchain and PATH for this language. Leave empty to use the kit.</source>
        <translation>可选：为本语言覆盖当前 Kit 的工具链与 PATH 中的单个工具可执行文件路径。留空表示沿用 Kit。</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::ProjectPage</name>
    <message>
        <location filename="../Source/ProjectWizard.cpp" line="-536"/>
        <source>Configure the new project</source>
        <translation>配置新项目</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Specify the project name, location and solution name.</source>
        <translation>指定项目名称、位置和解决方案名称。</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Project name (&amp;J)</source>
        <translation>项目名称(&amp;J)</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>...</source>
        <translation>...</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Location (&amp;L)</source>
        <translation>位置(&amp;L)</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Solution name (&amp;M)</source>
        <translation>解决方案名称(&amp;M)</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Place the solution and project in the same directory (&amp;D)</source>
        <translation>将解决方案和项目放在同一目录中(&amp;D)</translation>
    </message>
    <message>
        <location line="+30"/>
        <source>Choose project location</source>
        <translation>选择项目位置</translation>
    </message>
    <message>
        <location line="+50"/>
        <source>Invalid name</source>
        <translation>名称无效</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Project and solution names cannot be empty or contain path separators.</source>
        <translation>项目名称和解决方案名称不能为空，也不能包含路径分隔符。</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>Directory is not empty</source>
        <translation>目录不为空</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Directory %1 already exists and is not empty. Continue and create the project there?</source>
        <translation>目录 %1 已存在且不为空。是否继续并在其中创建项目？</translation>
    </message>
    <message>
        <location line="+38"/>
        <source>The project will be created in %1.</source>
        <translation>项目将在 %1 中创建。</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::ProjectWizard</name>
    <message>
        <location line="+463"/>
        <source>New Project</source>
        <translation>新建项目</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Next (&amp;N)</source>
        <translation>下一步(&amp;N)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Back (&amp;B)</source>
        <translation>上一步(&amp;B)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Finish (&amp;F)</source>
        <translation>完成(&amp;F)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::SettingsDialog</name>
    <message>
        <location filename="../Source/SettingsDialog.cpp" line="+128"/>
        <source>(unnamed kit)</source>
        <translation>(未命名套件)</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>(unnamed toolchain)</source>
        <translation>(未命名工具链)</translation>
    </message>
    <message>
        <location line="+109"/>
        <location line="+1164"/>
        <location line="+1499"/>
        <location line="+10"/>
        <location line="+10"/>
        <source>Settings</source>
        <translation>设置</translation>
    </message>
    <message>
        <location line="-2676"/>
        <source>Edit:</source>
        <translation>编辑：</translation>
    </message>
    <message>
        <location line="+3"/>
        <location line="+2735"/>
        <source>Global settings</source>
        <translation>全局设置</translation>
    </message>
    <message>
        <location line="-2732"/>
        <source>The global layer lives in config/ next to the executable; the project layer overlays it from &lt;project&gt;/config.</source>
        <translation>全局层位于可执行文件旁的 config/；项目层从 &lt;project&gt;/config 覆盖它。</translation>
    </message>
    <message>
        <location line="+10"/>
        <location line="+605"/>
        <source>General</source>
        <translation>常规</translation>
    </message>
    <message>
        <location line="-604"/>
        <source>Kits</source>
        <translation>套件</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Appearance</source>
        <translation>外观</translation>
    </message>
    <message>
        <location line="+134"/>
        <source>Defaults</source>
        <translation>默认值</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>The kit selected on start-up. Kits are defined on the Kits page.</source>
        <translation>启动时选择的套件。套件在“套件”页面定义。</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Default kit</source>
        <translation>默认套件</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>The build configuration (Debug/Release/...) selected on start-up.</source>
        <translation>启动时选择的构建配置（Debug/Release/...）。</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Default build configuration</source>
        <translation>默认构建配置</translation>
    </message>
    <message>
        <location line="+8"/>
        <location line="+81"/>
        <location line="+565"/>
        <source>Browse...</source>
        <translation>浏览...</translation>
    </message>
    <message>
        <location line="-643"/>
        <location line="+81"/>
        <source>Select a tool</source>
        <translation>选择工具</translation>
    </message>
    <message>
        <location line="-80"/>
        <location line="+81"/>
        <source>All files (*)</source>
        <translation>所有文件 (*)</translation>
    </message>
    <message>
        <location line="-70"/>
        <location line="+234"/>
        <source>Git path</source>
        <translation>Git 路径</translation>
    </message>
    <message>
        <location line="-233"/>
        <source>Shared git, used when the active kit does not define its own.</source>
        <translation>共享 git，当活动套件未定义自己的 git 时使用。</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>Toolchains are stored in toolchains.json of the edited layer. Kits reference them by id.</source>
        <translation>工具链存储在编辑层的 toolchains.json 中。套件通过 id 引用它们。</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Find Compilers...</source>
        <translation>查找编译器...</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Pick a folder; it is searched recursively and a new toolchain is created for every directory that contains a compiler.</source>
        <translation>选择文件夹；将递归搜索，并为每个包含编译器的目录创建一个新工具链。</translation>
    </message>
    <message>
        <location line="+7"/>
        <location line="+77"/>
        <location line="+150"/>
        <location line="+285"/>
        <source>Add</source>
        <translation>添加</translation>
    </message>
    <message>
        <location line="-508"/>
        <location line="+81"/>
        <location line="+147"/>
        <location line="+300"/>
        <source>Remove</source>
        <translation>移除</translation>
    </message>
    <message>
        <location line="-524"/>
        <source>Check</source>
        <translation>检查</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Verify that every named tool exists on disk and report what is missing.</source>
        <translation>验证每个指定的工具是否存在于磁盘上，并报告缺失项。</translation>
    </message>
    <message>
        <location line="+9"/>
        <location line="+106"/>
        <source>Toolchain</source>
        <translation>工具链</translation>
    </message>
    <message>
        <location line="-101"/>
        <location line="+74"/>
        <source>Id</source>
        <translation>标识</translation>
    </message>
    <message>
        <location line="-72"/>
        <location line="+74"/>
        <location line="+144"/>
        <location line="+245"/>
        <source>Name</source>
        <translation>名称</translation>
    </message>
    <message>
        <location line="-456"/>
        <source>Absolute path to the executable; empty = unset.</source>
        <translation>可执行文件的绝对路径；留空表示未设置。</translation>
    </message>
    <message>
        <location line="+40"/>
        <source>Kits are stored in kits.json of the edited layer.</source>
        <translation>套件存储在编辑层的 kits.json 中。</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Duplicate</source>
        <translation>复制</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>Kit</source>
        <translation>套件</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>Enabled</source>
        <translation>启用</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Default</source>
        <translation>默认</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Fallback default when defaults.defaultKitId does not name an enabled kit; the first kit marked Default wins.</source>
        <translation>当 defaults.defaultKitId 未指定已启用套件时的回退默认值；第一个标记为“默认”的套件生效。</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Inherit toolchain</source>
        <translation>继承工具链</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Fill this kit&apos;s tools from the toolchain selected below. Fields the kit names itself still win.</source>
        <translation>从下方选择的工具链填充此套件的工具。套件自己指定的字段仍然优先。</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>The toolchain this kit inherits, as defined on the Toolchains page.</source>
        <translation>此套件继承的工具链，在“工具链”页面上定义。</translation>
    </message>
    <message>
        <location line="+22"/>
        <source>else (own compilers)</source>
        <translation>否则（使用自己的编译器）</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Which compiler driver family this kit builds with. While inheriting, the matching compilers (gcc/g++, clang/clang++ or cl) are taken from the toolchain; &quot;else&quot; inherits none and the kit names its own.</source>
        <translation>此套件使用的编译器驱动家族。继承时，匹配的编译器（gcc/g++、clang/clang++ 或 cl）取自工具链；“否则”不继承任何内容，由套件自己指定。</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Compiler family</source>
        <translation>编译器家族</translation>
    </message>
    <message>
        <location line="+15"/>
        <source>C compiler</source>
        <translation>C 编译器</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>C++ compiler</source>
        <translation>C++ 编译器</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Debugger</source>
        <translation>调试器</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Clangd</source>
        <translation>Clangd</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Clang-Format</source>
        <translation>Clang-Format</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Build tools</source>
        <translation>构建工具</translation>
    </message>
    <message>
        <location line="+4"/>
        <location line="+99"/>
        <source>CMake</source>
        <translation>CMake</translation>
    </message>
    <message>
        <location line="-97"/>
        <location line="+98"/>
        <source>Ninja</source>
        <translation>Ninja</translation>
    </message>
    <message>
        <location line="-96"/>
        <location line="+97"/>
        <source>GNU Make</source>
        <translation>GNU Make</translation>
    </message>
    <message>
        <location line="-95"/>
        <location line="+96"/>
        <source>MSBuild</source>
        <translation>MSBuild</translation>
    </message>
    <message>
        <location line="-91"/>
        <source>Leave empty to use the compiler&apos;s default.</source>
        <translation>留空以使用编译器的默认值。</translation>
    </message>
    <message>
        <location line="+1"/>
        <location line="+66"/>
        <source>C++ standard</source>
        <translation>C++ 标准</translation>
    </message>
    <message>
        <location line="-64"/>
        <source>Kit-global compile flags, one per line.</source>
        <translation>套件全局编译选项，每行一个。</translation>
    </message>
    <message>
        <location line="+1"/>
        <location line="+58"/>
        <source>Compile flags</source>
        <translation>编译选项</translation>
    </message>
    <message>
        <location line="-56"/>
        <source>Kit-global link flags, one per line.</source>
        <translation>套件全局链接选项，每行一个。</translation>
    </message>
    <message>
        <location line="+1"/>
        <location line="+57"/>
        <source>Link flags</source>
        <translation>链接选项</translation>
    </message>
    <message>
        <location line="-54"/>
        <source>Kit-specific git; empty uses the shared default.</source>
        <translation>套件专用 git；留空使用共享默认值。</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Extra git arguments, one per line.</source>
        <translation>额外的 git 参数，每行一个。</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Git arguments</source>
        <translation>Git 参数</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Clang-Format style</source>
        <translation>Clang-Format 风格</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Clangd fallback style</source>
        <translation>Clangd 回退风格</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Build configurations</source>
        <translation>构建配置</translation>
    </message>
    <message>
        <location line="+29"/>
        <source>Inherit kit flags</source>
        <translation>继承套件选项</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>When unchecked, this configuration replaces the kit&apos;s flags instead of extending them.</source>
        <translation>取消勾选后，此配置将替换套件的选项而不是扩展它们。</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>One flag per line.</source>
        <translation>每行一个选项。</translation>
    </message>
    <message>
        <location line="+13"/>
        <source>Build tool arguments</source>
        <translation>构建工具参数</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Used when the project does not define these arguments itself.</source>
        <translation>当项目未自行定义这些参数时使用。</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>One argument per line.</source>
        <translation>每行一个参数。</translation>
    </message>
    <message>
        <location line="+40"/>
        <source>Fonts</source>
        <translation>字体</translation>
    </message>
    <message>
        <location line="+9"/>
        <location line="+11"/>
        <source>(built-in default)</source>
        <translation>(内置默认)</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>Toolbar</source>
        <translation>工具栏</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Editor</source>
        <translation>编辑器</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Output</source>
        <translation>输出</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Files</source>
        <translation>文件</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>New-file encoding</source>
        <translation>新建文件编码</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Detection order, one name per line (modelled; the detector&apos;s actual order is fixed).
Known names: UTF-8, GB18030, GBK, Big5, Shift-JIS, EUC-KR, UTF-16LE, UTF-16BE, Windows-1252, ISO-8859-1</source>
        <translation>检测顺序，每行一个名称（仅建模；检测器的实际顺序固定）。
已知名称：UTF-8、GB18030、GBK、Big5、Shift-JIS、EUC-KR、UTF-16LE、UTF-16BE、Windows-1252、ISO-8859-1</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Detection priority</source>
        <translation>检测优先级</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Line ending</source>
        <translation>换行符</translation>
    </message>
    <message>
        <location line="+2"/>
        <location line="+314"/>
        <source>Plain Text</source>
        <translation>纯文本</translation>
    </message>
    <message>
        <location line="-312"/>
        <source>The type a new Untitled file starts as. Only plain text is built into the IDE; every other entry is contributed by a loaded language plugin and brings its highlighting and language server.</source>
        <translation>新未命名文件的起始类型。IDE 内置仅支持纯文本；其他条目由已加载的语言插件提供，并自带高亮和语言服务器。</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>New-file type</source>
        <translation>新建文件类型</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>What to do with a line longer than the editor is wide.
scroll — keep one line per row and scroll it sideways
wrap   — break it at the edge of the editing area</source>
        <translation>当一行比编辑器宽时的处理方式。
scroll——每行保持为一行并横向滚动
wrap   ——在编辑区域边缘换行</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Line longer than the editor</source>
        <translation>超长行的处理</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Show whitespace characters</source>
        <translation>显示空白字符</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Draw spaces as middle dots and tabs as arrows in the editor.</source>
        <translation>在编辑器中将空格绘制为中点，将制表符绘制为箭头。</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Show indent guides</source>
        <translation>显示缩进参考线</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Draw a muted vertical line at every indent stop of a line&apos;s leading whitespace.</source>
        <translation>在该行前导空白的每个缩进位置绘制一条淡色竖线。</translation>
    </message>
    <message>
        <location line="+14"/>
        <source>Interface language. The IDE uses Qt&apos;s translation system; a restart is needed for open windows to pick up the change.</source>
        <translation>界面语言。IDE 使用 Qt 的翻译系统；已打开的窗口需要重启才能应用更改。</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Language</source>
        <translation>语言</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Check that the compilers exist at start-up</source>
        <translation>启动时检查编译器是否存在</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>When enabled, start-up verifies the default kit&apos;s compilers and offers to open the settings when one is missing.</source>
        <translation>启用后，启动时会验证默认套件的编译器，并在缺失时提供打开设置的选项。</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Show the start-up page at launch</source>
        <translation>启动时显示起始页</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>The start page replaces the auto-opened Untitled tab at launch: it lists recently opened files and projects and the four ways to begin. When off, an empty Untitled editor opens.</source>
        <translation>起始页会替换启动时自动打开的未命名标签页：它列出最近打开的文件和项目以及四种开始方式。关闭时打开一个空的未命名编辑器。</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Reopen the previous session&apos;s files at launch</source>
        <translation>启动时重新打开上次会话的文件</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>When enabled, the files open at exit are recorded and reopened the next time LightC++ starts, taking the place of the start page. Unsaved (untitled) buffers are not restored.</source>
        <translation>启用后，退出时打开的文件会被记录并在下次 LightC++ 启动时重新打开，取代起始页。未保存（未命名）的缓冲区不会恢复。</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Check toolchains and kits at start-up</source>
        <translation>启动时检查工具链和套件</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>When enabled, the start-up page verifies every toolchain and enabled kit when it opens (compiler files exist, kit toolchain references resolve) and shows the progress inline.</source>
        <translation>启用后，起始页在打开时验证每个工具链和已启用的套件（编译器文件存在、套件工具链引用可解析），并内联显示进度。</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Auto-save modified files</source>
        <translation>自动保存已修改的文件</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Periodically write every modified buffer that already has a file name back to disk. Untitled buffers are not touched.</source>
        <translation>定期将每个已有文件名的已修改缓冲区写回磁盘。未命名缓冲区不受影响。</translation>
    </message>
    <message>
        <location line="+10"/>
        <source>
The save period in seconds.</source>
        <translation>
保存间隔（秒）。</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Auto-save period</source>
        <translation>自动保存间隔</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Program Output</source>
        <translation>程序输出</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Console Pauser</source>
        <translation>控制台暂停器</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>How the built program runs.
Program Output: its output is captured in the IDE&apos;s Program Output channel, with an input field for stdin.
</source>
        <translation>已构建程序的运行方式。
程序输出：其输出捕获到 IDE 的“程序输出”通道，并提供 stdin 输入框。
</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Console Pauser: it runs in its own console window via ConsolePauser.exe (copied next to the program when missing).
</source>
        <translation>控制台暂停器：通过 ConsolePauser.exe 在独立控制台窗口中运行（缺失时会复制到程序旁）。
</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>The other entries come from the editable terminal list below; an embedded terminal captures the output in the Program Output channel, while an external terminal is launched as a separate process.</source>
        <translation>其他条目来自下方可编辑的终端列表；嵌入式终端在“程序输出”通道捕获输出，而外部终端作为独立进程启动。</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Program output</source>
        <translation>程序输出</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Command + program path</source>
        <translation>命令 + 程序路径</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Embedded</source>
        <translation>嵌入式</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Terminals the program can run in. The command starts the shell or terminal emulator. Embedded terminals run in the Program Output channel: the program&apos;s path is typed in as the first line of input and the input field stays live for stdin. Non-embedded terminals are launched as separate processes.</source>
        <translation>程序可运行的终端。命令用于启动 shell 或终端模拟器。嵌入式终端在“程序输出”通道运行：程序路径作为第一行输入键入，输入框保持可用于 stdin。非嵌入式终端作为独立进程启动。</translation>
    </message>
    <message>
        <location line="+23"/>
        <source>New terminal</source>
        <translation>新建终端</translation>
    </message>
    <message>
        <location line="+13"/>
        <source>Delete the selected terminal</source>
        <translation>删除所选终端</translation>
    </message>
    <message>
        <location line="+22"/>
        <source>Terminals</source>
        <translation>终端</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Large-file limits</source>
        <translation>大文件限制</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>no limit</source>
        <translation>无限制</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Disable syntax highlighting above</source>
        <translation>超过此大小时禁用语法高亮</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Files larger than this get no syntax highlighting. 0 = no limit.</source>
        <translation>大于此大小的文件不进行语法高亮。0 = 无限制。</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Disable clangd indexing above</source>
        <translation>超过此大小时禁用 clangd 索引</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Files larger than this are not pushed to clangd&apos;s index. 0 = no limit.</source>
        <translation>大于此大小的文件不会推送到 clangd 索引。0 = 无限制。</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Disable clangd parsing above</source>
        <translation>超过此大小时禁用 clangd 解析</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Files larger than this are not parsed by clangd. 0 = no limit.</source>
        <translation>大于此大小的文件不会由 clangd 解析。0 = 无限制。</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Build</source>
        <translation>构建</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Next to the source file</source>
        <translation>源文件旁</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Folder where Compile Current File (F7) and Compile &amp; Run (F5) write the executable. Leave empty to put it next to the source file. A relative path is resolved against the source file&apos;s folder.</source>
        <translation>“编译当前文件 (F7)”与“编译并运行 (F5)”输出可执行文件的文件夹。留空则放在源文件旁。相对路径相对于源文件所在文件夹解析。</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Choose output folder</source>
        <translation>选择输出文件夹</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Single-file output folder</source>
        <translation>单文件输出文件夹</translation>
    </message>
    <message>
        <location line="+52"/>
        <location line="+1856"/>
        <source>Project settings</source>
        <translation>项目设置</translation>
    </message>
    <message>
        <location line="-1741"/>
        <source>Toolchain registry</source>
        <translation>工具链注册表</translation>
    </message>
    <message>
        <location line="+16"/>
        <source>Toolchains</source>
        <translation>工具链</translation>
    </message>
    <message>
        <location line="+47"/>
        <location line="+330"/>
        <source>%1: %2</source>
        <translation>%1：%2</translation>
    </message>
    <message>
        <location line="-294"/>
        <source>Config warnings: %1</source>
        <translation>配置警告：%1</translation>
    </message>
    <message>
        <location line="+51"/>
        <location line="+1555"/>
        <source>Unsaved changes</source>
        <translation>未保存的更改</translation>
    </message>
    <message>
        <location line="-1554"/>
        <source>Save changes in %1 before switching?</source>
        <translation>切换前保存 %1 中的更改？</translation>
    </message>
    <message>
        <location line="+189"/>
        <source>New Toolchain</source>
        <translation>新建工具链</translation>
    </message>
    <message>
        <location line="+19"/>
        <source>Remove toolchain</source>
        <translation>移除工具链</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Remove toolchain &quot;%1&quot;?</source>
        <translation>移除工具链“%1”？</translation>
    </message>
    <message>
        <location line="+40"/>
        <location line="+5"/>
        <source>Check toolchain</source>
        <translation>检查工具链</translation>
    </message>
    <message>
        <location line="-4"/>
        <source>Every tool named by &quot;%1&quot; exists on disk.</source>
        <translation>“%1”指定的每个工具在磁盘上都存在。</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Missing tools in &quot;%1&quot;:
%2</source>
        <translation>“%1”中缺少工具：
%2</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Find compilers in a folder</source>
        <translation>在文件夹中查找编译器</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>Scan options</source>
        <translation>扫描选项</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Recursion depth:</source>
        <translation>递归深度：</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Excluded folder names (comma separated):</source>
        <translation>排除的文件夹名称（逗号分隔）：</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>The scan never enters folders with these names, at any depth.</source>
        <translation>扫描不会进入这些名称的文件夹，任意深度均如此。</translation>
    </message>
    <message>
        <location line="+40"/>
        <source>Searching for compilers in %1…</source>
        <translation>正在 %1 中搜索编译器…</translation>
    </message>
    <message>
        <location line="+37"/>
        <source>No compilers found (depth %1).</source>
        <translation>未找到编译器（深度 %1）。</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Identify tools</source>
        <translation>识别工具</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>No compilers were found under
%1 (depth %2)</source>
        <translation>在 %1 下未找到编译器（深度 %2）</translation>
    </message>
    <message>
        <location line="+32"/>
        <source>All %1 toolchain(s) found are already in the list.</source>
        <translation>找到的全部 %1 个工具链都已在列表中。</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>Created %1 toolchain(s) under %2 (%3 already known)</source>
        <translation>在 %2 下创建了 %1 个工具链（%3 个已存在）</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Created %1 toolchain(s) under %2</source>
        <translation>在 %2 下创建了 %1 个工具链</translation>
    </message>
    <message>
        <location line="+203"/>
        <location line="+38"/>
        <source>(unnamed)</source>
        <translation>（未命名）</translation>
    </message>
    <message>
        <location line="+50"/>
        <source>Remove kit</source>
        <translation>移除套件</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Remove kit &quot;%1&quot;?</source>
        <translation>移除套件“%1”？</translation>
    </message>
    <message>
        <location line="+467"/>
        <source>Terminal %1</source>
        <translation>终端 %1</translation>
    </message>
    <message>
        <location line="+58"/>
        <source>Kit #%1 has an empty id.</source>
        <translation>套件 #%1 的 id 为空。</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Duplicate kit id &quot;%1&quot;.</source>
        <translation>套件 id “%1”重复。</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>Toolchain #%1 has an empty id.</source>
        <translation>工具链 #%1 的 id 为空。</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Duplicate toolchain id &quot;%1&quot;.</source>
        <translation>工具链 id “%1”重复。</translation>
    </message>
    <message>
        <location line="+10"/>
        <source>Toolchain &quot;%1&quot; has a relative path for %2. Use an absolute path or a command found on PATH.</source>
        <translation>工具链“%1”的 %2 路径是相对路径。请使用绝对路径或 PATH 中的命令。</translation>
    </message>
    <message>
        <location line="+28"/>
        <source>Kit &quot;%1&quot; inherits a toolchain but names none.</source>
        <translation>套件“%1”继承工具链但未指定。</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Kit &quot;%1&quot; inherits from toolchain &quot;%2&quot;, which does not exist.</source>
        <translation>套件“%1”继承自工具链“%2”，但该工具链不存在。</translation>
    </message>
    <message>
        <location line="+20"/>
        <source>The %1 layer has no directory.</source>
        <translation>%1 层没有目录。</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Cannot create directory %1.</source>
        <translation>无法创建目录 %1。</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>Cannot write %1.</source>
        <translation>无法写入 %1。</translation>
    </message>
    <message>
        <location line="+65"/>
        <source>Saved to %1</source>
        <translation>已保存到 %1</translation>
    </message>
    <message>
        <location line="+145"/>
        <source>There are unsaved settings changes.</source>
        <translation>设置有未保存的更改。</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Save</source>
        <translation>保存</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Don&apos;t Save</source>
        <translation>不保存</translation>
    </message>
    <message>
        <source>Inherited (not set)</source>
        <translation>继承（未设置）</translation>
    </message>
    <message>
        <source>Inherited: %1</source>
        <translation>继承：%1</translation>
    </message>
    <message>
        <source>CMake generator</source>
        <translation>CMake 生成器</translation>
    </message>
    <message>
        <source>Preferred CMake generator. Leave empty to reuse the existing CMakeCache.txt generator or auto-detect (Ninja if available, otherwise CMake&apos;s default).</source>
        <translation>首选的 CMake 生成器。留空则复用现有 CMakeCache.txt 中的生成器或自动检测（优先使用 Ninja，否则使用 CMake 默认值）。</translation>
    </message>
    <message>
        <source>The toolchain this kit inherits, as defined in the Toolchains section of the C/C++ Toolchain page.</source>
        <translation>此套件继承的工具链，定义在 C/C++ 工具链页面的“工具链”区域。</translation>
    </message>
    <message>
        <source>Kits select the compiler and build tools for a project. Reusable toolchains live in the Toolchains section of the C/C++ Toolchain page; a kit can inherit one and override single tools.</source>
        <translation>套件为一个项目选择编译器和构建工具。可复用工具链位于 C/C++ 工具链页面的“工具链”区域；套件可以继承一个工具链并覆盖单个工具。</translation>
    </message>
    <message>
        <source>The toolchain this kit inherits, as defined in the toolchain registry on the C/C++ Toolchain page.</source>
        <translation>此 Kit 继承的工具链，定义在 C/C++ 工具链页面上的工具链注册表中。</translation>
    </message>
    <message>
        <source>Kits select the compiler and build tools for a project. The reusable toolchain registry lives on the C/C++ Toolchain page; a kit inherits one and can override single tools. Each language's settings page can override individual executables on top.</source>
        <translation>Kit 为项目选择编译器和构建工具。可复用的工具链注册表位于 C/C++ 工具链页面；Kit 可以继承其中一个，并覆盖单个工具。各语言的设置页面还可以在此基础上覆盖单个可执行文件。</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::TemplatePage</name>
    <message>
        <location filename="../Source/ProjectWizard.cpp" line="-863"/>
        <source>Choose a template</source>
        <translation>选择模板</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Choose the project type to create. The list comes from the loaded language plugins.</source>
        <translation>选择要创建的项目类型。列表由已加载的语言插件提供。</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Search templates (Alt+S)</source>
        <translation>搜索模板 (Alt+S)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Clear all (C)</source>
        <translation>全部清除(C)</translation>
    </message>
    <message>
        <location line="+96"/>
        <source>All languages</source>
        <translation>所有语言</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>All platforms</source>
        <translation>所有平台</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>All project types</source>
        <translation>所有项目类型</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::TestController</name>
    <message>
        <location filename="../Source/TestController.cpp" line="+38"/>
        <source>(timed out after %1 s — killing the test process)</source>
        <translation>（%1 秒后超时 — 正在终止测试进程）</translation>
    </message>
    <message>
        <location line="+46"/>
        <source>No test framework adapter is loaded, so the tests cannot be listed.</source>
        <translation>未加载测试框架适配器，因此无法列出测试。</translation>
    </message>
    <message>
        <location line="+5"/>
        <location line="+34"/>
        <source>No test executable is configured.</source>
        <translation>未配置测试可执行文件。</translation>
    </message>
    <message>
        <location line="-25"/>
        <source>%1 cannot list its cases; Run All still runs the whole binary.</source>
        <translation>%1 无法列出其测试用例；“全部运行”仍会运行整个二进制文件。</translation>
    </message>
    <message>
        <location line="+20"/>
        <source>No test framework adapter is loaded, so the tests cannot be run.</source>
        <translation>未加载测试框架适配器，因此无法运行测试。</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>%1 does not know how to run a test binary.</source>
        <translation>%1 不知道如何运行测试二进制文件。</translation>
    </message>
    <message>
        <location line="+23"/>
        <source>(stopped by the user)</source>
        <translation>（已被用户停止）</translation>
    </message>
    <message>
        <location line="+58"/>
        <source>(could not start the test process: %1)</source>
        <translation>（无法启动测试进程：%1）</translation>
    </message>
    <message>
        <location line="+16"/>
        <source>(output truncated at %1 MB)</source>
        <translation>（输出已截断于 %1 MB）</translation>
    </message>
    <message>
        <location line="+57"/>
        <source>%1 could not list the cases (exit code %2).</source>
        <translation>%1 无法列出用例（退出码 %2）。</translation>
    </message>
    <message>
        <location line="+14"/>
        <source>(no results)</source>
        <translation>（无结果）</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>timed out</source>
        <translation>超时</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>the adapter recognised no output</source>
        <translation>适配器未识别到输出</translation>
    </message>
    <message>
        <source>The last run had no failures to re-run.</source>
        <translation>上次运行没有可重跑的失败用例。</translation>
    </message>
    <message>
        <source>benchmark %1: mean %2</source>
        <translation>基准测试 %1：平均值 %2</translation>
    </message>
    <message>
        <source> (+/- %1)</source>
        <translation> (+/- %1)</translation>
    </message>
    <message>
        <source>(cannot create a directory for the %1 report; reading the plain output instead)</source>
        <translation>（无法为 %1 报告创建目录；改为读取纯文本输出）</translation>
    </message>
    <message>
        <source>No test framework adapter is loaded, so the failed cases cannot be re-run.</source>
        <translation>未加载测试框架适配器，无法重新运行失败的用例。</translation>
    </message>
    <message>
        <source>%1 cannot select several cases in one run; re-run them one at a time.</source>
        <translation>%1 无法在一次运行中选择多个用例；请逐个重新运行。</translation>
    </message>
    <message>
        <source>(the %1 report was empty or unreadable; using the plain output)</source>
        <translation>（%1 报告为空或不可读；改用纯文本输出）</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::TestExplorer</name>
    <message>
        <location filename="../Source/TestExplorer.cpp" line="+88"/>
        <source>Which adapter reads this binary&apos;s output</source>
        <translation>使用哪个适配器读取此二进制文件的输出</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Test binary, or build directory for CTest</source>
        <translation>测试二进制文件，或 CTest 的构建目录</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>...</source>
        <translation>...</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Select the test executable</source>
        <translation>选择测试可执行文件</translation>
    </message>
    <message>
        <location line="+14"/>
        <source> s</source>
        <translation> 秒</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Kill a discovery or run that takes longer</source>
        <translation>终止耗时过长的发现或运行</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>Refresh</source>
        <translation>刷新</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Ask the binary for its list of cases</source>
        <translation>向二进制文件请求其用例列表</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Run All</source>
        <translation>全部运行</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Run Selected</source>
        <translation>运行所选</translation>
    </message>
    <message>
        <location line="+10"/>
        <source>Rerun</source>
        <translation>重新运行</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Repeat the last run, including its filter</source>
        <translation>重复上次运行，包括其筛选条件</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Stop</source>
        <translation>停止</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>Filter cases</source>
        <translation>筛选用例</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Test</source>
        <translation>测试</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Status</source>
        <translation>状态</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Time</source>
        <translation>时间</translation>
    </message>
    <message>
        <location line="+34"/>
        <location line="+322"/>
        <source>No tests discovered yet.</source>
        <translation>尚未发现测试。</translation>
    </message>
    <message>
        <location line="-196"/>
        <source>not run</source>
        <translation>未运行</translation>
    </message>
    <message>
        <location line="+145"/>
        <source>Coverage %1% (%2/%3 lines)</source>
        <translation>覆盖率 %1%（%2/%3 行）</translation>
    </message>
    <message>
        <location line="+52"/>
        <source>%1 case(s) — not run</source>
        <translation>%1 个用例 — 未运行</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>%1 passed</source>
        <translation>%1 个通过</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>, %1 failed</source>
        <translation>，%1 个失败</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>, %1 skipped</source>
        <translation>，%1 个跳过</translation>
    </message>
    <message>
        <location line="+3"/>
        <source> — %1</source>
        <translation> — %1</translation>
    </message>
    <message>
        <source>Test preset from CMakePresets.json / CTestPresets.json</source>
        <translation>来自 CMakePresets.json / CTestPresets.json 的测试预设</translation>
    </message>
    <message>
        <source>serial</source>
        <translation>串行</translation>
    </message>
    <message>
        <source>Cases run at once (ctest -j); 0 runs them serially</source>
        <translation>同时运行的用例数（ctest -j）；0 表示串行</translation>
    </message>
    <message>
        <source>(no preset)</source>
        <translation>（无预设）</translation>
    </message>
    <message>
        <source>Rerun Failed</source>
        <translation>重新运行失败项</translation>
    </message>
    <message>
        <source>Run only the cases that failed in the last run</source>
        <translation>仅运行上次运行中失败的用例</translation>
    </message>
</context>
<context>
    <name>LightCpp::Plugin::CppBase::CppBasePlugin</name>
    <message>
        <location filename="../../../plugins/ide/CppBasePlugin/CppBasePlugin.cpp" line="+38"/>
        <source>C/C++ Base</source>
        <translation>C/C++ 基础支持</translation>
    </message>
    <message>
        <location line="+37"/>
        <source>C++</source>
        <translation>C++</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>C</source>
        <translation>C</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>C/C++ Header</source>
        <translation>C/C++ 头文件</translation>
    </message>
    <message>
        <location line="+30"/>
        <source>C++ (CMake console app)</source>
        <translation>C++（CMake 控制台应用）</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>A CMakeLists.txt and src/main.cpp that build with the active kit&apos;s compiler.</source>
        <translation>包含 CMakeLists.txt 和 src/main.cpp，可使用活动套件的编译器构建。</translation>
    </message>
</context>
<context>
    <name>LightCpp::Plugins::Basics::SimpleLanguage</name>
    <message>
        <location filename="../../../plugins/ide/LanguageBasics/SimpleLanguage.cpp" line="+39"/>
        <source>JSON</source>
        <translation>JSON</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>YAML</source>
        <translation>YAML</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>CSS</source>
        <translation>CSS</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>HTML</source>
        <translation>HTML</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>JavaScript</source>
        <translation>JavaScript</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>TypeScript</source>
        <translation>TypeScript</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Java</source>
        <translation>Java</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Python</source>
        <translation>Python</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Go</source>
        <translation>Go</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Rust</source>
        <translation>Rust</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Zig</source>
        <translation>Zig</translation>
    </message>
    <message>
        <source>INI</source>
        <translation>INI</translation>
    </message>
    <message>
        <source>%1 Tools</source>
        <translation>%1 工具</translation>
    </message>
    <message>
        <source>Languages</source>
        <translation>语言</translation>
    </message>
    <message>
        <source>Tools</source>
        <translation>工具</translation>
    </message>
    <message>
        <source>The language server this plugin starts. Empty means the plugin resolves the tool from PATH.</source>
        <translation>此插件启动的语言服务器。留空表示由插件从 PATH 解析工具。</translation>
    </message>
    <message>
        <source>Language server (%1)</source>
        <translation>语言服务器 (%1)</translation>
    </message>
    <message>
        <source>Executable of the language server; empty = PATH</source>
        <translation>语言服务器可执行文件；留空 = PATH</translation>
    </message>
    <message>
        <source>Language server</source>
        <translation>语言服务器</translation>
    </message>
    <message>
        <source>Arguments appended to the language-server command line, one per line.</source>
        <translation>追加到语言服务器命令行的参数，每行一个。</translation>
    </message>
    <message>
        <source>Extra arguments</source>
        <translation>额外参数</translation>
    </message>
    <message>
        <source>One argument per line</source>
        <translation>每行一个参数</translation>
    </message>
</context>
<context>
    <name>LightCpp::Plugins::Cxx::CxxLanguagePlugin</name>
    <message>
        <location filename="../../../plugins/ide/CxxLanguagePlugin/CxxLanguagePlugin.cpp" line="+56"/>
        <source>C/C++ language support ready (%1 extensions).</source>
        <translation>C/C++ 语言支持就绪（%1 个扩展名）。</translation>
    </message>
    <message>
        <location line="+21"/>
        <source>C/C++</source>
        <translation>C/C++</translation>
    </message>
</context>
<context>
    <name>LspLocationsDialog</name>
    <message>
        <location filename="../Source/LspLocationsDialog.cpp" line="+48"/>
        <source>Location</source>
        <translation>位置</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Line</source>
        <translation>行</translation>
    </message>
    <message>
        <location line="+43"/>
        <source>No results.</source>
        <translation>无结果。</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>%1 results (showing the first %2).</source>
        <translation>%1 个结果（显示前 %2 个）。</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>%1 results.</source>
        <translation>%1 个结果。</translation>
    </message>
</context>
<context>
    <name>MainWindow</name>
    <message>
        <location filename="../Source/MainWindow.cpp" line="+186"/>
        <source>No C/C++ formatter is available. Install the Clang Core plugin and make sure clang-format is on PATH.</source>
        <translation>没有可用的 C/C++ 格式化程序。请安装 Clang Core 插件并确保 clang-format 位于 PATH 中。</translation>
    </message>
    <message>
        <location line="+172"/>
        <source>Explorer</source>
        <translation>资源管理器</translation>
    </message>
    <message>
        <location line="+2"/>
        <location line="+10096"/>
        <source>Project</source>
        <translation>项目</translation>
    </message>
    <message>
        <location line="-10094"/>
        <source>Git</source>
        <translation>Git</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Debug</source>
        <translation>调试</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Tests</source>
        <translation>测试</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Outline</source>
        <translation>大纲</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Plugins</source>
        <translation>插件</translation>
    </message>
    <message>
        <location line="+100"/>
        <source>language server started</source>
        <translation>语言服务器已启动</translation>
    </message>
    <message>
        <location line="+55"/>
        <source>%1: %2 error(s), %3 warning(s)</source>
        <translation>%1：%2 个错误，%3 个警告</translation>
    </message>
    <message>
        <location line="+49"/>
        <source>No definition found at that position.</source>
        <translation>在该位置未找到定义。</translation>
    </message>
    <message>
        <location line="+20"/>
        <source>Nothing found at that position.</source>
        <translation>在该位置未找到任何内容。</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>Go to Declaration</source>
        <translation>转到声明</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Go to Implementation</source>
        <translation>转到实现</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Find References</source>
        <translation>查找引用</translation>
    </message>
    <message>
        <location line="+44"/>
        <source>Rename: the server cannot rename this symbol here</source>
        <translation>重命名：服务器无法在此处重命名该符号</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Renamed: %1 edit(s) applied</source>
        <translation>已重命名：应用了 %1 处编辑</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Rename: no matching open document to edit</source>
        <translation>重命名：没有匹配的已打开文档可编辑</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Rename skipped %1 file(s) that are not open in a tab</source>
        <translation>重命名跳过了 %1 个未在标签页中打开的文件</translation>
    </message>
    <message>
        <location line="+28"/>
        <source>Quick fix: the server only offered command-based fixes, which are not supported</source>
        <translation>快速修复：服务器仅提供了基于命令的修复，当前不支持</translation>
    </message>
    <message>
        <location line="+21"/>
        <source>Quick fix: %1 edit(s) applied</source>
        <translation>快速修复：应用了 %1 处编辑</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Quick fix: nothing to apply</source>
        <translation>快速修复：没有可应用的内容</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Quick fix skipped %1 file(s) that are not open</source>
        <translation>快速修复跳过了 %1 个未打开的文件</translation>
    </message>
    <message>
        <location line="+13"/>
        <source>language server error: %1</source>
        <translation>语言服务器错误：%1</translation>
    </message>
    <message>
        <location line="+108"/>
        <source>--- locals / arguments ---</source>
        <translation>--- 局部变量 / 参数 ---</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>(none in this frame)</source>
        <translation>（此帧中无）</translation>
    </message>
    <message>
        <location line="+18"/>
        <source>--- call stack ---</source>
        <translation>--- 调用栈 ---</translation>
    </message>
    <message>
        <location line="+32"/>
        <source>--- registers ---</source>
        <translation>--- 寄存器 ---</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>--- threads ---</source>
        <translation>--- 线程 ---</translation>
    </message>
    <message>
        <location line="+15"/>
        <source>%1  =&gt;  %2</source>
        <translation>%1  =&gt;  %2</translation>
    </message>
    <message>
        <location line="+3"/>
        <location line="+5"/>
        <source>(no value)</source>
        <translation>（无值）</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>--- memory at %1 ---</source>
        <translation>--- %1 处的内存 ---</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>--- disassembly of %1 ---</source>
        <translation>--- %1 的反汇编 ---</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>(%1: %2)</source>
        <translation>（%1：%2）</translation>
    </message>
    <message>
        <location line="+2"/>
        <location line="+2453"/>
        <source>%1: %2</source>
        <translation>%1：%2</translation>
    </message>
    <message>
        <location line="-2421"/>
        <source>This debugger&apos;s plugin cannot read memory.</source>
        <translation>此调试器插件无法读取内存。</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>This debugger&apos;s plugin cannot disassemble.</source>
        <translation>此调试器插件无法反汇编。</translation>
    </message>
    <message>
        <location line="+28"/>
        <source>(no inspection dialect)</source>
        <translation>（无检查方言）</translation>
    </message>
    <message>
        <location line="+43"/>
        <source>(listing test cases…)</source>
        <translation>（正在列出测试用例…）</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>(running every case…)</source>
        <translation>（正在运行所有用例…）</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>(running %1)</source>
        <translation>（正在运行 %1）</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>(the run did not finish)</source>
        <translation>（运行未完成）</translation>
    </message>
    <message>
        <location line="+47"/>
        <source>The failure points at %1, which does not exist.</source>
        <translation>失败点指向 %1，但该文件不存在。</translation>
    </message>
    <message>
        <location line="+50"/>
        <source>(no program is running — input was discarded)</source>
        <translation>（没有正在运行的程序——输入已丢弃）</translation>
    </message>
    <message>
        <location line="+16"/>
        <source>(no terminal session is running — input was discarded)
</source>
        <translation>（没有正在运行的终端会话——输入已丢弃）
</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>(no debug session is running — input was discarded)</source>
        <translation>（没有正在运行的调试会话——输入已丢弃）</translation>
    </message>
    <message>
        <location line="+72"/>
        <source>--- git status (abandoned) ---</source>
        <translation>--- git 状态（已放弃） ---</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>--- git status (failed to start) ---</source>
        <translation>--- git 状态（启动失败） ---</translation>
    </message>
    <message>
        <location line="+34"/>
        <location line="+4"/>
        <location line="+12364"/>
        <location line="+545"/>
        <location line="+147"/>
        <source>Settings: %1</source>
        <translation>设置：%1</translation>
    </message>
    <message>
        <location line="-12975"/>
        <source>Compiler not found</source>
        <translation>未找到编译器</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>The default kit&apos;s compiler(s) cannot be found:
%1

Locate an installed toolchain in the settings, or download one.</source>
        <translation>找不到默认套件的编译器：
%1

请在设置中定位已安装的工具链，或下载一个。</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Open toolchain settings</source>
        <translation>打开工具链设置</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Download LLVM...</source>
        <translation>下载 LLVM...</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Open the LLVM download page in your browser?</source>
        <translation>是否在浏览器中打开 LLVM 下载页面？</translation>
    </message>
    <message>
        <location line="+110"/>
        <location line="+8"/>
        <source>Start Page</source>
        <translation>起始页</translation>
    </message>
    <message>
        <location line="+179"/>
        <source>Toolchain %1</source>
        <translation>工具链 %1</translation>
    </message>
    <message>
        <location line="+20"/>
        <location line="+20"/>
        <location line="+3791"/>
        <source>no compiler configured</source>
        <translation>未配置编译器</translation>
    </message>
    <message>
        <location line="-3798"/>
        <source>Kit %1</source>
        <translation>套件 %1</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>toolchain &apos;%1&apos; not found</source>
        <translation>未找到工具链“%1”</translation>
    </message>
    <message>
        <location line="+204"/>
        <source>&lt;p&gt;&lt;b&gt;%1&lt;/b&gt; &lt;code&gt;%2&lt;/code&gt;&lt;br/&gt;%3&lt;/p&gt;</source>
        <translation>&lt;p&gt;&lt;b&gt;%1&lt;/b&gt; &lt;code&gt;%2&lt;/code&gt;&lt;br/&gt;%3&lt;/p&gt;</translation>
    </message>
    <message>
        <location line="+13"/>
        <source>Plugin Requests External Access</source>
        <translation>插件请求外部访问权限</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>&lt;p&gt;&lt;b&gt;%1&lt;/b&gt; %2 asks for permissions that let it reach outside the IDE:&lt;/p&gt;%3&lt;p&gt;Only allow this if you trust where the plugin came from. You can change the decision later by removing the plugin.&lt;/p&gt;</source>
        <translation>&lt;p&gt;&lt;b&gt;%1&lt;/b&gt; 请求获得访问 IDE 外部资源的权限：&lt;/p&gt;%3&lt;p&gt;仅当您信任该插件的来源时才允许。之后可以通过移除插件来更改此决定。&lt;/p&gt;</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Allow</source>
        <translation>允许</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Do Not Load</source>
        <translation>不加载</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Plugin blocked (external access not allowed): %1</source>
        <translation>已阻止插件（不允许外部访问）：%1</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Plugin access allowed: %1 (%2)</source>
        <translation>已允许插件访问：%1（%2）</translation>
    </message>
    <message>
        <location line="+30"/>
        <source>Plugin disabled (unloaded): %1</source>
        <translation>插件已禁用（已卸载）：%1</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Plugin disabled — takes effect after a restart: %1</source>
        <translation>插件已禁用——重启后生效：%1</translation>
    </message>
    <message>
        <location line="+45"/>
        <source>Plugin enabled (loaded): %1</source>
        <translation>插件已启用（已加载）：%1</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Plugin %1 failed to load: %2</source>
        <translation>插件 %1 加载失败：%2</translation>
    </message>
    <message>
        <location line="+20"/>
        <source>Plugin enabled — takes effect after a restart: %1</source>
        <translation>插件已启用——重启后生效：%1</translation>
    </message>
    <message>
        <location line="+26"/>
        <source>Plugin file is locked — it will be deleted on the next start: %1</source>
        <translation>插件文件被锁定——将在下次启动时删除：%1</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Plugin uninstalled: %1</source>
        <translation>插件已卸载：%1</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Plugin unloaded: %1</source>
        <translation>插件已卸载：%1</translation>
    </message>
    <message>
        <location line="+34"/>
        <source>No plugins directory next to the executable — using the build tree one: %1</source>
        <translation>可执行文件旁没有插件目录——改用构建树目录：%1</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Plugin directory does not exist: %1 — shared-library and Lua plugins are unavailable.</source>
        <translation>插件目录不存在：%1——共享库和 Lua 插件不可用。</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Plugin directory: %1</source>
        <translation>插件目录：%1</translation>
    </message>
    <message>
        <location line="+20"/>
        <source>Deleted on start-up as requested earlier: %1</source>
        <translation>已按先前请求在启动时删除：%1</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Still cannot delete (will retry next start): %1</source>
        <translation>仍无法删除（将在下次启动时重试）：%1</translation>
    </message>
    <message>
        <location line="+30"/>
        <location line="+8"/>
        <source>Plugin error: %1</source>
        <translation>插件错误：%1</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Plugin loaded: %1 %2 (%3)</source>
        <translation>插件已加载：%1 %2（%3）</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>No plugins found.</source>
        <translation>未找到插件。</translation>
    </message>
    <message>
        <location line="+36"/>
        <source>No folder is open.</source>
        <translation>未打开文件夹。</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Open a folder to see its Git repository here.</source>
        <translation>打开文件夹以在此查看其 Git 仓库。</translation>
    </message>
    <message>
        <location line="+6"/>
        <location line="+7878"/>
        <source>Open Folder</source>
        <translation>打开文件夹</translation>
    </message>
    <message>
        <location line="-7856"/>
        <source>Initialise a repository here, or clone one from a remote.</source>
        <translation>在此初始化仓库，或从远程克隆一个。</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Create Repository...</source>
        <translation>创建仓库...</translation>
    </message>
    <message>
        <location line="+25"/>
        <source>No branch</source>
        <translation>无分支</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Sync Changes</source>
        <translation>同步更改</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Pull</source>
        <translation>拉取</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Push</source>
        <translation>推送</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Fetch</source>
        <translation>获取</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>More Git Actions</source>
        <translation>更多 Git 操作</translation>
    </message>
    <message>
        <location line="+3"/>
        <location line="+63"/>
        <source>Stage All Changes</source>
        <translation>暂存所有更改</translation>
    </message>
    <message>
        <location line="-61"/>
        <location line="+69"/>
        <source>Unstage All Changes</source>
        <translation>取消暂存所有更改</translation>
    </message>
    <message>
        <location line="-66"/>
        <location line="+74"/>
        <source>Refresh</source>
        <translation>刷新</translation>
    </message>
    <message>
        <location line="-71"/>
        <source>Branches, Tags, Remotes, Stash...</source>
        <translation>分支、标签、远程、贮藏...</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>History...</source>
        <translation>历史...</translation>
    </message>
    <message>
        <location line="+14"/>
        <source>Message (Ctrl+Enter to commit)</source>
        <translation>提交信息（Ctrl+Enter 提交）</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>Sign commit (GPG)</source>
        <translation>签名提交 (GPG)</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Pass -S to git commit; the signing key is user.signingkey</source>
        <translation>向 git commit 传递 -S；签名密钥为 user.signingkey</translation>
    </message>
    <message>
        <location line="+4"/>
        <location line="+9015"/>
        <source>Commit</source>
        <translation>提交</translation>
    </message>
    <message>
        <location line="-9006"/>
        <location line="+8650"/>
        <source>Changes</source>
        <translation>更改</translation>
    </message>
    <message>
        <location line="-8569"/>
        <source>A plugin change takes effect after a restart.</source>
        <translation>插件更改将在重启后生效。</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Restart IDE</source>
        <translation>重启 IDE</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Close this window and start LightC++ again</source>
        <translation>关闭此窗口并重新启动 LightC++</translation>
    </message>
    <message>
        <location line="+111"/>
        <source>Disabled</source>
        <translation>已禁用</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Not loaded</source>
        <translation>未加载</translation>
    </message>
    <message>
        <location line="+25"/>
        <source>Enable</source>
        <translation>启用</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Disable</source>
        <translation>禁用</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Uninstall</source>
        <translation>卸载</translation>
    </message>
    <message>
        <location line="+173"/>
        <source>the active buffer has no file path yet</source>
        <translation>当前缓冲区还没有文件路径</translation>
    </message>
    <message>
        <location line="+20"/>
        <source>there is no active editor</source>
        <translation>没有活动的编辑器</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>the active buffer has no file path yet; save it with Save As first</source>
        <translation>当前缓冲区还没有文件路径；请先使用“另存为”保存</translation>
    </message>
    <message>
        <location line="+10"/>
        <source>the file could not be written</source>
        <translation>无法写入文件</translation>
    </message>
    <message>
        <location line="+33"/>
        <source>Plugin: no action named %1</source>
        <translation>插件：没有名为 %1 的操作</translation>
    </message>
    <message>
        <location line="+34"/>
        <location line="+2202"/>
        <source>Plugin: no menu named %1</source>
        <translation>插件：没有名为 %1 的菜单</translation>
    </message>
    <message>
        <location line="-2194"/>
        <source>&amp;Plugins</source>
        <translation>插件(&amp;P)</translation>
    </message>
    <message>
        <location line="+106"/>
        <source>no destination buffer was supplied</source>
        <translation>未提供目标缓冲区</translation>
    </message>
    <message>
        <location line="+28"/>
        <source>no program was named</source>
        <translation>未指定程序</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>plugin &quot;%1&quot; did not declare the process.execute permission</source>
        <translation>插件“%1”未声明 process.execute 权限</translation>
    </message>
    <message>
        <location line="+3"/>
        <location line="+145"/>
        <source>Plugin %1: %2</source>
        <translation>插件 %1：%2</translation>
    </message>
    <message>
        <location line="-2"/>
        <source>plugin &quot;%1&quot; did not declare the network permission</source>
        <translation>插件“%1”未声明网络权限</translation>
    </message>
    <message>
        <location line="+13"/>
        <source>only http and https URLs are supported</source>
        <translation>仅支持 http 和 https URL</translation>
    </message>
    <message>
        <location line="+32"/>
        <source>the HTTP request could not be created</source>
        <translation>无法创建 HTTP 请求</translation>
    </message>
    <message>
        <location line="+30"/>
        <source>Plugin HTTP request failed: %1</source>
        <translation>插件 HTTP 请求失败：%1</translation>
    </message>
    <message>
        <location line="+76"/>
        <source>Failed</source>
        <translation>失败</translation>
    </message>
    <message>
        <location line="+28"/>
        <location line="+42"/>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <location line="-40"/>
        <source>Ask the plugin to stop this task</source>
        <translation>要求插件停止此任务</translation>
    </message>
    <message>
        <location line="+39"/>
        <source>Cancelling…</source>
        <translation>正在取消…</translation>
    </message>
    <message>
        <location line="+1118"/>
        <source>Downloaded %1 to %2</source>
        <translation>已将 %1 下载到 %2</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Download failed: %1</source>
        <translation>下载失败：%1</translation>
    </message>
    <message>
        <location line="+166"/>
        <location line="+5"/>
        <source>Dismiss</source>
        <translation>忽略</translation>
    </message>
    <message>
        <location line="+36"/>
        <source>Plugin: no command named %1</source>
        <translation>插件：没有名为 %1 的命令</translation>
    </message>
    <message>
        <location line="+11"/>
        <location line="+54"/>
        <location line="+21"/>
        <source>Open this link in your browser?

%1</source>
        <translation>是否在浏览器中打开此链接？

%1</translation>
    </message>
    <message>
        <location line="-73"/>
        <location line="+51"/>
        <location line="+21"/>
        <source>Open external link</source>
        <translation>打开外部链接</translation>
    </message>
    <message>
        <location line="-60"/>
        <source>Download tool</source>
        <translation>下载工具</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Download %1?</source>
        <translation>下载 %1？</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>Run this program?

%1</source>
        <translation>运行此程序？

%1</translation>
    </message>
    <message>
        <location line="+2"/>
        <location line="+7"/>
        <source>Run external program</source>
        <translation>运行外部程序</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Could not start %1</source>
        <translation>无法启动 %1</translation>
    </message>
    <message>
        <location line="+62"/>
        <source>Save downloaded tool</source>
        <translation>保存下载的工具</translation>
    </message>
    <message>
        <location line="+1"/>
        <location filename="../Source/ProjectFileFilters.cpp" line="+12"/>
        <location line="+23"/>
        <source>All files (*)</source>
        <translation>所有文件 (*)</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Cancelled</source>
        <translation>已取消</translation>
    </message>
    <message>
        <location line="+87"/>
        <source>cannot write %1</source>
        <translation>无法写入 %1</translation>
    </message>
    <message>
        <location line="+96"/>
        <source>Plugin: refused to write setting %1</source>
        <translation>插件：拒绝写入设置 %1</translation>
    </message>
    <message>
        <location line="+8"/>
        <location line="+19"/>
        <source>Plugin: cannot write preferences for setting %1</source>
        <translation>插件：无法写入设置 %1 的首选项</translation>
    </message>
    <message>
        <location line="-6"/>
        <source>Plugin: refused to clear setting %1</source>
        <translation>插件：拒绝清除设置 %1</translation>
    </message>
    <message>
        <location line="+114"/>
        <source>LightC++ IDE</source>
        <translation>LightC++ IDE</translation>
    </message>
    <message>
        <location line="+276"/>
        <location line="+65"/>
        <location line="+5"/>
        <location line="+20"/>
        <location line="+8"/>
        <location line="+13"/>
        <source>Create Project</source>
        <translation>创建项目</translation>
    </message>
    <message>
        <location line="-110"/>
        <source>No loaded plugin can create a project. Enable a language plugin (C++, Rust, Go, Zig, …) in the Plugins panel.</source>
        <translation>没有已加载的插件可以创建项目。请在插件面板中启用语言插件（C++、Rust、Go、Zig 等）。</translation>
    </message>
    <message>
        <location line="+65"/>
        <source>A name and a location are required.</source>
        <translation>需要名称和位置。</translation>
    </message>
    <message>
        <location line="+5"/>
        <location filename="../Source/ProjectScaffolding.cpp" line="+52"/>
        <source>Cannot create %1.</source>
        <translation>无法创建 %1。</translation>
    </message>
    <message>
        <location line="+20"/>
        <source>The project was created, but the class files could not be generated:
%1</source>
        <translation>项目已创建，但无法生成类文件：
%1</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>The plugin could not create the project.</source>
        <translation>插件无法创建项目。</translation>
    </message>
    <message>
        <location line="+13"/>
        <source>The project was created, but Git could not be initialized:
%1</source>
        <translation>项目已创建，但无法初始化 Git：
%1</translation>
    </message>
    <message>
        <location line="+117"/>
        <location line="+2325"/>
        <location line="+31"/>
        <location line="+3158"/>
        <source>Unsaved Changes</source>
        <translation>未保存的更改</translation>
    </message>
    <message>
        <location line="-5513"/>
        <location line="+2325"/>
        <location line="+31"/>
        <source>File &quot;%1&quot; has unsaved changes. Save?</source>
        <translation>文件“%1”有未保存的更改。是否保存？</translation>
    </message>
    <message>
        <location line="-2318"/>
        <source>--- Closing: %1 of %2 running process(es) would not stop; they may still be running ---</source>
        <translation>--- 正在关闭：%1 / %2 个运行中的进程无法停止；它们可能仍在运行 ---</translation>
    </message>
    <message>
        <location line="+70"/>
        <source>&amp;New</source>
        <translation>新建(&amp;N)</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Open &amp;Folder...</source>
        <translation>打开文件夹(&amp;F)...</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Show a folder in the Explorer; open it as a project if it holds one</source>
        <translation>在资源管理器中显示文件夹；如果其中包含项目则将其作为项目打开</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>&amp;Open...</source>
        <translation>打开(&amp;O)...</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>&amp;Save</source>
        <translation>保存(&amp;S)</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Save &amp;As...</source>
        <translation>另存为(&amp;A)...</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Save A&amp;ll</source>
        <translation>全部保存(&amp;L)</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>E&amp;xit</source>
        <translation>退出(&amp;X)</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>&amp;Explorer Panel</source>
        <translation>资源管理器面板(&amp;E)</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>&amp;Output Panel</source>
        <translation>输出面板(&amp;O)</translation>
    </message>
    <message>
        <location line="+34"/>
        <source>&amp;Project Panel</source>
        <translation>项目面板(&amp;P)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>&amp;Git Panel</source>
        <translation>Git 面板(&amp;G)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>&amp;Debug Panel</source>
        <translation>调试面板(&amp;D)</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Te&amp;sts Panel</source>
        <translation>测试面板(&amp;S)</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>O&amp;utline Panel</source>
        <translation>大纲面板(&amp;U)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>P&amp;lugins Panel</source>
        <translation>插件面板(&amp;L)</translation>
    </message>
    <message>
        <location line="+14"/>
        <source>&amp;Syntax Check</source>
        <translation>语法检查(&amp;S)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Run the language server in the background and underline errors and warnings as you type</source>
        <translation>在后台运行语言服务器，并在输入时给错误和警告加下划线</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Compil&amp;e Current File</source>
        <translation>编译当前文件(&amp;E)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Compile the active file with the selected toolchain (gcc / g++ / clang / clang++ / cl.exe)</source>
        <translation>使用所选工具链（gcc / g++ / clang / clang++ / cl.exe）编译当前文件</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Compile &amp;&amp; &amp;Run</source>
        <translation>编译并运行(&amp;B)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Compile the active file, then run the program it produces</source>
        <translation>编译当前文件，然后运行生成的程序</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>&amp;Run</source>
        <translation>运行(&amp;R)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Run the program from the last build (without rebuilding)</source>
        <translation>运行上次构建的程序（不重新构建）</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>&amp;Stop Program</source>
        <translation>停止程序(&amp;S)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Kill the program started by Run</source>
        <translation>终止由“运行”启动的程序</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Toggle &amp;Breakpoint</source>
        <translation>切换断点(&amp;B)</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Set or clear a breakpoint on the current line (F9)</source>
        <translation>在当前行设置或清除断点（F9）</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Start &amp;Debugging</source>
        <translation>开始调试(&amp;D)</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Run the last build under the kit&apos;s debugger (GDB, LLDB or cdb)</source>
        <translation>在套件的调试器（GDB、LLDB 或 cdb）下运行上次构建的程序</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Stop &amp;Debugging</source>
        <translation>停止调试(&amp;T)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>End the debug session</source>
        <translation>结束调试会话</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>&amp;Continue</source>
        <translation>继续(&amp;C)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Resume execution (while debugging, F5 continues as well)</source>
        <translation>恢复执行（调试时 F5 也可继续）</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Debug &amp;Console</source>
        <translation>调试控制台(&amp;C)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Open the debugger&apos;s raw output in its own window</source>
        <translation>在独立窗口中打开调试器的原始输出</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>&amp;Attach to Process or Core...</source>
        <translation>附加到进程或核心转储(&amp;A)...</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Debug something that is already running, a core file, or a remote stub</source>
        <translation>调试已在运行的程序、核心转储或远程存根</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>&amp;Pause</source>
        <translation>暂停(&amp;P)</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Interrupt the running program and stop at its current line</source>
        <translation>中断正在运行的程序并停在当前行</translation>
    </message>
    <message>
        <location line="+16"/>
        <source>(This debugger&apos;s plugin cannot pause a running target.)</source>
        <translation>（此调试器插件无法暂停正在运行的目标。）</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Step &amp;Over</source>
        <translation>单步跳过(&amp;O)</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>Step &amp;Into</source>
        <translation>单步进入(&amp;I)</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>Step O&amp;ut</source>
        <translation>单步跳出(&amp;U)</translation>
    </message>
    <message>
        <location line="+13"/>
        <source>&amp;Refresh Test List</source>
        <translation>刷新测试列表(&amp;R)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Ask the test binary for its list of cases</source>
        <translation>向测试二进制文件请求其用例列表</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Run &amp;All Tests</source>
        <translation>运行所有测试(&amp;A)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Run every case of the configured binary</source>
        <translation>运行已配置二进制文件的所有用例</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Run &amp;Selected Test</source>
        <translation>运行所选测试(&amp;S)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Run the case selected in the tree</source>
        <translation>运行树中选中的用例</translation>
    </message>
    <message>
        <location line="+14"/>
        <source>Re&amp;run Last</source>
        <translation>重新运行上次测试(&amp;R)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Repeat the last run, filter and all</source>
        <translation>重复上次运行，包括过滤器等</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>S&amp;top Tests</source>
        <translation>停止测试(&amp;T)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Kill the running test process</source>
        <translation>终止正在运行的测试进程</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Load &amp;Coverage Report...</source>
        <translation>加载覆盖率报告(&amp;C)...</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Read a gcov .gcov file or an lcov .info report</source>
        <translation>读取 gcov .gcov 文件或 lcov .info 报告</translation>
    </message>
    <message>
        <location line="+10"/>
        <source>&amp;Settings...</source>
        <translation>设置(&amp;S)...</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Edit toolchains, kits, defaults and preferences (config/*.json)</source>
        <translation>编辑工具链、套件、默认项和首选项（config/*.json）</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>&amp;Reload Settings</source>
        <translation>重新加载设置(&amp;R)</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Re-read every config/*.json and re-apply kits, fonts and limits</source>
        <translation>重新读取所有 config/*.json 并重新应用套件、字体和限制</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Open &amp;Config Folder</source>
        <translation>打开配置文件夹(&amp;C)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Open the base configuration directory next to the executable</source>
        <translation>打开可执行文件旁的基础配置目录</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>&amp;About LightC++...</source>
        <translation>关于 LightC++(&amp;A)...</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>&amp;Fold</source>
        <translation>折叠(&amp;O)</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Collapse the innermost block on the current line</source>
        <translation>折叠当前行最内层的块</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>&amp;Unfold</source>
        <translation>展开(&amp;U)</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Expand the collapsed block around the cursor</source>
        <translation>展开光标处折叠的块</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Fold &amp;All</source>
        <translation>全部折叠(&amp;A)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Collapse every foldable block in the file</source>
        <translation>折叠文件中的所有可折叠块</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Unfold A&amp;ll</source>
        <translation>全部展开(&amp;L)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Expand every collapsed block in the file</source>
        <translation>展开文件中的所有折叠块</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>&amp;Find...</source>
        <translation>查找(&amp;F)...</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Search in the current file (regular expressions supported)</source>
        <translation>在当前文件中搜索（支持正则表达式）</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Find &amp;Next</source>
        <translation>查找下一个(&amp;N)</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Find &amp;Previous</source>
        <translation>查找上一个(&amp;P)</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>&amp;Replace...</source>
        <translation>替换(&amp;R)...</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Search and replace in the current file</source>
        <translation>在当前文件中搜索并替换</translation>
    </message>
    <message>
        <location line="+14"/>
        <source>&amp;Undo</source>
        <translation>撤销(&amp;U)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Undo the last editing change</source>
        <translation>撤销上一步编辑</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>&amp;Redo</source>
        <translation>重做(&amp;R)</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Redo the last undone change</source>
        <translation>重做上一步撤销的编辑</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Cu&amp;t</source>
        <translation>剪切(&amp;T)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Cut the selection to the clipboard</source>
        <translation>剪切所选内容到剪贴板</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>&amp;Copy</source>
        <translation>复制(&amp;C)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Copy the selection to the clipboard</source>
        <translation>复制所选内容到剪贴板</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>&amp;Paste</source>
        <translation>粘贴(&amp;P)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Paste the clipboard at the cursor</source>
        <translation>将剪贴板内容粘贴到光标处</translation>
    </message>
    <message>
        <location line="+14"/>
        <source>Search in &amp;Project...</source>
        <translation>在项目中搜索(&amp;P)...</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Search every text file under the Explorer root (background thread; double-click a hit to open it at that line)</source>
        <translation>搜索资源管理器根目录下的所有文本文件（后台线程；双击结果可打开该行）</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Switch &amp;Header/Source</source>
        <translation>切换头文件/源文件(&amp;H)</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Open the header or source that pairs with the active file (same basename, .cpp/.cc/.cxx/.c &lt;-&gt; .h/.hh/.hpp/.hxx, next to the file first)</source>
        <translation>打开与当前文件配对的头文件或源文件（同名，.cpp/.cc/.cxx/.c &lt;-&gt; .h/.hh/.hpp/.hxx，优先同目录）</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Go to &amp;Declaration</source>
        <translation>转到声明(&amp;D)</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Jump to the declaration of the symbol at the cursor (language server)</source>
        <translation>跳转到光标处符号的声明（语言服务器）</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Go to &amp;Implementation</source>
        <translation>转到实现(&amp;I)</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Jump to the implementation of the symbol at the cursor (language server)</source>
        <translation>跳转到光标处符号的实现（语言服务器）</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Find &amp;References</source>
        <translation>查找引用(&amp;R)</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>List every usage of the symbol at the cursor (language server)</source>
        <translation>列出光标处符号的所有使用（语言服务器）</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Go to &amp;Symbol in File</source>
        <translation>转到文件中的符号(&amp;S)</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Filter the symbols of the current document (language server)</source>
        <translation>过滤当前文档的符号（语言服务器）</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Rename S&amp;ymbol...</source>
        <translation>重命名符号(&amp;Y)...</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Rename the symbol at the cursor across the project (language server)</source>
        <translation>在项目中重命名光标处的符号（语言服务器）</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>&amp;Quick Fix...</source>
        <translation>快速修复(&amp;Q)...</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Show code actions for the diagnostics on the caret line (language server)</source>
        <translation>显示光标所在行诊断的代码操作（语言服务器）</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>&amp;Toggle Bookmark</source>
        <translation>切换书签(&amp;T)</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Mark or unmark the current line (blue square in the gutter)</source>
        <translation>标记或取消标记当前行（边栏中的蓝色方块）</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>&amp;Next Bookmark</source>
        <translation>下一个书签(&amp;N)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Jump to the next bookmark (wraps)</source>
        <translation>跳转到下一个书签（循环）</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>&amp;Previous Bookmark</source>
        <translation>上一个书签(&amp;P)</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Jump to the previous bookmark (wraps)</source>
        <translation>跳转到上一个书签（循环）</translation>
    </message>
    <message>
        <location line="+14"/>
        <source>&amp;Format Document</source>
        <translation>格式化文档(&amp;F)</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Reindent and rebrace the whole file with the C/C++ formatter.
A .clang-format in the project wins.</source>
        <translation>使用 C/C++ 格式化程序重新缩进并调整整个文件的花括号。
项目中的 .clang-format 优先。</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Format Fol&amp;der...</source>
        <translation>格式化文件夹(&amp;D)...</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Reindent every C/C++ file under a folder with the C/C++ formatter. A .clang-format in the tree wins. At/above %1 files you are asked to confirm first.</source>
        <translation>使用 C/C++ 格式化程序重新缩进文件夹下的每个 C/C++ 文件。树中的 .clang-format 优先。达到或超过 %1 个文件时会先要求确认。</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Format Pro&amp;ject Files</source>
        <translation>格式化项目文件(&amp;G)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Reindent every C/C++ file in the open project with clang-format.</source>
        <translation>使用 clang-format 重新缩进打开项目中的每个 C/C++ 文件。</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Open Pro&amp;ject...</source>
        <translation>打开项目(&amp;J)...</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Open a CMakeLists.txt, or a project a plugin supports</source>
        <translation>打开 CMakeLists.txt，或插件支持的项目</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>New Pro&amp;ject...</source>
        <translation>新建项目(&amp;J)...</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Create a project from a template a language plugin provides</source>
        <translation>从语言插件提供的模板创建项目</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>&amp;Configure Project</source>
        <translation>配置项目(&amp;C)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Create the build tree for the selected configuration with CMake</source>
        <translation>使用 CMake 为所选配置创建构建树</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>&amp;Build Project</source>
        <translation>构建项目(&amp;B)</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Configure if needed, then build the whole project</source>
        <translation>如有需要则配置，然后构建整个项目</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Build and &amp;Run Project</source>
        <translation>构建并运行项目(&amp;R)</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Build the project and start it as soon as the build succeeds</source>
        <translation>构建项目，并在构建成功后立即启动</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Run Pro&amp;ject</source>
        <translation>运行项目(&amp;J)</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Run the executable the last project build produced</source>
        <translation>运行上次项目构建生成的可执行文件</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>&amp;Close Project</source>
        <translation>关闭项目(&amp;X)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Forget the open project and its build tree</source>
        <translation>忘记已打开的项目及其构建树</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>&amp;Refresh Status</source>
        <translation>刷新状态(&amp;R)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Re-read the working tree and show every change</source>
        <translation>重新读取工作树并显示所有更改</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Stage &amp;All Changes</source>
        <translation>暂存所有更改(&amp;A)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>git add -A — stage every change, including deletions</source>
        <translation>git add -A——暂存所有更改，包括删除</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>&amp;Unstage All Changes</source>
        <translation>取消暂存所有更改(&amp;U)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>git reset — take everything back out of the index</source>
        <translation>git reset——将所有内容移出暂存区</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>&amp;Commit...</source>
        <translation>提交(&amp;C)...</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Commit what is staged, with a message you type</source>
        <translation>提交已暂存的内容并输入提交信息</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Show &amp;History...</source>
        <translation>显示历史(&amp;H)...</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Browse commits and preview each commit&apos;s diff</source>
        <translation>浏览提交并预览每个提交的差异</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>&amp;Branches, Tags, Remotes, Stash...</source>
        <translation>分支、标签、远程、贮藏...(&amp;B)</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Manage branches, tags, remotes, stashes, submodules and worktrees</source>
        <translation>管理分支、标签、远程、贮藏、子模块与工作树</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>&amp;Clone Repository...</source>
        <translation>克隆仓库(&amp;C)...</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Clone a remote repository with the guided wizard</source>
        <translation>通过向导克隆远程仓库</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>&amp;Initialise Repository...</source>
        <translation>初始化仓库(&amp;I)...</translation>
    </message>
    <message>
        <location line="-17"/>
        <source>Diff &amp;Working Tree</source>
        <translation>工作树差异(&amp;W)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Show the unstaged changes of the active file</source>
        <translation>显示当前文件的未暂存更改</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Diff &amp;Staged</source>
        <translation>已暂存差异(&amp;S)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Show the staged changes of the active file</source>
        <translation>显示当前文件的已暂存更改</translation>
    </message>
    <message>
        <location line="+13"/>
        <source>git init in the directory git would run in</source>
        <translation>在 git 将运行的目录中执行 git init</translation>
    </message>
    <message>
        <location line="+137"/>
        <source>&amp;File</source>
        <translation>文件(&amp;F)</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>&amp;Edit</source>
        <translation>编辑(&amp;E)</translation>
    </message>
    <message>
        <location line="+33"/>
        <source>&amp;Folding</source>
        <translation>折叠选项(&amp;L)</translation>
    </message>
    <message>
        <location line="+10"/>
        <source>&amp;Project</source>
        <translation>项目(&amp;P)</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>&amp;Tools</source>
        <translation>工具(&amp;T)</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>&amp;Debug</source>
        <translation>调试(&amp;D)</translation>
    </message>
    <message>
        <location line="+26"/>
        <source>Te&amp;sts</source>
        <translation>测试(&amp;S)</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>&amp;View</source>
        <translation>视图(&amp;V)</translation>
    </message>
    <message>
        <location line="+24"/>
        <source>&amp;Git</source>
        <translation>Git(&amp;G)</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>&amp;Help</source>
        <translation>帮助(&amp;H)</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Main</source>
        <translation>主分支</translation>
    </message>
    <message>
        <location line="+33"/>
        <source>Kit:</source>
        <translation>套件：</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>The build environment used to compile and to resolve includes.
Defined in config/kits.json next to the executable.</source>
        <translation>用于编译和解析头文件路径的构建环境。
定义在可执行文件旁的 config/kits.json 中。</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>Kit: %1 (%2)</source>
        <translation>套件：%1（%2）</translation>
    </message>
    <message>
        <location line="+50"/>
        <source>Configuration:</source>
        <translation>配置：</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Flags used when compiling, taken from the kit&apos;s build configurations.
Debug adds debug info and leaves optimisation off;
Release optimises and defines NDEBUG.</source>
        <translation>编译时使用的参数，取自套件的构建配置。
Debug 添加调试信息并关闭优化；
Release 启用优化并定义 NDEBUG。</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Build configuration: %1</source>
        <translation>构建配置：%1</translation>
    </message>
    <message>
        <location line="+188"/>
        <source>Looking for the MSVC toolchain…</source>
        <translation>正在查找 MSVC 工具链…</translation>
    </message>
    <message>
        <location line="+18"/>
        <source>Build output for the previous selection dropped — build again before running.</source>
        <translation>已丢弃上一次选择的构建输出——运行前请重新构建。</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Ln 1, Col 1</source>
        <translation>行 1，列 1</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Untitled</source>
        <translation>未命名</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Git branch and working tree state</source>
        <translation>Git 分支和工作树状态</translation>
    </message>
    <message>
        <location line="+25"/>
        <source>Line endings of the active file. LF saves with \n, CRLF with \r\n, CR with \r; the choice applies when the file is saved.</source>
        <translation>当前文件的行尾格式。LF 保存为 \n，CRLF 为 \r\n，CR 为 \r；该选择在保存文件时生效。</translation>
    </message>
    <message>
        <location line="+11"/>
        <location line="+78"/>
        <location line="+133"/>
        <source>Plain Text</source>
        <translation>纯文本</translation>
    </message>
    <message>
        <location line="-209"/>
        <source>File type of the active buffer. Choosing a plugin-provided type switches syntax highlighting and the language server; new Untitled files use the default from Settings.</source>
        <translation>当前缓冲区的文件类型。选择插件提供的类型会切换语法高亮和语言服务器；新的未命名文件使用设置中的默认类型。</translation>
    </message>
    <message>
        <location line="+23"/>
        <source>Untitled-%1</source>
        <translation>未命名-%1</translation>
    </message>
    <message>
        <location line="+28"/>
        <source>Source Files (%1)</source>
        <translation>源文件 (%1)</translation>
    </message>
    <message>
        <location line="+249"/>
        <source>%1 (%2)</source>
        <translation>%1 (%2)</translation>
    </message>
    <message>
        <location line="+6"/>
        <location line="+17"/>
        <source>All Files (*)</source>
        <translation>所有文件 (*)</translation>
    </message>
    <message>
        <location line="-15"/>
        <location line="+12"/>
        <source>Text (*.txt)</source>
        <translation>文本 (*.txt)</translation>
    </message>
    <message>
        <location line="-2"/>
        <source>CMake (*.cmake CMakeLists.txt)</source>
        <translation>CMake (*.cmake CMakeLists.txt)</translation>
    </message>
    <message>
        <location line="+168"/>
        <source>Open Files</source>
        <translation>打开文件</translation>
    </message>
    <message>
        <location line="+57"/>
        <source>Encoding Error</source>
        <translation>编码错误</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Cannot save %1 in %2: %3.
The text contains characters the encoding cannot represent; switch the encoding (e.g. to UTF-8) or remove those characters.</source>
        <translation>无法以 %2 保存 %1：%3。
文本包含该编码无法表示的字符；请切换编码（例如 UTF-8）或删除这些字符。</translation>
    </message>
    <message>
        <location line="+21"/>
        <location line="+32"/>
        <source>Save File</source>
        <translation>保存文件</translation>
    </message>
    <message>
        <location line="-24"/>
        <location line="+43"/>
        <location line="+161"/>
        <location line="+102"/>
        <source>Save Error</source>
        <translation>保存错误</translation>
    </message>
    <message>
        <location line="-302"/>
        <location line="+122"/>
        <location line="+87"/>
        <source>Saved: %1</source>
        <translation>已保存：%1</translation>
    </message>
    <message>
        <location line="-169"/>
        <source>Cannot write to %1.

The file is unchanged; see the Build output for the reason.</source>
        <translation>无法写入 %1。

文件未更改；原因请参见构建输出。</translation>
    </message>
    <message>
        <location line="+23"/>
        <source>Save with a Guessed Encoding</source>
        <translation>保存时使用猜测的编码</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>&lt;p&gt;&lt;b&gt;%1&lt;/b&gt; was opened as &lt;b&gt;%2&lt;/b&gt;, and that encoding was guessed — the file is not valid UTF-8.&lt;/p&gt;&lt;p&gt;Saving writes the whole buffer back as %2. If the text looks wrong, cancel and pick the right encoding in the status bar first.&lt;/p&gt;&lt;p&gt;Save anyway?&lt;/p&gt;</source>
        <translation>&lt;p&gt;&lt;b&gt;%1&lt;/b&gt; 以 &lt;b&gt;%2&lt;/b&gt; 打开，但该编码是猜测的——文件不是有效的 UTF-8。&lt;/p&gt;&lt;p&gt;保存会将整个缓冲区写回为 %2。如果文本看起来不对，请取消并先在状态栏选择正确的编码。&lt;/p&gt;&lt;p&gt;仍然保存？&lt;/p&gt;</translation>
    </message>
    <message>
        <location line="+10"/>
        <source>Not saved: %1 is open as %2, which was guessed. Pick the encoding in the status bar, then save again.</source>
        <translation>未保存：%1 以猜测的 %2 打开。请先在状态栏选择编码，然后再次保存。</translation>
    </message>
    <message>
        <location line="+21"/>
        <source>Cannot save %1: %2</source>
        <translation>无法保存 %1：%2</translation>
    </message>
    <message>
        <location line="+84"/>
        <source>Auto-saved: %1</source>
        <translation>已自动保存：%1</translation>
    </message>
    <message>
        <location line="+14"/>
        <location line="+50"/>
        <source>Save As</source>
        <translation>另存为</translation>
    </message>
    <message>
        <location line="+208"/>
        <source>Ln %1, Col %2</source>
        <translation>行 %1，列 %2</translation>
    </message>
    <message>
        <location line="+28"/>
        <source>About LightC++</source>
        <translation>关于 LightC++</translation>
    </message>
    <message>
        <location line="+46"/>
        <source>Choose the Folder to Search In</source>
        <translation>选择要搜索的文件夹</translation>
    </message>
    <message>
        <location line="+55"/>
        <source>Switch Header/Source: %1 is neither a C/C++ header nor a source file.</source>
        <translation>切换头文件/源文件：%1 既不是 C/C++ 头文件也不是源文件。</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>Switch Header/Source: no %1 next to %2.</source>
        <translation>切换头文件/源文件：%2 旁没有 %1。</translation>
    </message>
    <message>
        <location line="+284"/>
        <source>Go to Symbol in File</source>
        <translation>转到文件中的符号</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Filter symbols (Enter jumps, Esc closes)</source>
        <translation>过滤符号（回车跳转，Esc 关闭）</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>Reading symbols for %1 — press Ctrl+Shift+O again in a moment.</source>
        <translation>正在读取 %1 的符号——请稍后再次按 Ctrl+Shift+O。</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>No symbol outline for this kind of file.</source>
        <translation>此类文件没有符号大纲。</translation>
    </message>
    <message>
        <location line="+153"/>
        <source>Edit not applied — file is not open in a tab: %1</source>
        <translation>未应用编辑——文件未在标签页中打开：%1</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>%1 edit(s) were dropped because the document changed since the server computed them</source>
        <translation>由于文档在服务器计算后已更改，丢弃了 %1 处编辑</translation>
    </message>
    <message>
        <location line="+24"/>
        <source>Rename Symbol</source>
        <translation>重命名符号</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>New name for &quot;%1&quot;:</source>
        <translation>“%1”的新名称：</translation>
    </message>
    <message>
        <location line="+20"/>
        <source>Rename was not requested: the language server is not ready.</source>
        <translation>未请求重命名：语言服务器尚未就绪。</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Rename needs a running language server — see the language server output.</source>
        <translation>重命名需要正在运行的语言服务器——请查看语言服务器输出。</translation>
    </message>
    <message>
        <location line="+33"/>
        <source>Quick fixes were not requested: the language server is not ready.</source>
        <translation>未请求快速修复：语言服务器尚未就绪。</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Quick fixes need a running language server — see the language server output.</source>
        <translation>快速修复需要正在运行的语言服务器——请查看语言服务器输出。</translation>
    </message>
    <message>
        <location line="+10"/>
        <source>the active file</source>
        <translation>当前文件</translation>
    </message>
    <message>
        <location line="+218"/>
        <source>Opened: %1  [%2 editor]</source>
        <translation>已打开：%1  [%2 编辑器]</translation>
    </message>
    <message>
        <location line="+28"/>
        <source>Error opening %1: %2</source>
        <translation>打开 %1 出错：%2</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>syntax highlighting</source>
        <translation>语法高亮</translation>
    </message>
    <message>
        <location line="+10"/>
        <source>Read-only: %1</source>
        <translation>只读：%1</translation>
    </message>
    <message>
        <location line="+21"/>
        <source>Opened: %1  [%2, %3 bytes%4]</source>
        <translation>已打开：%1  [%2，%3 字节%4]</translation>
    </message>
    <message>
        <location line="+19"/>
        <source>parsing</source>
        <translation>解析</translation>
    </message>
    <message>
        <location line="+36"/>
        <source>Reload with a Different Encoding</source>
        <translation>用其他编码重新加载</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>&lt;p&gt;&lt;b&gt;%1&lt;/b&gt; has unsaved changes.&lt;/p&gt;&lt;p&gt;Re-reading the file as %2 replaces the buffer and clears the undo history, so those changes will be lost.&lt;/p&gt;&lt;p&gt;Reload and discard them?&lt;/p&gt;</source>
        <translation>&lt;p&gt;&lt;b&gt;%1&lt;/b&gt; 有未保存的更改。&lt;/p&gt;&lt;p&gt;以 %2 重新读取文件将替换缓冲区并清除撤销历史，这些更改会丢失。&lt;/p&gt;&lt;p&gt;重新加载并丢弃它们？&lt;/p&gt;</translation>
    </message>
    <message>
        <location line="+17"/>
        <location line="+96"/>
        <source>Reload failed for %1: %2</source>
        <translation>%1 重新加载失败：%2</translation>
    </message>
    <message>
        <location line="-75"/>
        <source>Reloaded: %1  [%2]</source>
        <translation>已重新加载：%1  [%2]</translation>
    </message>
    <message>
        <location line="+101"/>
        <source>Reloaded (changed on disk): %1</source>
        <translation>已重新加载（磁盘上已更改）：%1</translation>
    </message>
    <message>
        <location line="+36"/>
        <source>File deleted on disk: %1</source>
        <translation>磁盘上的文件已删除：%1</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>File changed on disk with unsaved changes in the editor: %1</source>
        <translation>磁盘上的文件已更改，而编辑器中有未保存的更改：%1</translation>
    </message>
    <message>
        <location line="+51"/>
        <source>Encoding guessed from the file&apos;s bytes — not verified by a BOM. The next save writes the buffer back in this encoding.</source>
        <translation>编码由文件字节猜测——未经 BOM 验证。下次保存将以此编码写回缓冲区。</translation>
    </message>
    <message>
        <location line="+42"/>
        <source>Starting language server: %1</source>
        <translation>正在启动语言服务器：%1</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Language server stopped</source>
        <translation>语言服务器已停止</translation>
    </message>
    <message>
        <location line="+226"/>
        <source>Cannot jump to %1: the file could not be opened.</source>
        <translation>无法跳转到 %1：无法打开该文件。</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>No active file to format.</source>
        <translation>没有可用于格式化的当前文件。</translation>
    </message>
    <message>
        <location line="+34"/>
        <location line="+66"/>
        <source>Formatting %1...</source>
        <translation>正在格式化 %1...</translation>
    </message>
    <message>
        <location line="-39"/>
        <location line="+60"/>
        <source>%1 was already formatted</source>
        <translation>%1 已经格式化</translation>
    </message>
    <message>
        <location line="-51"/>
        <source>Formatting produced no applicable edit</source>
        <translation>格式化未产生可应用的编辑</translation>
    </message>
    <message>
        <location line="+3"/>
        <location line="+46"/>
        <source>Formatted %1</source>
        <translation>已格式化 %1</translation>
    </message>
    <message>
        <location line="+13"/>
        <source>Formatting failed: %1</source>
        <translation>格式化失败：%1</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Formatting failed — see the Build Log</source>
        <translation>格式化失败——请参见构建日志</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>Format Folder</source>
        <translation>格式化文件夹</translation>
    </message>
    <message>
        <location line="+16"/>
        <source>Format folder: %1 is not a directory.</source>
        <translation>格式化文件夹：%1 不是目录。</translation>
    </message>
    <message>
        <location line="+14"/>
        <source>Format folder: no C/C++ files under %1.</source>
        <translation>格式化文件夹：%1 下没有 C/C++ 文件。</translation>
    </message>
    <message>
        <location line="+21"/>
        <source>About to reformat %1 files under
%2

This rewrites the files in place. Continue?</source>
        <translation>即将重新格式化以下目录中的 %1 个文件：
%2

这将就地重写文件。是否继续？</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>

%1 open file(s) with unsaved changes will be skipped.</source>
        <translation>

有未保存更改的 %1 个已打开文件将被跳过。</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Format Many Files</source>
        <translation>格式化多个文件</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Batch format cancelled (%1 files).</source>
        <translation>批量格式化已取消（%1 个文件）。</translation>
    </message>
    <message>
        <location line="+20"/>
        <source>Skipping %1 open file(s) with unsaved changes.</source>
        <translation>跳过 %1 个有未保存更改的已打开文件。</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>--- Formatting %1 files under %2 ---</source>
        <translation>--- 正在格式化 %2 下的 %1 个文件 ---</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Formatting %1/%2...</source>
        <translation>正在格式化 %1/%2...</translation>
    </message>
    <message>
        <location line="+14"/>
        <source>Formatting %1/%2: %3</source>
        <translation>正在格式化 %1/%2：%3</translation>
    </message>
    <message>
        <location line="+15"/>
        <source>--- Batch format finished: %1 formatted, %2 failed ---</source>
        <translation>--- 批量格式化完成：已格式化 %1 个，失败 %2 个 ---</translation>
    </message>
    <message>
        <location line="+10"/>
        <source>Batch format finished: %1 file(s)</source>
        <translation>批量格式化完成：%1 个文件</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Batch format finished with %1 failure(s) — see the Build Log</source>
        <translation>批量格式化完成，但有 %1 个失败——请参见构建日志</translation>
    </message>
    <message>
        <location line="+79"/>
        <source>Reload after format failed for %1: %2</source>
        <translation>%1 格式化后重新加载失败：%2</translation>
    </message>
    <message>
        <location line="+48"/>
        <source>Cannot open folder: %1 is not a directory.</source>
        <translation>无法打开文件夹：%1 不是目录。</translation>
    </message>
    <message>
        <location line="+10"/>
        <source>Opened folder: %1</source>
        <translation>已打开文件夹：%1</translation>
    </message>
    <message>
        <location line="+14"/>
        <source>Project closed: %1 was left behind.</source>
        <translation>项目已关闭：已离开 %1。</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>No project descriptor here — showing the folder on its own.</source>
        <translation>此处没有项目描述文件——仅显示文件夹。</translation>
    </message>
    <message>
        <location filename="../Source/ProjectFileFilters.cpp" line="-4"/>
        <source>Projects (%1)</source>
        <translation>项目 (%1)</translation>
    </message>
    <message>
        <location line="+13"/>
        <source>Unrecognised project file: %1</source>
        <translation>无法识别的项目文件：%1</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>

No installed plugin can open this format.
Enable a project plugin in the Plugins panel.</source>
        <translation>

没有已安装的插件能打开此格式。
请在“插件”面板中启用项目插件。</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>

No installed plugin can open this format.
Supported project files: %1.</source>
        <translation>

没有已安装的插件能打开此格式。
支持的项目文件：%1。</translation>
    </message>
    <message>
        <location filename="../Source/MainWindow.cpp" line="+31"/>
        <location line="+6"/>
        <location line="+185"/>
        <source>Open Project</source>
        <translation>打开项目</translation>
    </message>
    <message>
        <location line="-168"/>
        <source>Project closed.</source>
        <translation>项目已关闭。</translation>
    </message>
    <message>
        <location line="+26"/>
        <source>The Explorer still shows %1.</source>
        <translation>资源管理器仍显示 %1。</translation>
    </message>
    <message>
        <location line="+8"/>
        <location line="+39"/>
        <location line="+18"/>
        <location line="+194"/>
        <source>No project is open.</source>
        <translation>未打开项目。</translation>
    </message>
    <message>
        <location line="-239"/>
        <source>The plugin that opened this project is no longer loaded — cannot configure.</source>
        <translation>打开此项目的插件已不再加载——无法配置。</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>%1 is configured by its own descriptor — nothing to do.</source>
        <translation>%1 由其自身描述文件配置——无需操作。</translation>
    </message>
    <message>
        <location line="+57"/>
        <source>Nothing to run yet — build the project first (%1).</source>
        <translation>尚无可运行内容——请先构建项目（%1）。</translation>
    </message>
    <message>
        <location line="+32"/>
        <source>Cannot open project: %1 does not exist.</source>
        <translation>无法打开项目：%1 不存在。</translation>
    </message>
    <message>
        <location line="+33"/>
        <location line="+3362"/>
        <source>Cannot read %1: %2</source>
        <translation>无法读取 %1：%2</translation>
    </message>
    <message>
        <location line="-3347"/>
        <source>%1 project opened: %2 [%3, %4 unit(s)]</source>
        <translation>已打开 %1 项目：%2 [%3，%4 个单元]</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Output: %1</source>
        <translation>输出：%1</translation>
    </message>
    <message>
        <location line="+70"/>
        <source>The plugin that opened %1 is no longer loaded — cannot build.</source>
        <translation>打开 %1 的插件已不再加载——无法构建。</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>No build steps for %1 — the required build tools are missing. See the Plugins channel for details.</source>
        <translation>%1 没有构建步骤——缺少所需的构建工具。详情请参见“插件”通道。</translation>
    </message>
    <message>
        <location line="+15"/>
        <source>A project build is already running.</source>
        <translation>项目构建已在运行。</translation>
    </message>
    <message>
        <location line="+61"/>
        <source>Cannot start %1. Is the toolchain installed and on PATH?</source>
        <translation>无法启动 %1。工具链是否已安装并在 PATH 中？</translation>
    </message>
    <message>
        <location line="+22"/>
        <location line="+720"/>
        <location line="+20"/>
        <source>--- %1 ---</source>
        <translation>--- %1 ---</translation>
    </message>
    <message>
        <location line="-716"/>
        <location line="+1196"/>
        <source>No MSVC toolchain available: %1</source>
        <translation>没有可用的 MSVC 工具链：%1</translation>
    </message>
    <message>
        <location line="-1159"/>
        <source>--- Project build succeeded ---</source>
        <translation>--- 项目构建成功 ---</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>Run Project will start: %1</source>
        <translation>运行项目将启动：%1</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>--- Project build failed (exit %1) ---</source>
        <translation>--- 项目构建失败（退出码 %1） ---</translation>
    </message>
    <message>
        <location line="+156"/>
        <location line="+93"/>
        <source>This folder is not a Git repository.
%1</source>
        <translation>此文件夹不是 Git 仓库。
%1</translation>
    </message>
    <message>
        <location line="-84"/>
        <source>--- %1 is not inside a git repository ---</source>
        <translation>--- %1 不在 git 仓库中 ---</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Git &gt; Initialise Repository creates one here.</source>
        <translation>Git &gt; 初始化仓库 可在此创建仓库。</translation>
    </message>
    <message>
        <location line="+94"/>
        <source>Loading...</source>
        <translation>正在加载...</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>(no branch)</source>
        <translation>（无分支）</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>HEAD</source>
        <translation>HEAD</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Message (Ctrl+Enter to commit on &apos;%1&apos;)</source>
        <translation>提交信息（Ctrl+Enter 在“%1”上提交）</translation>
    </message>
    <message>
        <location line="+43"/>
        <source>%1 (was %2)</source>
        <translation>%1（原为 %2）</translation>
    </message>
    <message>
        <location line="+13"/>
        <location line="+121"/>
        <source>Unstage</source>
        <translation>取消暂存</translation>
    </message>
    <message>
        <location line="-121"/>
        <location line="+121"/>
        <source>Stage</source>
        <translation>暂存</translation>
    </message>
    <message>
        <location line="-103"/>
        <source>Staged Changes</source>
        <translation>已暂存的更改</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>No changes</source>
        <translation>没有更改</translation>
    </message>
    <message>
        <location line="+16"/>
        <source>git add %1</source>
        <translation>git add %1</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>git restore --staged %1</source>
        <translation>git restore --staged %1</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>Delete the untracked file &quot;%1&quot;? This cannot be undone.</source>
        <translation>删除未跟踪的文件“%1”？此操作无法撤销。</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Discard all changes in &quot;%1&quot;? This cannot be undone.</source>
        <translation>丢弃“%1”中的所有更改？此操作无法撤销。</translation>
    </message>
    <message>
        <location line="+2"/>
        <location line="+51"/>
        <source>Discard Changes</source>
        <translation>丢弃更改</translation>
    </message>
    <message>
        <location line="-41"/>
        <source>Could not delete %1</source>
        <translation>无法删除 %1</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>git checkout -- %1</source>
        <translation>git checkout -- %1</translation>
    </message>
    <message>
        <location line="+13"/>
        <location line="+381"/>
        <source>git diff --staged</source>
        <translation>git diff --staged</translation>
    </message>
    <message>
        <location line="-381"/>
        <location line="+381"/>
        <source>git diff</source>
        <translation>git diff</translation>
    </message>
    <message>
        <location line="-364"/>
        <source>Open File</source>
        <translation>打开文件</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Open Staged Changes</source>
        <translation>打开已暂存的更改</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Open Changes</source>
        <translation>打开更改</translation>
    </message>
    <message>
        <location line="+69"/>
        <source>&lt;p&gt;These buffers have changes that are not on disk:&lt;/p&gt;&lt;p&gt;%1&lt;/p&gt;&lt;p&gt;A commit only records what Git can read from disk, so unsaved edits would be left out.&lt;/p&gt;</source>
        <translation>&lt;p&gt;这些缓冲区有未写入磁盘的更改：&lt;/p&gt;&lt;p&gt;%1&lt;/p&gt;&lt;p&gt;提交只记录 Git 能从磁盘读取的内容，因此未保存的编辑会被遗漏。&lt;/p&gt;</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Save All and Commit</source>
        <translation>全部保存并提交</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Commit Without Saving</source>
        <translation>不保存并提交</translation>
    </message>
    <message>
        <location line="+84"/>
        <source>Stage all changes and commit</source>
        <translation>暂存所有更改并提交</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Commit staged changes</source>
        <translation>提交已暂存的更改</translation>
    </message>
    <message>
        <location line="+16"/>
        <source>no branch</source>
        <translation>无分支</translation>
    </message>
    <message>
        <location line="+21"/>
        <source>--- %1 (exit %2) ---</source>
        <translation>--- %1（退出码 %2） ---</translation>
    </message>
    <message>
        <location line="+64"/>
        <source>Commit message:</source>
        <translation>提交信息：</translation>
    </message>
    <message>
        <location line="+33"/>
        <source>Open a folder inside a Git repository to see its history.</source>
        <translation>请打开 Git 仓库内的文件夹以查看其历史。</translation>
    </message>
    <message>
        <location line="+27"/>
        <source>Open a folder inside a Git repository to manage its branches.</source>
        <translation>请打开 Git 仓库内的文件夹以管理其分支。</translation>
    </message>
    <message>
        <location line="+56"/>
        <location line="+43"/>
        <source>Initialise Git Repository</source>
        <translation>初始化 Git 仓库</translation>
    </message>
    <message>
        <location line="-42"/>
        <source>This folder is already inside a Git repository:
%1

Use Git &gt; Branches, Tags, Remotes, Stash... to manage it.</source>
        <translation>此文件夹已在某个 Git 仓库内：
%1

请使用 Git &gt; 分支、标签、远程、贮藏... 来管理它。</translation>
    </message>
    <message>
        <location line="+43"/>
        <source>The folder does not exist:
%1</source>
        <translation>文件夹不存在：
%1</translation>
    </message>
    <message>
        <location line="+191"/>
        <source>No active file to compile.</source>
        <translation>没有可编译的当前文件。</translation>
    </message>
    <message>
        <location line="+18"/>
        <source>Cannot write temp file %1: %2</source>
        <translation>无法写入临时文件 %1：%2</translation>
    </message>
    <message>
        <location line="+21"/>
        <source>Build aborted: %1 could not be saved.</source>
        <translation>构建已中止：无法保存 %1。</translation>
    </message>
    <message>
        <location line="+157"/>
        <source>Note: clang has no -fexec-charset support for %1; string literals stay UTF-8 (console output of non-ASCII text may be garbled).</source>
        <translation>注意：clang 不支持 %1 的 -fexec-charset；字符串字面量保持 UTF-8（非 ASCII 文本的控制台输出可能乱码）。</translation>
    </message>
    <message>
        <location line="+44"/>
        <source>--- Build succeeded (exit 0) ---</source>
        <translation>--- 构建成功（退出码 0） ---</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>--- Build failed (exit %1) ---</source>
        <translation>--- 构建失败（退出码 %1） ---</translation>
    </message>
    <message>
        <location line="+19"/>
        <source>Build failed — nothing was run.</source>
        <translation>构建失败——未运行任何内容。</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>a compiler on PATH (gcc, g++, clang or clang++)</source>
        <translation>PATH 中的编译器（gcc、g++、clang 或 clang++）</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Compiler failed to start. Check that %1 exists.</source>
        <translation>编译器启动失败。请检查 %1 是否存在。</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>A build is already running.</source>
        <translation>构建已在运行。</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>Cannot create output folder: %1</source>
        <translation>无法创建输出文件夹：%1</translation>
    </message>
    <message>
        <location line="+32"/>
        <source>--- Compiling: %1 %2 ---</source>
        <translation>--- 正在编译：%1 %2 ---</translation>
    </message>
    <message>
        <location line="+26"/>
        <source>No active file to run.</source>
        <translation>没有可运行的当前文件。</translation>
    </message>
    <message>
        <location line="+14"/>
        <source>Nothing to run yet: %1 has not been compiled.</source>
        <translation>尚无可运行内容：%1 尚未编译。</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Not Compiled</source>
        <translation>未编译</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>&quot;%1&quot; has not been compiled yet.

Compile and run it now?</source>
        <translation>“%1”尚未编译。

现在编译并运行？</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Hint: Tools &gt; Compile &amp; Run (F5) builds it first.</source>
        <translation>提示：工具 &gt; 编译并运行（F5）会先构建。</translation>
    </message>
    <message>
        <location line="+14"/>
        <source>Source Changed</source>
        <translation>源文件已更改</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>&quot;%1&quot; was built before the source was last changed.

Rebuild it now?</source>
        <translation>“%1”构建后源文件已更改。

现在重新构建？</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>Running the existing %1 without rebuilding.</source>
        <translation>正在运行现有的 %1，不重新构建。</translation>
    </message>
    <message>
        <location line="+10"/>
        <source>Run output encoding changed — rebuilding with %1 string literals for the console.</source>
        <translation>运行输出编码已更改——正在使用 %1 字符串字面量重新构建以适配控制台。</translation>
    </message>
    <message>
        <location line="+20"/>
        <source>--- Stopping program ---</source>
        <translation>--- 正在停止程序 ---</translation>
    </message>
    <message>
        <location line="+10"/>
        <source>Still running after the stop request: %1 — it may keep the executable locked.</source>
        <translation>停止请求后仍在运行：%1——它可能继续锁定可执行文件。</translation>
    </message>
    <message>
        <location line="+15"/>
        <source>--- Stopping terminal ---
</source>
        <translation>--- 正在停止终端 ---</translation>
    </message>
    <message>
        <location line="+36"/>
        <source>Failed to start the program. It probably needs the MSYS2 runtime DLLs next to it (or on PATH).</source>
        <translation>启动程序失败。它可能需要位于其旁边（或 PATH 中）的 MSYS2 运行时 DLL。</translation>
    </message>
    <message>
        <location line="+15"/>
        <source>--- Program exited with code %1 ---</source>
        <translation>--- 程序退出，代码 %1 ---</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>--- Program was killed ---</source>
        <translation>--- 程序已被终止 ---</translation>
    </message>
    <message>
        <location line="+43"/>
        <source>Failed to start the terminal.
</source>
        <translation>启动终端失败。</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>--- Terminal exited with code %1 ---
</source>
        <translation>--- 终端退出，代码 %1 ---</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>--- Terminal was killed ---
</source>
        <translation>--- 终端已被终止 ---</translation>
    </message>
    <message>
        <location line="+13"/>
        <source>Cannot run: %1 does not exist.</source>
        <translation>无法运行：%1 不存在。</translation>
    </message>
    <message>
        <location line="+18"/>
        <source>A program is already running.</source>
        <translation>已有程序正在运行。</translation>
    </message>
    <message>
        <location line="+21"/>
        <source>--- Running: %1 ---</source>
        <translation>--- 正在运行：%1 ---</translation>
    </message>
    <message>
        <location line="+79"/>
        <source>Could not stop: %1. It is still running and may keep the executable locked, so the next build can fail to link it.
</source>
        <translation>无法停止：%1。它仍在运行并可能锁定可执行文件，导致下次构建链接失败。</translation>
    </message>
    <message>
        <location line="+41"/>
        <source>Console Pauser is only available on Windows. Select Program Output or a terminal instead.</source>
        <translation>控制台暂停器仅在 Windows 上可用。请改用“程序输出”或终端。</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Console Pauser is selected, but ConsolePauser.exe was not found next to the program or next to the IDE.</source>
        <translation>已选择控制台暂停器，但在程序或 IDE 旁未找到 ConsolePauser.exe。</translation>
    </message>
    <message>
        <location line="+28"/>
        <location line="+180"/>
        <source>Failed to start %1.</source>
        <translation>无法启动 %1。</translation>
    </message>
    <message>
        <location line="-176"/>
        <source>--- Running in an external console (Console Pauser): %1 ---</source>
        <translation>--- 正在外部控制台（控制台暂停器）中运行：%1 ---</translation>
    </message>
    <message>
        <location line="+48"/>
        <source>Terminal &quot;%1&quot; has no command configured.</source>
        <translation>终端“%1”未配置命令。</translation>
    </message>
    <message>
        <location line="+38"/>
        <source>A program is already running in the terminal.
</source>
        <translation>终端中已有程序正在运行。</translation>
    </message>
    <message>
        <location line="+34"/>
        <source>--- Running in %1: %2 ---
</source>
        <translation>--- 正在 %1 中运行：%2 ---</translation>
    </message>
    <message>
        <location line="+60"/>
        <source>--- Running in %1 (external console): %2 ---</source>
        <translation>--- 正在 %1（外部控制台）中运行：%2 ---</translation>
    </message>
    <message>
        <location line="+95"/>
        <source>Nothing to debug yet — compile first (F7).</source>
        <translation>尚无可调试内容——请先编译（F7）。</translation>
    </message>
    <message>
        <location line="+7"/>
        <location line="+94"/>
        <source>No debugger found. Set one in the active kit or install GDB/LLDB (or the Windows SDK cdb debugger for MSVC kits).</source>
        <translation>未找到调试器。请在当前套件中设置一个，或安装 GDB/LLDB（MSVC 套件可使用 Windows SDK 的 cdb 调试器）。</translation>
    </message>
    <message>
        <location line="-71"/>
        <source>This debugger&apos;s plugin has no inspection dialect: variables, stack and registers are unavailable.</source>
        <translation>此调试器插件没有检查方言：变量、调用栈和寄存器不可用。</translation>
    </message>
    <message>
        <location line="+31"/>
        <source>Save Debug Console</source>
        <translation>保存调试控制台</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Log files (*.log *.txt);;All files (*)</source>
        <translation>日志文件 (*.log *.txt);;所有文件 (*)</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Cannot write %1</source>
        <translation>无法写入 %1</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>Debug console saved to %1</source>
        <translation>调试控制台已保存到 %1</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>--- Debug console opened; earlier session lines are in the Debug output channel ---</source>
        <translation>--- 已打开调试控制台；先前的会话行位于“调试”输出通道 ---</translation>
    </message>
    <message>
        <location line="+27"/>
        <source>%1 is not a debugger any loaded plugin knows.</source>
        <translation>%1 不是任何已加载插件认识的调试器。</translation>
    </message>
    <message>
        <location line="+37"/>
        <source>Cannot attach: %1</source>
        <translation>无法附加：%1</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>no plan from the plugin</source>
        <translation>插件未提供计划</translation>
    </message>
    <message>
        <location line="+24"/>
        <source>--- attaching with %1 ---</source>
        <translation>--- 正在使用 %1 附加 ---</translation>
    </message>
    <message>
        <location line="+45"/>
        <source>Target paused.</source>
        <translation>目标已暂停。</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Target paused at %1:%2</source>
        <translation>目标已在 %1:%2 暂停</translation>
    </message>
    <message>
        <location line="+108"/>
        <location line="+5"/>
        <source>MSVC toolchain: %1</source>
        <translation>MSVC 工具链：%1</translation>
    </message>
    <message>
        <location line="-4"/>
        <source>No MSVC toolchain: %1</source>
        <translation>没有 MSVC 工具链：%1</translation>
    </message>
    <message>
        <location line="+55"/>
        <source>Restarting the language server with its own headers</source>
        <translation>正在使用其自带头文件重启语言服务器</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Restarting the language server for %1</source>
        <translation>正在为 %1 重启语言服务器</translation>
    </message>
    <message>
        <location line="+27"/>
        <source>libclang unavailable; completion request went to the language server</source>
        <translation>libclang 不可用；补全请求已转交语言服务器</translation>
    </message>
    <message>
        <location line="+111"/>
        <source>Completion unavailable: the language server is not running</source>
        <translation>补全不可用：语言服务器未运行</translation>
    </message>
    <message>
        <location line="+52"/>
        <source>Waiting for the language server to finish starting</source>
        <translation>正在等待语言服务器完成启动</translation>
    </message>
    <message>
        <location line="+145"/>
        <source>No C/C++ language server found</source>
        <translation>未找到 C/C++ 语言服务器</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>clangd could not be located. Pick an installed clangd in the C/C++ toolchain settings, or download it.</source>
        <translation>找不到 clangd。请在 C/C++ 工具链设置中选择已安装的 clangd，或下载它。</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Locate clangd...</source>
        <translation>选择 clangd...</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Download clangd...</source>
        <translation>下载 clangd...</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>Open the clangd releases page in your browser?</source>
        <translation>是否在浏览器中打开 clangd 发布页面？</translation>
    </message>
    <message>
        <location line="+97"/>
        <source>Settings: wrote starter config %1</source>
        <translation>设置：已写入初始配置 %1</translation>
    </message>
    <message>
        <location line="+80"/>
        <source>(no test framework adapter is loaded — install gtest, catch2, boost-test or ctest from the Plugins panel)</source>
        <translation>（未加载测试框架适配器——请从插件面板安装 gtest、catch2、boost-test 或 ctest）</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>(%1 test framework adapter(s) available)</source>
        <translation>（有 %1 个测试框架适配器可用）</translation>
    </message>
    <message>
        <location line="+28"/>
        <source>Open a coverage report</source>
        <translation>打开覆盖率报告</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Coverage reports (*.info *.gcov *.txt);;All files (*)</source>
        <translation>覆盖率报告 (*.info *.gcov *.txt);;所有文件 (*)</translation>
    </message>
    <message>
        <location line="+21"/>
        <source>(no loaded plugin recognises the coverage format of %1)</source>
        <translation>（没有已加载插件识别 %1 的覆盖率格式）</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>(%1 produced no line coverage — was it built with --coverage?)</source>
        <translation>（%1 未产生行覆盖率——是否使用 --coverage 构建？）</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>(%1: %2% of %3 lines covered in %4 file(s), format %5)</source>
        <translation>（%1：%4 个文件中 %3 行的 %2% 已覆盖，格式 %5）</translation>
    </message>
    <message>
        <location line="+272"/>
        <source>no loadable libclang shared library was found in the toolchain, next to clangd or next to the executable; completion stays on clangd</source>
        <translation>未在工具链、clangd 旁或可执行文件旁找到可加载的 libclang 共享库；补全继续使用 clangd</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Language server: %1</source>
        <translation>语言服务器：%1</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Completion backend: %1</source>
        <translation>补全后端：%1</translation>
    </message>
    <message>
        <location line="+79"/>
        <source>Settings reloaded from %1</source>
        <translation>已从 %1 重新加载设置</translation>
    </message>
    <message>
        <location line="+148"/>
        <source>Settings overlay: %1</source>
        <translation>设置覆盖层：%1</translation>
    </message>
    <message>
        <location line="+35"/>
        <source>Large file: %1 — %2 disabled by settings.</source>
        <translation>大文件：%1——已按设置禁用 %2。</translation>
    </message>
    <message>
        <location filename="../Source/ProjectScaffolding.cpp" line="+9"/>
        <source>Cannot write %1.</source>
        <translation>无法写入 %1。</translation>
    </message>
    <message>
        <location line="+27"/>
        <source>Template file path &quot;%1&quot; escapes the project directory.</source>
        <translation>模板文件路径“%1”超出了项目目录。</translation>
    </message>
    <message>
        <location line="+19"/>
        <source>Template descriptor path &quot;%1&quot; escapes the project directory.</source>
        <translation>模板描述文件路径“%1”超出了项目目录。</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>The template did not create %1.</source>
        <translation>模板未创建 %1。</translation>
    </message>
    <message>
        <location line="+21"/>
        <source>The class name is not a valid C++ identifier.</source>
        <translation>类名不是有效的 C++ 标识符。</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>The selected base class is not supported.</source>
        <translation>不支持所选基类。</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>A generated class file path escapes the project directory.</source>
        <translation>生成的类文件路径超出了项目目录。</translation>
    </message>
    <message>
        <location line="+108"/>
        <source>Git was not found.</source>
        <translation>未找到 Git。</translation>
    </message>
    <message>
        <source>Language change takes effect after the next restart.</source>
        <translation>语言更改将在下次重启后生效。</translation>
    </message>
    <message>
        <source>Single file: compile the active file with the selected toolchain (gcc / g++ / clang / clang++ / cl.exe)</source>
        <translation>单文件：使用所选工具链（gcc / g++ / clang / clang++ / cl.exe）编译当前文件</translation>
    </message>
    <message>
        <source>Single file: compile with the kit's toolchain (F7)</source>
        <translation>单文件：使用套件中的工具链编译（F7）</translation>
    </message>
    <message>
        <source>Single file: compile the active file, then run it</source>
        <translation>单文件：编译当前文件，然后运行</translation>
    </message>
    <message>
        <source>Single file: compile, then run its program (Ctrl+F5)</source>
        <translation>单文件：编译并运行其生成的程序（Ctrl+F5）</translation>
    </message>
    <message>
        <source>Single file: run the last build without rebuilding</source>
        <translation>单文件：运行上次构建的结果，不重新构建</translation>
    </message>
    <message>
        <source>Single file: run the program from the last build (F5)</source>
        <translation>单文件：运行上次构建生成的程序（F5）</translation>
    </message>
    <message>
        <source>Project: create or refresh the build tree for the selected configuration</source>
        <translation>项目：为所选配置创建或刷新构建目录</translation>
    </message>
    <message>
        <source>Project: create or refresh its build tree</source>
        <translation>项目：创建或刷新其构建目录</translation>
    </message>
    <message>
        <source>Project: configure if needed, then build every file</source>
        <translation>项目：按需配置，然后构建所有文件</translation>
    </message>
    <message>
        <source>Project: build every file with the project backend (Ctrl+Shift+B)</source>
        <translation>项目：使用项目后端构建所有文件（Ctrl+Shift+B）</translation>
    </message>
    <message>
        <source>Project: build, then start it as soon as the build succeeds</source>
        <translation>项目：构建成功后立即启动</translation>
    </message>
    <message>
        <source>Project: build, then run it (Shift+F6)</source>
        <translation>项目：构建后运行（Shift+F6）</translation>
    </message>
    <message>
        <source>Project: run the last build without rebuilding</source>
        <translation>项目：运行上次构建的结果，不重新构建</translation>
    </message>
    <message>
        <source>Project: run the executable from the last build (F6)</source>
        <translation>项目：运行上次构建生成的可执行文件（F6）</translation>
    </message>
    <message>
        <source>&amp;Markdown Preview...</source>
        <translation>Markdown 预览(&amp;M)...</translation>
    </message>
    <message>
        <source>Command &amp;Palette...</source>
        <translation>命令面板(&amp;P)...</translation>
    </message>
    <message>
        <source>Compilation database changed (%1); restarting the language server</source>
        <translation>编译数据库已更改（%1）；正在重启语言服务器</translation>
    </message>
    <message>
        <source>Compilation database changed; restarting the language server</source>
        <translation>编译数据库已更改；正在重启语言服务器</translation>
    </message>
    <message>
        <source>Debug Inspection Views</source>
        <translation>调试检查视图</translation>
    </message>
    <message>
        <source>Embedded &amp;Terminal...</source>
        <translation>内置终端(&amp;T)...</translation>
    </message>
    <message>
        <source>Embedded Terminal</source>
        <translation>内置终端</translation>
    </message>
    <message>
        <source>Inspection &amp;Views...</source>
        <translation>检查视图(&amp;V)...</translation>
    </message>
    <message>
        <source>Kit tool &apos;%1&apos; path is invalid (%2); falling back to %3.</source>
        <translation>Kit 工具“%1”的路径无效（%2）；正在回退到 %3。</translation>
    </message>
    <message>
        <source>Kit tool &apos;%1&apos; path is invalid (%2); no fallback found.</source>
        <translation>Kit 工具“%1”的路径无效（%2）；未找到回退项。</translation>
    </message>
    <message>
        <source>Open a rendered preview of the current Markdown document</source>
        <translation>打开当前 Markdown 文档的渲染预览</translation>
    </message>
    <message>
        <source>Open locals, watches, stack, threads, registers, memory and disassembly</source>
        <translation>打开局部变量、监视、调用栈、线程、寄存器、内存和反汇编视图</translation>
    </message>
    <message>
        <source>Open the built-in interactive terminal emulator</source>
        <translation>打开内置交互式终端</translation>
    </message>
    <message>
        <source>Open the standalone test runner and coverage explorer panel</source>
        <translation>打开独立的测试运行器与覆盖率浏览面板</translation>
    </message>
    <message>
        <source>Registered as a subproject of %1.</source>
        <translation>已注册为 %1 的子项目。</translation>
    </message>
    <message>
        <source>Removed empty directory %1 after project creation failed.</source>
        <translation>项目创建失败后已移除空目录 %1。</translation>
    </message>
    <message>
        <source>Run cppcheck, clang-tidy, scan-build and complexity analysis</source>
        <translation>运行 cppcheck、clang-tidy、scan-build 与复杂度分析</translation>
    </message>
    <message>
        <source>Search and run any IDE command</source>
        <translation>搜索并运行任意 IDE 命令</translation>
    </message>
    <message>
        <source>Static &amp;Analysis...</source>
        <translation>静态分析(&amp;A)...</translation>
    </message>
    <message>
        <source>Static Analysis</source>
        <translation>静态分析</translation>
    </message>
    <message>
        <source>Terminal</source>
        <translation>终端</translation>
    </message>
    <message>
        <source>Test Runner &amp; Coverage</source>
        <translation>测试运行器与覆盖率</translation>
    </message>
    <message>
        <source>Test Runner &amp;&amp; Co&amp;verage...</source>
        <translation>测试运行器与覆盖率(&amp;V)...</translation>
    </message>
    <message>
        <source>The project was created, but it could not be added as a subproject:
%1</source>
        <translation>项目已创建，但无法添加为子项目：
%1</translation>
    </message>
    <message>
        <source>Warning: %1</source>
        <translation>警告：%1</translation>
    </message>
    <message>
        <source>git init</source>
        <translation>git init</translation>
    </message>
    <message>
        <source>Only CMake parent projects can take a subproject: %1 has no CMakeLists.txt.</source>
        <translation>只有 CMake 父项目可以添加子项目：%1 中没有 CMakeLists.txt。</translation>
    </message>
    <message>
        <source>Cannot read %1.</source>
        <translation>无法读取 %1。</translation>
    </message>
    <message>
        <source>Parent and subproject directories are required.</source>
        <translation>必须指定父项目和子项目目录。</translation>
    </message>
    <message>
        <source>A project cannot be added as its own subproject.</source>
        <translation>不能将项目添加为自身的子项目。</translation>
    </message>
    <message>
        <source>The subproject directory %1 is not inside the parent project %2.</source>
        <translation>子项目目录 %1 不在父项目 %2 目录内。</translation>
    </message>
    <message>
        <source>Project: run the executable from the last build (Ctrl+F6)</source>
        <translation>项目：运行上次构建生成的可执行文件 (Ctrl+F6)</translation>
    </message>
    <message>
        <source>Restart Shell</source>
        <translation>重启 Shell</translation>
    </message>
    <message>
        <source>No shell was found.</source>
        <translation>未找到 Shell。</translation>
    </message>
    <message>
        <source>Rerun &amp;Failed</source>
        <translation>重跑失败(&amp;F)</translation>
    </message>
    <message>
        <source>Run only the cases that failed in the last run</source>
        <translation>只运行上次失败的用例</translation>
    </message>
    <message>
        <source>(test presets: %1)</source>
        <translation>（测试预设：%1）</translation>
    </message>
    <message>
        <source>&amp;Clean Project</source>
        <translation>清理项目(&amp;C)</translation>
    </message>
    <message>
        <source>Project: remove the build products of the selected configuration</source>
        <translation>项目：删除所选配置的构建产物</translation>
    </message>
    <message>
        <source>Re&amp;build Project</source>
        <translation>重新构建项目(&amp;B)</translation>
    </message>
    <message>
        <source>Project: clean, then build</source>
        <translation>项目：先清理再构建</translation>
    </message>
    <message>
        <source>&amp;Install Project</source>
        <translation>安装项目(&amp;I)</translation>
    </message>
    <message>
        <source>Project: install the build output to its install prefix</source>
        <translation>项目：把构建产物安装到安装前缀</translation>
    </message>
    <message>
        <source>&amp;Deploy Project</source>
        <translation>部署项目(&amp;D)</translation>
    </message>
    <message>
        <source>Project: package the build output for distribution</source>
        <translation>项目：打包构建产物以便分发</translation>
    </message>
    <message>
        <source>Run Con&amp;figuration...</source>
        <translation>运行配置(&amp;F)...</translation>
    </message>
    <message>
        <source>Edit the program arguments, working directory and environment variables used when the project runs</source>
        <translation>编辑运行项目时使用的程序参数、工作目录和环境变量</translation>
    </message>
    <message>
        <source>Project: the build target used by Build, Clean, Rebuild, Install and Deploy</source>
        <translation>项目：构建、清理、重新构建、安装和部署使用的构建目标</translation>
    </message>
    <message>
        <source>All targets</source>
        <translation>所有目标</translation>
    </message>
    <message>
        <source>The plugin that opened this project is no longer loaded — cannot continue.</source>
        <translation>打开此项目的插件已不再加载——无法继续。</translation>
    </message>
    <message>
        <source>build</source>
        <translation>构建</translation>
    </message>
    <message>
        <source>clean</source>
        <translation>清理</translation>
    </message>
    <message>
        <source>rebuild</source>
        <translation>重新构建</translation>
    </message>
    <message>
        <source>install</source>
        <translation>安装</translation>
    </message>
    <message>
        <source>deploy</source>
        <translation>部署</translation>
    </message>
    <message>
        <source>No %1 steps for %2 — the required build tools are missing, or the build tree is not configured yet.</source>
        <translation>没有可用于 %2 的%1步骤——缺少所需的构建工具，或构建目录尚未配置。</translation>
    </message>
    <message>
        <source>Run configuration saved for %1.</source>
        <translation>已保存 %1 的运行配置。</translation>
    </message>
    <message>
        <source>--- Project %1 succeeded ---</source>
        <translation>--- 项目%1成功 ---</translation>
    </message>
    <message>
        <source>--- Project %1 failed (exit %2) ---</source>
        <translation>--- 项目%1失败（退出码 %2）---</translation>
    </message>
    <message>
        <source>Run Configuration</source>
        <translation>运行配置</translation>
    </message>
    <message>
        <source>Select Debug &amp;Target...</source>
        <translation>选择调试目标(&amp;T)...</translation>
    </message>
    <message>
        <source>Pick the executable Start Debugging runs instead of the last build</source>
        <translation>选择“开始调试”要运行的可执行文件，而不是上次构建的产物</translation>
    </message>
    <message>
        <source>Select Debug Target</source>
        <translation>选择调试目标</translation>
    </message>
    <message>
        <source>Executables (*.exe *.out *.app);;All files (*)</source>
        <translation>可执行文件 (*.exe *.out *.app);;所有文件 (*)</translation>
    </message>
    <message>
        <source>Debug target: %1</source>
        <translation>调试目标：%1</translation>
    </message>
    <message>
        <source>&amp;Notifications...</source>
        <translation>通知(&amp;N)...</translation>
    </message>
    <message>
        <source>Open the notification history and re-run a notification&apos;s actions</source>
        <translation>打开通知历史并重新执行通知中的操作</translation>
    </message>
    <message>
        <source>The active file is outside the open Git repository</source>
        <translation>当前文件不在打开的 Git 仓库内</translation>
    </message>
    <message>
        <source>The active file is outside the repository; showing the whole working tree instead.</source>
        <translation>当前文件不在仓库内；改为显示整个工作树。</translation>
    </message>
    <message>
        <source>Save the file before setting a breakpoint</source>
        <translation>设置断点前请先保存文件</translation>
    </message>
    <message>
        <source>Clangd Output</source>
        <translation>Clangd 输出</translation>
    </message>
    <message>
        <source>No language server for .%1 files found</source>
        <translation>未找到 .%1 文件的语言服务器</translation>
    </message>
    <message>
        <source>Install the .%1 language server or configure it in the plugin&apos;s settings. Syntax checking stays off until one is available.</source>
        <translation>请安装 .%1 语言服务器，或在插件设置中配置它。在可用之前语法检查将保持关闭。</translation>
    </message>
    <message>
        <source>Open a Markdown file before previewing it</source>
        <translation>预览前请先打开 Markdown 文件</translation>
    </message>
    <message>
        <source>Markdown Preview needs a Markdown file (.md, .markdown)</source>
        <translation>Markdown 预览需要 Markdown 文件（.md、.markdown）</translation>
    </message>
    <message>
        <source>Close</source>
        <translation>关闭</translation>
    </message>
    <message>
        <source>Notifications</source>
        <translation>通知</translation>
    </message>
    <message>
        <source>Notifications (%1)</source>
        <translation>通知 (%1)</translation>
    </message>
    <message>
        <source>Open the notification history</source>
        <translation>打开通知历史</translation>
    </message>
    <message>
        <source>Check for &amp;Updates...</source>
        <translation>检查更新(&amp;U)...</translation>
    </message>
    <message>
        <source>Switch Header/Source needs an open C/C++ file.</source>
        <translation>切换头文件/源文件需要一个已打开的 C/C++ 文件。</translation>
    </message>
    <message>
        <source>Switch Header/Source: no matching header or source for %1 (looked next to it and in the paired include/ and src/ folders).</source>
        <translation>切换头文件/源文件：找不到 %1 对应的头文件或源文件（已在同目录以及配对的 include/ 与 src/ 目录中查找）。</translation>
    </message>
    <message>
        <source>Jump to the next match of the open search (F3)</source>
        <translation>跳到当前搜索的下一个匹配项 (F3)</translation>
    </message>
    <message>
        <source>Jump to the previous match of the open search (Shift+F3)</source>
        <translation>跳到当前搜索的上一个匹配项 (Shift+F3)</translation>
    </message>
    <message>
        <source>Nothing to save: no editor is open.</source>
        <translation>没有可保存的内容：未打开任何编辑器。</translation>
    </message>
    <message>
        <source>&amp;Background Syntax Check (clangd)</source>
        <translation>后台语法检查(&amp;B) (clangd)</translation>
    </message>
    <message>
        <source>Toggle: keep the language server running in the background and underline errors and warnings as you type</source>
        <translation>开关：在后台保持语言服务器运行，并在输入时用下划线标出错误和警告</translation>
    </message>
    <message>
        <source>Toggle background diagnostics from the language server</source>
        <translation>切换来自语言服务器的后台诊断</translation>
    </message>
    <message>
        <source>Git: open a folder or a project before refreshing status.</source>
        <translation>Git：请先打开文件夹或项目，再刷新状态。</translation>
    </message>
    <message>
        <source>Nothing is staged: stage files in the Git panel before committing.</source>
        <translation>没有任何已暂存的文件：请先在 Git 面板中暂存文件再提交。</translation>
    </message>
</context>
<context>
    <name>MarkdownPreviewDialog</name>
    <message>
        <location filename="../Source/MarkdownPreviewDialog.cpp" line="+16"/>
        <source>Preview: %1</source>
        <translation>预览：%1</translation>
    </message>
</context>
<context>
    <name>OutputPanel</name>
    <message numerus="yes">
        <location filename="../Source/OutputPanel.cpp" line="+70"/>
        <source>%n error(s)</source>
        <translation>
            <numerusform>%n 个错误</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <location line="+3"/>
        <source>%n warning(s)</source>
        <translation>
            <numerusform>%n 个警告</numerusform>
        </translation>
    </message>
    <message>
        <location line="+13"/>
        <source>OUTPUT</source>
        <translation>输出</translation>
    </message>
    <message>
        <location line="+24"/>
        <source>Clangd Output</source>
        <translation>Clangd 输出</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Build Log</source>
        <translation>构建日志</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Program Output</source>
        <translation>程序输出</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Git</source>
        <translation>Git</translation>
    </message>
    <message>
        <location line="+1"/>
        <location line="+357"/>
        <source>Problems (LSP Server)</source>
        <translation>问题（LSP 服务器）</translation>
    </message>
    <message>
        <location line="-356"/>
        <location line="+362"/>
        <source>Problems (Compiler)</source>
        <translation>问题（编译器）</translation>
    </message>
    <message>
        <location line="-361"/>
        <source>Debugger</source>
        <translation>调试器</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Plugins</source>
        <translation>插件</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>ccls Output</source>
        <translation>ccls 输出</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>libclang Output</source>
        <translation>libclang 输出</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Choose what the output area shows</source>
        <translation>选择输出区域显示的内容</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Clear</source>
        <translation>清除</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Clear the channel on screen</source>
        <translation>清除屏幕上的频道</translation>
    </message>
    <message>
        <location line="+13"/>
        <source>No language server output yet.</source>
        <translation>尚无语言服务器输出。</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>No ccls output yet.</source>
        <translation>尚无 ccls 输出。</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>No libclang output yet.</source>
        <translation>尚无 libclang 输出。</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>No build output yet.</source>
        <translation>尚无构建输出。</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>No program output yet.</source>
        <translation>尚无程序输出。</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>No git output yet.</source>
        <translation>尚无 Git 输出。</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>No debug session yet. Build the program, then Debug &gt; Start Debugging.</source>
        <translation>尚无调试会话。请先构建程序，然后选择 调试 &gt; 开始调试。</translation>
    </message>
    <message>
        <location line="+10"/>
        <source>Type program input here, press Enter to send (enabled while a program runs)</source>
        <translation>在此输入程序输入，按回车发送（程序运行时可用）</translation>
    </message>
    <message>
        <location line="+11"/>
        <source>Type a debugger command here, press Enter to send (enabled while a session runs)</source>
        <translation>在此输入调试器命令，按回车发送（会话运行时可用）</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>No plugin output yet.</source>
        <translation>尚无插件输出。</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>Problem</source>
        <translation>问题</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Location</source>
        <translation>位置</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>File</source>
        <translation>文件</translation>
    </message>
    <message>
        <location line="+92"/>
        <source>No output from &quot;%1&quot; yet.</source>
        <translation>尚无“%1”的输出。</translation>
    </message>
    <message>
        <location line="+24"/>
        <source>No terminal session yet.</source>
        <translation>尚无终端会话。</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Type a shell command here, press Enter to send (enabled while the terminal runs)</source>
        <translation>在此输入 shell 命令，按回车发送（终端运行时可用）</translation>
    </message>
    <message>
        <location line="+225"/>
        <source>No problems detected.</source>
        <translation>未检测到问题。</translation>
    </message>
    <message>
        <location line="+18"/>
        <source>Build</source>
        <translation>构建</translation>
    </message>
    <message>
        <location line="+18"/>
        <source>Ln %1, Col %2</source>
        <translation>行 %1，列 %2</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>%1 at %2:%3:%4</source>
        <translation>%1 于 %2:%3:%4</translation>
    </message>
    <message>
        <location line="+49"/>
        <source>Send</source>
        <translation>发送</translation>
    </message>
</context>
<context>
    <name>ProjectManager</name>
    <message>
        <location filename="../Source/ProjectManager.cpp" line="+251"/>
        <source>PROJECT</source>
        <translation>项目</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>No project is open.</source>
        <translation>未打开项目。</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Open Project...</source>
        <translation>打开项目...</translation>
    </message>
    <message>
        <location line="+23"/>
        <source>Name</source>
        <translation>名称</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Type</source>
        <translation>类型</translation>
    </message>
    <message>
        <location line="+33"/>
        <source>New File...</source>
        <translation>新建文件...</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>New Folder...</source>
        <translation>新建文件夹...</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Rename...</source>
        <translation>重命名...</translation>
    </message>
    <message>
        <location line="+4"/>
        <location line="+307"/>
        <location line="+7"/>
        <source>Delete</source>
        <translation>删除</translation>
    </message>
    <message>
        <location line="-70"/>
        <location line="+7"/>
        <source>New File</source>
        <translation>新建文件</translation>
    </message>
    <message>
        <location line="-7"/>
        <source>File name:</source>
        <translation>文件名：</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Could not create the file &quot;%1&quot;: %2</source>
        <translation>无法创建文件“%1”：%2</translation>
    </message>
    <message>
        <location line="+9"/>
        <location line="+7"/>
        <source>New Folder</source>
        <translation>新建文件夹</translation>
    </message>
    <message>
        <location line="-7"/>
        <source>Folder name:</source>
        <translation>文件夹名称：</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Could not create the folder &quot;%1&quot;: %2</source>
        <translation>无法创建文件夹“%1”：%2</translation>
    </message>
    <message>
        <location line="+13"/>
        <location line="+7"/>
        <source>Rename</source>
        <translation>重命名</translation>
    </message>
    <message>
        <location line="-7"/>
        <source>New name:</source>
        <translation>新名称：</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Could not rename &quot;%1&quot;: %2</source>
        <translation>无法重命名“%1”：%2</translation>
    </message>
    <message>
        <location line="+13"/>
        <source>Move the folder &quot;%1&quot; and everything in it to the trash?</source>
        <translation>将文件夹“%1”及其所有内容移到回收站？</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Move the file &quot;%1&quot; to the trash?</source>
        <translation>将文件“%1”移到回收站？</translation>
    </message>
    <message>
        <location line="+10"/>
        <source>Could not delete &quot;%1&quot;: %2</source>
        <translation>无法删除“%1”：%2</translation>
    </message>
    <message>
        <source>Config</source>
        <translation>配置</translation>
    </message>
    <message>
        <source>Go Source</source>
        <translation>Go 源码</translation>
    </message>
    <message>
        <source>Java Source</source>
        <translation>Java 源码</translation>
    </message>
    <message>
        <source>JavaScript Source</source>
        <translation>JavaScript 源码</translation>
    </message>
    <message>
        <source>Python Source</source>
        <translation>Python 源码</translation>
    </message>
    <message>
        <source>Rust Source</source>
        <translation>Rust 源码</translation>
    </message>
    <message>
        <source>TypeScript Source</source>
        <translation>TypeScript 源码</translation>
    </message>
    <message>
        <source>Zig Source</source>
        <translation>Zig 源码</translation>
    </message>
</context>
<context>
    <name>ProjectSearchDialog</name>
    <message>
        <location filename="../Source/ProjectSearchDialog.cpp" line="+178"/>
        <source>Search in Project — %1</source>
        <translation>在项目中搜索 — %1</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Search text (regular expressions when enabled)</source>
        <translation>搜索文本（启用时使用正则表达式）</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>&amp;Case sensitive</source>
        <translation>区分大小写(&amp;C)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>&amp;Whole word</source>
        <translation>整词匹配(&amp;W)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Re&amp;gex</source>
        <translation>正则表达式(&amp;G)</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>&amp;Search</source>
        <translation>搜索(&amp;S)</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Line</source>
        <translation>行</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Match</source>
        <translation>匹配</translation>
    </message>
    <message>
        <location line="+73"/>
        <source>Type something to search for.</source>
        <translation>请输入要搜索的内容。</translation>
    </message>
    <message>
        <location line="+13"/>
        <source>Invalid regular expression: %1</source>
        <translation>无效的正则表达式：%1</translation>
    </message>
    <message>
        <location line="+50"/>
        <source>Search stopped.</source>
        <translation>搜索已停止。</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>No matches. %1 files scanned.</source>
        <translation>无匹配。已扫描 %1 个文件。</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>%1 matches in %2 files.</source>
        <translation>在 %2 个文件中有 %1 处匹配。</translation>
    </message>
    <message>
        <location line="+22"/>
        <source>Searching… %1 matches so far.</source>
        <translation>正在搜索… 目前 %1 处匹配。</translation>
    </message>
    <message>
        <source>Expand All</source>
        <translation>展开全部</translation>
    </message>
    <message>
        <source>Collapse All</source>
        <translation>折叠全部</translation>
    </message>
</context>
<context>
    <name>QObject</name>
    <message>
        <location filename="../Source/ProjectManager.cpp" line="-432"/>
        <source>Folder</source>
        <translation>文件夹</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>CMake</source>
        <translation>CMake</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>C Source</source>
        <translation>C 源文件</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>C++ Source</source>
        <translation>C++ 源文件</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>C++ Header</source>
        <translation>C++ 头文件</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>C++ Inline</source>
        <translation>C++ 内联文件</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>CMake Script</source>
        <translation>CMake 脚本</translation>
    </message>
    <message>
        <location filename="../Source/Theme.cpp" line="+133"/>
        <source>Default (system)</source>
        <translation>默认（跟随系统）</translation>
    </message>
    <message>
        <location line="+450"/>
        <source>Themes are named token sets: pick one and it is applied at once. Every edit is saved to theme.json.</source>
        <translation>主题是命名的令牌集合：选择一个即可整体应用；每处修改都会保存到 theme.json。</translation>
    </message>
    <message>
        <location line="+9"/>
        <source>Theme:</source>
        <translation>主题：</translation>
    </message>
    <message>
        <location line="+7"/>
        <location line="+149"/>
        <source>New theme</source>
        <translation>新建主题</translation>
    </message>
    <message>
        <location line="-148"/>
        <source>Duplicate</source>
        <translation>复制</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Rename...</source>
        <translation>重命名...</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Delete</source>
        <translation>删除</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Reset to defaults</source>
        <translation>恢复默认值</translation>
    </message>
    <message>
        <location line="+10"/>
        <source>Token</source>
        <translation>令牌</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Colour</source>
        <translation>颜色</translation>
    </message>
    <message>
        <location line="+15"/>
        <source>Double-click a row to choose a colour.</source>
        <translation>双击一行以选择颜色。</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Action icons</source>
        <translation>操作图标</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Action</source>
        <translation>操作</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Text</source>
        <translation>文本</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Icon</source>
        <translation>图标</translation>
    </message>
    <message>
        <location line="+27"/>
        <source>Choose icon...</source>
        <translation>选择图标...</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Clear icon</source>
        <translation>清除图标</translation>
    </message>
    <message>
        <location line="+36"/>
        <source>(default)</source>
        <translation>（默认）</translation>
    </message>
    <message>
        <location line="+69"/>
        <source>%1 (copy)</source>
        <translation>%1（副本）</translation>
    </message>
    <message>
        <location line="+18"/>
        <source>Rename theme</source>
        <translation>重命名主题</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Theme name:</source>
        <translation>主题名称：</translation>
    </message>
    <message>
        <location line="+49"/>
        <source>Choose %1</source>
        <translation>选择%1</translation>
    </message>
    <message>
        <location line="+26"/>
        <source>Choose an icon</source>
        <translation>选择图标</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Images (*.svg *.png *.ico *.xpm);;All files (*)</source>
        <translation>图像 (*.svg *.png *.ico *.xpm);;所有文件 (*)</translation>
    </message>
    <message>
        <source>Use the custom title bar (frameless window)</source>
        <translation>使用自定义标题栏（无边框窗口）</translation>
    </message>
    <message>
        <source>Language server (pyright)</source>
        <translation>语言服务器（pyright）</translation>
    </message>
    <message>
        <source>pyright-langserver executable; empty = PATH</source>
        <translation>pyright-langserver 可执行文件；留空则查 PATH</translation>
    </message>
    <message>
        <source>Python Source</source>
        <translation>Python 源码</translation>
    </message>
    <message>
        <source>Go Source</source>
        <translation>Go 源码</translation>
    </message>
    <message>
        <source>Rust Source</source>
        <translation>Rust 源码</translation>
    </message>
    <message>
        <source>Zig Source</source>
        <translation>Zig 源码</translation>
    </message>
    <message>
        <source>Java Source</source>
        <translation>Java 源码</translation>
    </message>
    <message>
        <source>JavaScript Source</source>
        <translation>JavaScript 源码</translation>
    </message>
    <message>
        <source>TypeScript Source</source>
        <translation>TypeScript 源码</translation>
    </message>
    <message>
        <source>Config</source>
        <translation>配置</translation>
    </message>
</context>
<context>
    <name>SettingsDialog</name>
    <message>
        <location filename="../Source/SettingsDialog.cpp" line="-2871"/>
        <source>gcc</source>
        <translation>gcc</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>g++</source>
        <translation>g++</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>clang</source>
        <translation>clang</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>clang++</source>
        <translation>clang++</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>cl (MSVC)</source>
        <translation>cl (MSVC)</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>gdb</source>
        <translation>gdb</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>lldb</source>
        <translation>lldb</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Clangd</source>
        <translation>Clangd</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Clang-Format</source>
        <translation>Clang-Format</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>CMake</source>
        <translation>CMake</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Ninja</source>
        <translation>Ninja</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>GNU Make</source>
        <translation>GNU Make</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>MSBuild</source>
        <translation>MSBuild</translation>
    </message>
    <message>
        <location line="+121"/>
        <source>(built-in default)</source>
        <translation>(内置默认)</translation>
    </message>
</context>
<context>
    <name>StartupPage</name>
    <message>
        <location filename="../Source/StartupPage.cpp" line="+30"/>
        <source>A lightweight C/C++ IDE</source>
        <translation>轻量级 C/C++ IDE</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>New File</source>
        <translation>新建文件</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Open File...</source>
        <translation>打开文件...</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Open Project...</source>
        <translation>打开项目...</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Open Folder...</source>
        <translation>打开文件夹...</translation>
    </message>
    <message>
        <location line="+17"/>
        <source>Recent</source>
        <translation>最近</translation>
    </message>
    <message>
        <location line="+25"/>
        <source>No recent files yet</source>
        <translation>尚无最近文件</translation>
    </message>
    <message>
        <location line="+18"/>
        <source>Toolchains &amp; Kits</source>
        <translation>工具链和套件</translation>
    </message>
    <message>
        <location line="+4"/>
        <source>Not checked.</source>
        <translation>未检查。</translation>
    </message>
    <message>
        <location line="+18"/>
        <source>Nothing to check — no toolchains or kits are configured.</source>
        <translation>无可检查项 — 未配置工具链或套件。</translation>
    </message>
    <message>
        <location line="+16"/>
        <source>Checking toolchains and kits... %1/%2</source>
        <translation>正在检查工具链和套件... %1/%2</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>All toolchains and kits are ready.</source>
        <translation>所有工具链和套件已就绪。</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>%1 of %2 have a problem — see the red rows.</source>
        <translation>%2 个中有 %1 个存在问题 — 请查看红色行。</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>OK</source>
        <translation>确定</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>missing: %1</source>
        <translation>缺少：%1</translation>
    </message>
</context>
<context>
    <name>TerminalWidget</name>
    <message>
        <location filename="../Source/TerminalWidget.cpp" line="+261"/>
        <source>Process finished</source>
        <translation>进程已结束</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Process finished with exit code %1</source>
        <translation>进程已结束，退出码 %1</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Process failed to start</source>
        <translation>进程启动失败</translation>
    </message>
    <message>
        <location line="+420"/>
        <source>Copied %1 characters</source>
        <translation>已复制 %1 个字符</translation>
    </message>
    <message>
        <location line="+47"/>
        <source>Copy</source>
        <translation>复制</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Paste</source>
        <translation>粘贴</translation>
    </message>
    <message>
        <location line="+3"/>
        <source>Select All</source>
        <translation>全选</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Clear Screen</source>
        <translation>清屏</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Clear Scrollback</source>
        <translation>清除回滚缓冲</translation>
    </message>
</context>
<context>
    <name>TestExplorerPanel</name>
    <message>
        <location filename="../Source/TestExplorerPanel.cpp" line="+39"/>
        <source>Path to CMakeLists.txt</source>
        <translation>CMakeLists.txt 路径</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Build directory</source>
        <translation>构建目录</translation>
    </message>
    <message>
        <location line="+8"/>
        <source>Project</source>
        <translation>项目</translation>
    </message>
    <message>
        <location line="+2"/>
        <source>Build</source>
        <translation>构建</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>Discover</source>
        <translation>发现</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Run All</source>
        <translation>全部运行</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Run Selected</source>
        <translation>运行所选</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Rerun Failed</source>
        <translation>重新运行失败项</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Stop</source>
        <translation>停止</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>Coverage…</source>
        <translation>覆盖率…</translation>
    </message>
    <message>
        <location line="+4"/>
        <source> min</source>
        <translation> 分钟</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Timeout</source>
        <translation>超时</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Test</source>
        <translation>测试</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Outcome</source>
        <translation>结果</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Time</source>
        <translation>时间</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>Message</source>
        <translation>消息</translation>
    </message>
    <message>
        <location line="+25"/>
        <source>No project loaded.</source>
        <translation>未加载项目。</translation>
    </message>
    <message>
        <location line="+30"/>
        <source>No test framework recognised in this project.</source>
        <translation>此项目中未识别到测试框架。</translation>
    </message>
    <message>
        <location line="+1"/>
        <source>%1 detected. %2 executable(s).</source>
        <translation>检测到 %1。%2 个可执行文件。</translation>
    </message>
    <message>
        <location line="+29"/>
        <location line="+26"/>
        <location line="+13"/>
        <source>$ %1</source>
        <translation>$ %1</translation>
    </message>
    <message>
        <location line="-22"/>
        <source>No test executable found. Build the project first.</source>
        <translation>未找到测试可执行文件。请先构建项目。</translation>
    </message>
    <message>
        <location line="+18"/>
        <source>A run is already in progress.</source>
        <translation>已有运行正在进行中。</translation>
    </message>
    <message>
        <location line="+5"/>
        <source>%1: %2</source>
        <translation>%1：%2</translation>
    </message>
    <message>
        <location line="+12"/>
        <source>--- %1 timed out after %2 min ---</source>
        <translation>--- %1 在 %2 分钟后超时 ---</translation>
    </message>
    <message>
        <location line="+31"/>
        <source>Run all tests</source>
        <translation>运行所有测试</translation>
    </message>
    <message>
        <location line="+23"/>
        <source>Select a test first.</source>
        <translation>请先选择一个测试。</translation>
    </message>
    <message>
        <location line="+14"/>
        <source>Run %1</source>
        <translation>运行 %1</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>No failed test to rerun.</source>
        <translation>没有可重新运行的失败测试。</translation>
    </message>
    <message>
        <location line="+26"/>
        <source>Rerun failed</source>
        <translation>重新运行失败项</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>--- killed ---</source>
        <translation>--- 已终止 ---</translation>
    </message>
    <message>
        <location line="+21"/>
        <source>%1 test(s) discovered.</source>
        <translation>已发现 %1 个测试。</translation>
    </message>
    <message>
        <location line="+41"/>
        <source>all passed</source>
        <translation>全部通过</translation>
    </message>
    <message>
        <location line="+0"/>
        <source>not green</source>
        <translation>未全部通过</translation>
    </message>
    <message>
        <location line="+48"/>
        <source>Set the build directory first.</source>
        <translation>请先设置构建目录。</translation>
    </message>
    <message>
        <location line="+13"/>
        <source>No coverage.info in %1. Run: lcov --capture --directory &lt;build&gt; --output-file coverage.info</source>
        <translation>%1 中没有 coverage.info。请运行：lcov --capture --directory &lt;build&gt; --output-file coverage.info</translation>
    </message>
    <message>
        <location line="+14"/>
        <source>No coverage data.</source>
        <translation>无覆盖率数据。</translation>
    </message>
    <message>
        <location line="+6"/>
        <source>%1 — %2% (%3/%4)</source>
        <translation>%1 — %2%（%3/%4）</translation>
    </message>
    <message>
        <source>Merged %1 .gcov files.</source>
        <translation>已合并 %1 个 .gcov 文件。</translation>
    </message>
</context>
    <context>
        <name>CppToolchainPlugin</name>
        <message>
            <source>C/C++ Toolchain</source>
            <translation>C/C++ 工具链</translation>
        </message>
    </context>
<context>
    <name>PluginManager</name>
    <message>
        <source>%1 Toolchains</source>
        <translation>%1 工具链</translation>
    </message>
    <message>
        <source>Languages</source>
        <translation>语言</translation>
    </message>
    <message>
        <source>Toolchains</source>
        <translation>工具链</translation>
    </message>
    <message>
        <source>Executables this language's plugin uses. Empty means the plugin resolves the tool itself.</source>
        <translation>此语言插件使用的可执行文件。留空则由插件自行解析工具。</translation>
    </message>
    <message>
        <source>Compiler</source>
        <translation>编译器</translation>
    </message>
    <message>
        <source>Interpreter</source>
        <translation>解释器</translation>
    </message>
    <message>
        <source>Language server</source>
        <translation>语言服务器</translation>
    </message>
    <message>
        <source>Formatter</source>
        <translation>格式化工具</translation>
    </message>
    <message>
        <source>%1 Tools</source>
        <translation>%1 工具</translation>
    </message>
    <message>
        <source>Tools</source>
        <translation>工具</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::CustomTitleBar</name>
    <message>
        <source>LightC++ IDE</source>
        <translation>LightC++ IDE</translation>
    </message>
    <message>
        <source>Minimize</source>
        <translation>最小化</translation>
    </message>
    <message>
        <source>Maximize / Restore</source>
        <translation>最大化 / 还原</translation>
    </message>
    <message>
        <source>Close</source>
        <translation>关闭</translation>
    </message>
</context>
<context>
    <name>LightCpp::Plugin::Markdown::MarkdownPlugin</name>
    <message>
        <source>Markdown</source>
        <translation>Markdown</translation>
    </message>
    <message>
        <source>Markdown Document</source>
        <translation>Markdown 文档</translation>
    </message>
    <message>
        <source>Preview Markdown</source>
        <translation>预览 Markdown</translation>
    </message>
    <message>
        <source>Markdown Outline</source>
        <translation>Markdown 大纲</translation>
    </message>
    <message>
        <source>Markdown Statistics</source>
        <translation>Markdown 统计</translation>
    </message>
    <message>
        <source>Markdown Preview</source>
        <translation>Markdown 预览</translation>
    </message>
    <message>
        <source>Markdown plugin ready (highlighting, preview, outline, stats, markdownlint, marksman).</source>
        <translation>Markdown 插件已就绪（高亮、预览、大纲、统计、markdownlint、marksman）。</translation>
    </message>
</context>

<context>
    <name>LightCpp::Plugins::Python::PythonBackend</name>
    <message>
        <source>Language server (pyright)</source>
        <translation>语言服务器（pyright）</translation>
    </message>
    <message>
        <source>pyright-langserver executable; empty = PATH</source>
        <translation>pyright-langserver 可执行文件；留空则查 PATH</translation>
    </message>
</context>

<context>
    <name>LightCpp::App::RunConfigurationDialog</name>
    <message>
        <source>Run Configuration</source>
        <translation>运行配置</translation>
    </message>
    <message>
        <source>One argument per line; leave empty to use the project default.</source>
        <translation>每行一个参数；留空则使用项目默认值。</translation>
    </message>
    <message>
        <source>Program &amp;arguments:</source>
        <translation>程序参数(&amp;A)：</translation>
    </message>
    <message>
        <source>Empty = the project directory</source>
        <translation>留空 = 项目目录</translation>
    </message>
    <message>
        <source>&amp;Browse...</source>
        <translation>浏览(&amp;B)...</translation>
    </message>
    <message>
        <source>Working Directory</source>
        <translation>工作目录</translation>
    </message>
    <message>
        <source>&amp;Working directory:</source>
        <translation>工作目录(&amp;W)：</translation>
    </message>
    <message>
        <source>One NAME=value per line; empty lines and lines without '=' are ignored.</source>
        <translation>每行一个 NAME=value；空行和缺少“=”的行会被忽略。</translation>
    </message>
    <message>
        <source>&amp;Environment variables:</source>
        <translation>环境变量(&amp;E)：</translation>
    </message>
    <message>
        <source>These settings apply when the project is run from the IDE. Relative working directories resolve against the project folder.</source>
        <translation>这些设置在使用 IDE 运行项目时生效。相对工作目录以项目文件夹为基准解析。</translation>
    </message>
</context>
<context>
    <name>LightCpp::App::NotificationCenter</name>
    <message>
        <location filename="../Source/NotificationCenter.cpp" line="+254"/>
        <source>Notifications</source>
        <translation>通知</translation>
    </message>
    <message>
        <location line="+18"/>
        <source>Clear History</source>
        <translation>清空历史</translation>
    </message>
    <message>
        <location line="+7"/>
        <source>Close</source>
        <translation>关闭</translation>
    </message>
    <message>
        <location line="+16"/>
        <source>No notifications yet.</source>
        <translation>暂无通知。</translation>
    </message>
</context>
<context>
    <name>NotificationCenter</name>
    <message>
        <location filename="../Source/NotificationCenter.cpp" line="-216"/>
        <source>Dismiss</source>
        <translation>关闭</translation>
    </message>
</context>
<context>
    <name>GitCommitDialog</name>
    <message>
        <source>Commit</source>
        <translation>提交</translation>
    </message>
    <message>
        <source>Branch %1 — %2 file(s) staged</source>
        <translation>分支 %1 — 已暂存 %2 个文件</translation>
    </message>
    <message>
        <source>(detached HEAD)</source>
        <translation>（游离 HEAD）</translation>
    </message>
    <message>
        <source>The working tree has no changes to commit.</source>
        <translation>工作区没有可提交的更改。</translation>
    </message>
    <message>
        <source>Nothing is staged. Tick "Stage all changes" to commit every change, or stage files in the Git panel first.</source>
        <translation>没有已暂存的更改。勾选“提交前暂存所有更改”以提交全部改动，或先在 Git 面板中暂存文件。</translation>
    </message>
    <message>
        <source>Commit message</source>
        <translation>提交说明</translation>
    </message>
    <message>
        <source>&amp;Amend the last commit</source>
        <translation>修正上次提交(&amp;M)</translation>
    </message>
    <message>
        <source>Replace the most recent commit instead of adding a new one</source>
        <translation>替换最近一次提交，而不是新增一次提交</translation>
    </message>
    <message>
        <source>Stage &amp;all changes before committing</source>
        <translation>提交前暂存所有更改(&amp;A)</translation>
    </message>
    <message>
        <source>Runs git add -A first, like the Git panel's commit box does when nothing is staged</source>
        <translation>会先执行 git add -A，与 Git 面板在无暂存内容时的提交框行为一致</translation>
    </message>
    <message>
        <source>&amp;Sign commit (GPG)</source>
        <translation>签名提交 (GPG)(&amp;S)</translation>
    </message>
    <message>
        <source>Passes -S to git commit</source>
        <translation>向 git commit 传递 -S</translation>
    </message>
    <message>
        <source>Add Signed-&amp;off-by</source>
        <translation>添加 Signed-off-by(&amp;O)</translation>
    </message>
    <message>
        <source>Passes -s to add a Signed-off-by trailer</source>
        <translation>传递 -s 以附加 Signed-off-by 行</translation>
    </message>
    <message>
        <source>&amp;Commit</source>
        <translation>提交(&amp;C)</translation>
    </message>
</context>
</TS>
