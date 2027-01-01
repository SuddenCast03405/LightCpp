// 语言层插件的纯函数测试（Spec.cpp）：项目识别、命令规划、LSP / 格式化 /
// 测试 / 调试参数。这层代码被编译进每个语言插件的动态库，但不经过宿主调用，
// 因此在这里直接编译源码并逐项验证，避免它们成为无人检查的死代码。
#include <string>
#include <utility>
#include <vector>

#include "lightcpp/fs.h"
#include "test_framework.h"

#include "../../plugins/kernel/AsmPlugin/AsmSpec.h"
#include "../../plugins/kernel/CssPlugin/CssSpec.h"
#include "../../plugins/kernel/GoPlugin/GoSpec.h"
#include "../../plugins/kernel/HtmlPlugin/HtmlSpec.h"
#include "../../plugins/kernel/IniPlugin/IniSpec.h"
#include "../../plugins/kernel/JavaPlugin/JavaSpec.h"
#include "../../plugins/kernel/JavascriptPlugin/JavascriptSpec.h"
#include "../../plugins/kernel/JsonPlugin/JsonSpec.h"
#include "../../plugins/kernel/PythonPlugin/PythonSpec.h"
#include "../../plugins/kernel/RustPlugin/RustSpec.h"
#include "../../plugins/kernel/TypescriptPlugin/TypescriptSpec.h"
#include "../../plugins/kernel/YamlPlugin/YamlSpec.h"
#include "../../plugins/kernel/ZigPlugin/ZigSpec.h"

using namespace lightcpp;

namespace {

std::string makeSpecDir(const std::string& name,
                        const std::vector<std::pair<std::string, std::string>>& files) {
    const std::string dir = fs::join(fs::currentDirectory(), "lightcpp-langspec-" + name);
    fs::makeDirectories(dir);
    for (const auto& [relative, content] : files) {
        const std::string path = fs::join(dir, relative);
        fs::makeDirectories(fs::parent(path));
        fs::writeFile(path, content);
    }
    return dir;
}

bool has(const std::vector<std::string>& values, const std::string& needle) {
    for (const std::string& value : values) {
        if (value == needle) {
            return true;
        }
    }
    return false;
}

const std::string* valueAfter(const std::vector<std::string>& values, const std::string& flag) {
    for (std::size_t i = 0; i + 1 < values.size(); ++i) {
        if (values[i] == flag) {
            return &values[i + 1];
        }
    }
    return nullptr;
}

}  // namespace

LIGHTC_TEST(go_spec_project_and_commands) {
    using namespace lightcpp::go;
    const std::string dir = makeSpecDir("go", {{"go.mod", "module example.com/demo\n"},
                                               {"go.work", "go 1.21\n"}});
    const ProjectInfo info = detectProject(dir);
    CHECK_TRUE(info.isModule);
    CHECK_TRUE(info.isWorkspace);
    CHECK_EQ(info.moduleFile, fs::join(dir, "go.mod"));

    const Command build = planAction("build", dir, "", "demo", "prod", "linux", "amd64",
                                     "-mod=vendor", "local", false, false, 4, "");
    CHECK_EQ(build.program, std::string("go"));
    CHECK_TRUE(has(build.arguments, "build"));
    CHECK_TRUE(has(build.arguments, "-tags"));
    CHECK_TRUE(has(build.arguments, "prod"));
    const std::string* output = valueAfter(build.arguments, "-o");
    CHECK_TRUE(output != nullptr && *output == "demo");
    const std::string* jobs = valueAfter(build.arguments, "-p");
    CHECK_TRUE(jobs != nullptr && *jobs == "4");
    CHECK_TRUE(build.arguments.back() == "./...");
    CHECK_TRUE(has(build.environment, "GOOS=linux"));
    CHECK_TRUE(has(build.environment, "GOARCH=amd64"));
    CHECK_TRUE(has(build.environment, "GOFLAGS=-mod=vendor"));
    CHECK_TRUE(has(build.environment, "GOTOOLCHAIN=local"));

    const Command test = planAction("test", dir, "./pkg", "", "", "", "", "", "", true, true, 0,
                                    "TestSum");
    CHECK_TRUE(has(test.arguments, "test"));
    CHECK_TRUE(has(test.arguments, "-run"));
    CHECK_TRUE(has(test.arguments, "TestSum"));
    CHECK_TRUE(has(test.arguments, "-race"));
    CHECK_TRUE(has(test.arguments, "-cover"));
    CHECK_TRUE(test.arguments.back() == "./pkg");

    const DebugLaunch launch = debugLaunch("exec", "/bin/demo", "127.0.0.1:9000", 0, "");
    CHECK_EQ(launch.command.program, std::string("dlv"));
    CHECK_TRUE(has(launch.command.arguments, "exec"));
    CHECK_TRUE(has(launch.command.arguments, "--listen=127.0.0.1:9000"));
    CHECK_TRUE(has(launch.command.arguments, "--headless"));

    CHECK_TRUE(lspArguments().empty());
    const std::vector<std::string> format = formatArguments("main.go", true);
    CHECK_EQ(format.size(), static_cast<std::size_t>(2));
    CHECK_EQ(format[0], std::string("-l"));
    CHECK_EQ(format[1], std::string("main.go"));
    const std::vector<std::string> goTest = testArguments("./...", "TestX", true, false);
    CHECK_TRUE(has(goTest, "-run"));
    CHECK_TRUE(has(goTest, "-race"));
}

LIGHTC_TEST(rust_spec_project_and_commands) {
    using namespace lightcpp::rust;
    const std::string dir = makeSpecDir(
        "rust", {{"Cargo.toml", "[workspace]\nmembers = [\"app\"]\n"}});
    const ProjectInfo info = detectProject(dir);
    CHECK_TRUE(info.isCargoProject);
    CHECK_TRUE(info.isWorkspace);
    CHECK_EQ(info.manifest, fs::join(dir, "Cargo.toml"));

    const Command build = planAction("build", dir, "release", "app", {"a", "b"}, true,
                                     "x86_64-unknown-linux-gnu", 4, "");
    CHECK_EQ(build.program, std::string("cargo"));
    CHECK_EQ(build.arguments[0], std::string("build"));
    const std::string* manifest = valueAfter(build.arguments, "--manifest-path");
    CHECK_TRUE(manifest != nullptr && *manifest == fs::join(dir, "Cargo.toml"));
    CHECK_TRUE(has(build.arguments, "--release"));
    const std::string* package = valueAfter(build.arguments, "--package");
    CHECK_TRUE(package != nullptr && *package == "app");
    const std::string* target = valueAfter(build.arguments, "--target");
    CHECK_TRUE(target != nullptr && *target == "x86_64-unknown-linux-gnu");
    CHECK_TRUE(has(build.arguments, "--no-default-features"));
    const std::string* features = valueAfter(build.arguments, "--features");
    CHECK_TRUE(features != nullptr && *features == "a,b");
    const std::string* jobs = valueAfter(build.arguments, "--jobs");
    CHECK_TRUE(jobs != nullptr && *jobs == "4");

    const Command fmt = planAction("fmt", dir, "", "", {}, false, "", 0, "");
    CHECK_EQ(fmt.arguments[0], std::string("fmt"));
    CHECK_TRUE(has(fmt.arguments, "--all"));

    const std::vector<std::string> test = testArguments("filter_x", true, false);
    CHECK_EQ(test[0], std::string("test"));
    CHECK_TRUE(has(test, "--doc"));
    CHECK_TRUE(valueAfter(test, "--") != nullptr && *valueAfter(test, "--") == "filter_x");

    const std::vector<std::string> format = formatArguments("main.rs", true);
    CHECK_EQ(format[0], std::string("--edition"));
    CHECK_EQ(format[1], std::string("2021"));
    CHECK_TRUE(has(format, "--check"));

    const std::string exe = executablePath("/tmp/target", "release", "app");
    CHECK_TRUE(exe.find("release") != std::string::npos);
    CHECK_TRUE(exe.find("app") != std::string::npos);
}

LIGHTC_TEST(zig_spec_project_and_commands) {
    using namespace lightcpp::zig;
    const std::string dir = makeSpecDir("zig", {{"build.zig", "pub fn build() void {}\n"},
                                                {"build.zig.zon", ".{}\n"}});
    const ProjectInfo info = detectProject(dir);
    CHECK_TRUE(info.isZigProject);
    CHECK_TRUE(info.hasZon);
    CHECK_EQ(info.buildFile, fs::join(dir, "build.zig"));

    const Command build = planAction("build", dir, "ReleaseSafe", "x86_64-linux", 2,
                                     "-Dfoo=bar", "", "", "");
    CHECK_EQ(build.program, std::string("zig"));
    CHECK_EQ(build.arguments[0], std::string("build"));
    CHECK_TRUE(has(build.arguments, "-Doptimize=ReleaseSafe"));
    CHECK_TRUE(has(build.arguments, "-Dtarget=x86_64-linux"));
    CHECK_TRUE(has(build.arguments, "-j2"));
    CHECK_TRUE(has(build.arguments, "-Dfoo=bar"));

    const Command run = planAction("run", dir, "Debug", "", 0, "", "", "", "");
    CHECK_EQ(run.arguments[0], std::string("build"));
    CHECK_EQ(run.arguments[1], std::string("run"));
    CHECK_TRUE(has(run.arguments, "-Doptimize=Debug"));

    const std::vector<std::string> format = formatArguments("", true);
    CHECK_EQ(format[0], std::string("fmt"));
    CHECK_TRUE(has(format, "--check"));
    CHECK_TRUE(has(format, "--stdin"));

    const std::vector<std::string> test = testArguments("main.zig", "add");
    CHECK_EQ(test[0], std::string("test"));
    CHECK_TRUE(valueAfter(test, "--test-filter") != nullptr);

    const std::string exe = executablePath("/tmp/install", "app");
    CHECK_TRUE(exe.find("install") != std::string::npos);
    CHECK_TRUE(exe.find("app") != std::string::npos);
}

LIGHTC_TEST(python_spec_project_and_commands) {
    using namespace lightcpp::python;
    const std::string dir = makeSpecDir(
        "python", {{"pyproject.toml", "[project]\nname = \"demo\"\n"},
                   {"requirements.txt", "pytest\n"}});
    const ProjectInfo info = detectProject(dir);
    CHECK_TRUE(info.isPythonProject);
    CHECK_TRUE(info.hasPyproject);
    CHECK_TRUE(info.hasRequirements);
    CHECK_EQ(info.manifest, fs::join(dir, "pyproject.toml"));

    const Command run = planAction("run", dir, "/usr/bin/python3", "pip", "", "main.py", "", "--flag",
                                   "");
    CHECK_EQ(run.program, std::string("/usr/bin/python3"));
    CHECK_EQ(run.arguments[0], std::string("main.py"));
    CHECK_TRUE(has(run.arguments, "--flag"));

    const Command install = planAction("install", dir, "python3", "pip", "", "", "", "", "req.txt");
    CHECK_TRUE(has(install.arguments, "-m"));
    CHECK_TRUE(has(install.arguments, "pip"));
    CHECK_TRUE(valueAfter(install.arguments, "-r") != nullptr &&
               *valueAfter(install.arguments, "-r") == "req.txt");

    const Command test = planAction("test", dir, "python3", "pip", "", "tests", "TestX", "", "");
    CHECK_EQ(test.program, std::string("python3"));
    CHECK_TRUE(has(test.arguments, "-m"));
    CHECK_TRUE(has(test.arguments, "pytest"));
    CHECK_TRUE(valueAfter(test.arguments, "-k") != nullptr &&
               *valueAfter(test.arguments, "-k") == "TestX");

    const Command debug = debugLaunch("", "debugpy", "", "app.py");
    CHECK_EQ(debug.program, std::string("python3"));
    CHECK_TRUE(has(debug.arguments, "debugpy"));
    CHECK_TRUE(has(debug.arguments, "--wait-for-client"));
    CHECK_TRUE(has(debug.arguments, "app.py"));

    const std::vector<std::string> lsp = lspArguments();
    CHECK_EQ(lsp.size(), static_cast<std::size_t>(1));
    CHECK_EQ(lsp[0], std::string("--stdio"));

    const std::vector<std::string> ruff = formatArguments("a.py", true, "ruff");
    CHECK_EQ(ruff[0], std::string("format"));
    CHECK_TRUE(has(ruff, "--check"));
    const std::vector<std::string> black = formatArguments("a.py", true, "black");
    CHECK_TRUE(has(black, "--check"));
    CHECK_FALSE(has(black, "format"));
}

LIGHTC_TEST(java_spec_project_and_commands) {
    using namespace lightcpp::java;
    const std::string dir = makeSpecDir("java", {{"pom.xml", "<project/>\n"},
                                                 {"build.gradle", "task build\n"},
                                                 {"gradlew", "#!/bin/sh\n"}});
    const ProjectInfo info = detectProject(dir);
    CHECK_TRUE(info.isJavaProject);
    CHECK_TRUE(info.isMaven);
    CHECK_TRUE(info.isGradle);
    CHECK_EQ(info.buildTool, std::string("maven"));
    CHECK_EQ(info.manifest, fs::join(dir, "pom.xml"));

    const Command compile = planAction("compile", dir, "javac", "", "", "17", "-Xlint", "A.java",
                                       "out", false);
    CHECK_EQ(compile.program, std::string("javac"));
    CHECK_TRUE(has(compile.arguments, "--release"));
    CHECK_TRUE(has(compile.arguments, "17"));
    CHECK_TRUE(valueAfter(compile.arguments, "-d") != nullptr &&
               *valueAfter(compile.arguments, "-d") == "out");
    CHECK_TRUE(has(compile.arguments, "A.java"));
    CHECK_TRUE(has(compile.arguments, "-Xlint"));

    const Command test = planAction("test", dir, "maven", "", "DemoTest", "", "", "", "", false);
    CHECK_EQ(test.program, std::string("mvn"));
    CHECK_TRUE(has(test.arguments, "test"));
    CHECK_TRUE(has(test.arguments, "-Dtest=DemoTest"));

    const Command gradle = planAction("package", dir, "gradle", "", "", "", "", "", "", false);
    CHECK_TRUE(has(gradle.arguments, "assemble"));
#if defined(_WIN32)
    CHECK_EQ(gradle.program, std::string("gradlew.bat"));
#else
    CHECK_EQ(gradle.program, std::string("./gradlew"));
#endif

    const std::vector<std::string> format = formatArguments("A.java", true);
    CHECK_TRUE(has(format, "--dry-run"));
    CHECK_TRUE(has(format, "--set-exit-if-changed"));

    const Command attach = debugAttach("", "", 5005);
    CHECK_EQ(attach.program, std::string("jdb"));
    CHECK_TRUE(has(attach.arguments, "localhost:5005"));
    const Command launch = debugLaunch("java", "classes", "Main", 5005);
    CHECK_TRUE(has(launch.arguments, "Main"));
    CHECK_TRUE(valueAfter(launch.arguments, "-cp") != nullptr);
    CHECK_TRUE(lspArguments().empty());
}

LIGHTC_TEST(asm_spec_architectures_and_commands) {
    using namespace lightcpp::assembly;

    // 架构别名归一与目标三元组解析。
    CHECK_EQ(architectureName(architectureFromName("AMD64")), std::string("x86_64"));
    CHECK_EQ(architectureName(architectureFromName("aarch64")), std::string("arm64"));
    CHECK_EQ(architectureName(architectureFromName("armv7-a")), std::string("arm"));
    CHECK_EQ(architectureName(architectureFromName("i686")), std::string("x86"));
    CHECK_EQ(architectureName(architectureFromName("mips")), std::string("unknown"));
    CHECK_TRUE(architectureFromTriple("x86_64-w64-mingw32") == Architecture::x86_64);
    CHECK_TRUE(architectureFromTriple("aarch64-linux-gnu") == Architecture::arm64);
    CHECK_TRUE(architectureFromTriple("mips-linux-gnu") == Architecture::unknown);
    CHECK_TRUE(isSupported(Architecture::x86));
    CHECK_TRUE(isSupported(Architecture::arm));
    CHECK_FALSE(isSupported(Architecture::unknown));
    const Architecture host = hostArchitecture();
    CHECK_TRUE(host == Architecture::unknown || isSupported(host));

    // 项目识别：.asm 优先，同时记录 .s / .S。
    const std::string dir = makeSpecDir("asm", {{"boot.asm", "mov eax, 1\n"},
                                                {"crt0.s", "nop\n"}});
    const ProjectInfo info = detectProject(dir);
    CHECK_TRUE(info.isAsmProject);
    CHECK_TRUE(info.hasMasmSources);
    CHECK_TRUE(info.hasGnuSources);
    CHECK_EQ(info.file, fs::join(dir, "boot.asm"));
    CHECK_TRUE(isMasmFile("boot.asm"));
    CHECK_FALSE(isMasmFile("crt0.s"));
    CHECK_EQ(objectFile(fs::join("src", "boot.s"), false), fs::join("src", "boot.o"));
    CHECK_EQ(objectFile("boot.asm", true), std::string("boot.obj"));

    // GNU 驱动：-c + -o；32 位额外加 -m32。
    const AssemblePlan gcc = planCompile("gcc", Architecture::x86_64, "boot.s", "", "");
    CHECK_TRUE(gcc.supported);
    CHECK_TRUE(gcc.reason.empty());
    CHECK_EQ(gcc.command.program, std::string("gcc"));
    CHECK_TRUE(has(gcc.command.arguments, "-c"));
    const std::string* gccOutput = valueAfter(gcc.command.arguments, "-o");
    CHECK_TRUE(gccOutput != nullptr && *gccOutput == "boot.o");
    CHECK_FALSE(has(gcc.command.arguments, "-m32"));

    const AssemblePlan gcc32 =
        planCompile("gcc", Architecture::x86, "boot.s", "out/boot.o", "");
    CHECK_TRUE(has(gcc32.command.arguments, "-m32"));
    const std::string* gcc32Output = valueAfter(gcc32.command.arguments, "-o");
    CHECK_TRUE(gcc32Output != nullptr && *gcc32Output == "out/boot.o");

    // MSVC：x86_64 -> ml64，Arm -> armasm64，目标文件扩展名为 .obj。
    const AssemblePlan msvc = planCompile("msvc", Architecture::x86_64, "boot.asm", "", "");
    CHECK_EQ(msvc.command.program, std::string("ml64"));
    CHECK_TRUE(has(msvc.command.arguments, "/c"));
    CHECK_TRUE(has(msvc.command.arguments, "/Foboot.obj"));
    const AssemblePlan armMsvc = planCompile("msvc", Architecture::arm64, "boot.asm", "", "");
    CHECK_EQ(armMsvc.command.program, std::string("armasm64"));
    const std::string* armOutput = valueAfter(armMsvc.command.arguments, "-o");
    CHECK_TRUE(armOutput != nullptr && *armOutput == "boot.obj");

    // NASM 只支持 x86 系；额外参数追加在末尾。
    const AssemblePlan nasm = planCompile("nasm", Architecture::x86_64, "boot.asm", "", "-g");
    CHECK_EQ(nasm.command.program, std::string("nasm"));
    CHECK_TRUE(has(nasm.command.arguments, "elf64"));
    CHECK_EQ(nasm.command.arguments.back(), std::string("-g"));
    CHECK_FALSE(planCompile("nasm", Architecture::arm, "boot.s", "", "").supported);

    // 非 x86 / Arm 架构必须拒绝，并给出原因。
    const AssemblePlan unsupported = planCompile("gcc", Architecture::unknown, "boot.s", "", "");
    CHECK_FALSE(unsupported.supported);
    CHECK_FALSE(unsupported.reason.empty());
    CHECK_TRUE(unsupported.command.program.empty());
}

LIGHTC_TEST(css_spec_project_and_commands) {
    using namespace lightcpp::css;
    const std::string dir = makeSpecDir("css", {{"src/style.scss", "a { color: red; }\n"}});
    const ProjectInfo info = detectProject(dir);
    CHECK_TRUE(info.isCssProject);
    CHECK_TRUE(info.hasScss);
    CHECK_EQ(info.entry, fs::join(dir, "src/style.scss"));

    const Command sass = planAction("compile", dir, "a.scss", "dist/a.css", false, "");
    CHECK_EQ(sass.program, std::string("sass"));
    CHECK_EQ(sass.arguments[0], std::string("a.scss"));
    CHECK_EQ(sass.arguments[1], std::string("dist/a.css"));

    const Command less = planAction("compile", dir, "a.less", "dist/a.css", true, "--x");
    CHECK_EQ(less.program, std::string("lessc"));
    CHECK_TRUE(has(less.arguments, "--source-map"));
    CHECK_TRUE(has(less.arguments, "--x"));

    const Command postcss = planAction("compile", dir, "a.css", "out.css", false, "");
    CHECK_EQ(postcss.program, std::string("postcss"));
    CHECK_TRUE(has(postcss.arguments, "--output"));

    const Command lint = planAction("lint", dir, "", "", false, "");
    CHECK_EQ(lint.program, std::string("stylelint"));

    const Command watch = planAction("watch", dir, "a.scss", "o.css", false, "");
    CHECK_EQ(watch.program, std::string("sass"));
    CHECK_TRUE(has(watch.arguments, "--watch"));

    const std::vector<std::string> lsp = lspArguments();
    CHECK_EQ(lsp[0], std::string("--stdio"));
    const std::vector<std::string> format = formatArguments("a.css", true);
    CHECK_EQ(format[0], std::string("--check"));
    CHECK_EQ(lintArguments("").size(), static_cast<std::size_t>(1));
}

LIGHTC_TEST(html_spec_project_and_commands) {
    using namespace lightcpp::html;
    const std::string dir = makeSpecDir("html", {{"index.html", "<html></html>\n"}});
    const ProjectInfo info = detectProject(dir);
    CHECK_TRUE(info.isHtmlProject);
    CHECK_EQ(info.entry, fs::join(dir, "index.html"));

    const Command preview = planAction("preview", dir, "", 8080, "--no-open");
    CHECK_EQ(preview.program, std::string("npx"));
    CHECK_EQ(preview.arguments[0], std::string("serve"));
    CHECK_TRUE(has(preview.arguments, "8080"));
    CHECK_TRUE(has(preview.arguments, "--no-open"));

    const Command validate = planAction("validate", dir, "", 0, "");
    CHECK_EQ(validate.program, std::string("html-validate"));
    // No explicit entry: validation falls back to the project directory.
    CHECK_TRUE(has(validate.arguments, dir));
    const Command validateEntry = planAction("validate", dir, "index.html", 0, "");
    CHECK_TRUE(has(validateEntry.arguments, "index.html"));

    const Command format = planAction("format", dir, "a.html", 0, "");
    CHECK_EQ(format.program, std::string("prettier"));
    CHECK_TRUE(has(format.arguments, "--write"));

    const std::vector<std::string> lsp = lspArguments();
    CHECK_EQ(lsp[0], std::string("--stdio"));
    const std::vector<std::string> validateArgs = validateArguments("");
    CHECK_EQ(validateArgs.size(), static_cast<std::size_t>(1));
    CHECK_EQ(validateArgs[0], std::string("."));
}

LIGHTC_TEST(javascript_spec_project_and_commands) {
    using namespace lightcpp::javascript;
    const std::string dir = makeSpecDir("js", {{"package.json", "{}\n"},
                                               {"pnpm-lock.yaml", "lockfileVersion: 9\n"}});
    const ProjectInfo info = detectProject(dir);
    CHECK_TRUE(info.isNodeProject);
    CHECK_EQ(info.packageManager, std::string("pnpm"));
    CHECK_EQ(info.lockfile, fs::join(dir, "pnpm-lock.yaml"));

    const Command build = planAction("build", dir, "pnpm", "compile", "--mode test");
    CHECK_EQ(build.program, std::string("pnpm"));
    CHECK_EQ(build.arguments[0], std::string("run"));
    CHECK_EQ(build.arguments[1], std::string("compile"));
    CHECK_TRUE(has(build.arguments, "--mode"));

    const Command lint = planAction("lint", dir, "npm", "", "");
    CHECK_EQ(lint.program, std::string("npx"));
    CHECK_TRUE(has(lint.arguments, "eslint"));

    const Command run = planAction("run", dir, "npm", "server.js", "");
    CHECK_EQ(run.program, std::string("node"));
    CHECK_EQ(run.arguments[0], std::string("server.js"));

    CHECK_EQ(packageManagerProgram("yarn"), std::string("yarn"));
    CHECK_EQ(packageManagerProgram("bun"), std::string("bun"));
    CHECK_EQ(packageManagerProgram("unknown"), std::string("npm"));

    const std::vector<std::string> lsp = lspArguments();
    CHECK_EQ(lsp[0], std::string("--stdio"));
    const std::vector<std::string> format = formatArguments("a.js", true, "eslint");
    CHECK_TRUE(has(format, "--fix"));
    const std::vector<std::string> test = testArguments("vitest", "suite", true, false);
    CHECK_EQ(test[0], std::string("run"));
    CHECK_TRUE(has(test, "--coverage"));
    const Command debug = debugLaunch("", "server.js", 9229);
    CHECK_EQ(debug.program, std::string("node"));
    CHECK_TRUE(has(debug.arguments, "9229"));
}

LIGHTC_TEST(typescript_spec_project_and_commands) {
    using namespace lightcpp::typescript;
    const std::string dir = makeSpecDir("ts", {{"package.json", "{}\n"},
                                               {"tsconfig.json", "{}\n"}});
    const ProjectInfo info = detectProject(dir);
    CHECK_TRUE(info.isTypeScriptProject);
    CHECK_TRUE(info.hasTsconfig);
    CHECK_EQ(info.tsconfig, fs::join(dir, "tsconfig.json"));

    const Command typecheck = planAction("typecheck", dir, "tsconfig.json", "npm", "", false,
                                         "--strict");
    CHECK_EQ(typecheck.program, std::string("tsc"));
    CHECK_EQ(typecheck.arguments[0], std::string("-p"));
    CHECK_EQ(typecheck.arguments[1], std::string("tsconfig.json"));
    CHECK_TRUE(has(typecheck.arguments, "--noEmit"));
    CHECK_TRUE(has(typecheck.arguments, "--strict"));

    const Command build = planAction("build", dir, "", "npm", "", true, "");
    CHECK_EQ(build.program, std::string("tsc"));
    CHECK_TRUE(has(build.arguments, "--noEmit"));

    const Command swc = planAction("swc", dir, "", "npm", "", false, "");
    CHECK_EQ(swc.program, std::string("swc"));
    CHECK_TRUE(has(swc.arguments, "--source-maps"));

    const std::vector<std::string> tsc = tscArguments("", false, true, "--strict");
    CHECK_TRUE(has(tsc, "--watch"));
    CHECK_TRUE(has(tsc, "--strict"));
    const std::vector<std::string> lsp = lspArguments();
    CHECK_EQ(lsp[0], std::string("--stdio"));
    const Command debug = debugLaunch("", "server.js", 9229);
    CHECK_EQ(debug.program, std::string("node"));
}

LIGHTC_TEST(json_spec_project_and_commands) {
    using namespace lightcpp::json;
    const std::string dir = makeSpecDir("json", {{"settings.jsonc", "{}\n"}});
    const ProjectInfo info = detectProject(dir);
    CHECK_TRUE(info.isJsonProject);
    CHECK_TRUE(info.hasJsonc);
    CHECK_FALSE(info.hasJson);
    CHECK_EQ(info.file, fs::join(dir, "settings.jsonc"));

    const Command syntax = planAction("validate", "a.json", "", "", "");
    CHECK_EQ(syntax.program, std::string("jq"));

    const Command schema = planAction("validate", "a.json", "schema.json", "", "");
    CHECK_EQ(schema.program, std::string("ajv"));
    CHECK_TRUE(has(schema.arguments, "schema.json"));
    CHECK_TRUE(has(schema.arguments, "a.json"));

    const Command query = planAction("query", "a.json", "", ".name", "");
    CHECK_EQ(query.program, std::string("jq"));
    CHECK_TRUE(has(query.arguments, ".name"));

    const Command convert = planAction("convert", "a.json", "", "", "");
    CHECK_EQ(convert.program, std::string("jq"));
    CHECK_TRUE(has(convert.arguments, "-c"));

    const Command jsonl = planAction("format", "a.jsonl", "", "", "");
    CHECK_EQ(jsonl.program, std::string("jq"));

    const std::vector<std::string> format = formatArguments("a.json", false);
    CHECK_EQ(format[0], std::string("--write"));
    const std::vector<std::string> formatJsonl = formatArguments("a.jsonl", true);
    CHECK_EQ(formatJsonl[0], std::string("-c"));
    const std::vector<std::string> lsp = lspArguments();
    CHECK_EQ(lsp[0], std::string("--stdio"));
}

LIGHTC_TEST(yaml_spec_project_and_commands) {
    using namespace lightcpp::yaml;
    const std::string dir = makeSpecDir("yaml", {{"ci.yml", "key: value\n"}});
    const ProjectInfo info = detectProject(dir);
    CHECK_TRUE(info.isYamlProject);
    CHECK_EQ(info.file, fs::join(dir, "ci.yml"));

    const Command lint = planAction("lint", "ci.yml", "", "");
    CHECK_EQ(lint.program, std::string("yamllint"));
    CHECK_TRUE(has(lint.arguments, "ci.yml"));

    const Command query = planAction("query", "ci.yml", ".key", "");
    CHECK_EQ(query.program, std::string("yq"));
    CHECK_TRUE(has(query.arguments, ".key"));

    const Command convert = planAction("convert", "ci.yml", "", "");
    CHECK_EQ(convert.program, std::string("yq"));
    CHECK_TRUE(has(convert.arguments, "-o=json"));
    CHECK_TRUE(has(convert.arguments, "ci.yml"));

    const Command format = planAction("format", "ci.yml", "", "--tab");
    CHECK_EQ(format.program, std::string("prettier"));
    CHECK_TRUE(has(format.arguments, "--write"));
    CHECK_TRUE(has(format.arguments, "--tab"));

    const std::vector<std::string> fmt = formatArguments("ci.yml", true);
    CHECK_EQ(fmt[0], std::string("--check"));
    const std::vector<std::string> lsp = lspArguments();
    CHECK_EQ(lsp[0], std::string("--stdio"));
}

LIGHTC_TEST(ini_spec_project_and_content) {
    using namespace lightcpp::ini;
    const std::string dir = makeSpecDir("ini", {{".editorconfig", "root = true\n"},
                                                {"settings.ini", "[a]\nk=1\n"}});
    const ProjectInfo info = detectProject(dir);
    CHECK_TRUE(info.isIniProject);
    CHECK_TRUE(info.isEditorConfig);
    CHECK_EQ(info.file, fs::join(dir, ".editorconfig"));

    CHECK_TRUE(lspArguments().empty());

    FormatOptions options;
    const std::string formatted = formatContent("key=value  \n", options);
    CHECK_EQ(formatted, std::string("key = value\n"));

    const std::vector<std::string> ok = validateContent("[a]\nk=1\nj:2\n");
    CHECK_TRUE(ok.empty());

    const std::vector<std::string> duplicate = validateContent("[a]\nk=1\nk=2\n");
    CHECK_EQ(duplicate.size(), static_cast<std::size_t>(1));

    const std::vector<std::string> brokenHeader = validateContent("[oops\n");
    CHECK_EQ(brokenHeader.size(), static_cast<std::size_t>(1));

    const std::vector<std::string> missingSeparator = validateContent("justwords\n");
    CHECK_EQ(missingSeparator.size(), static_cast<std::size_t>(1));
}
