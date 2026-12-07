#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""LightCpp 插件生态管理工具（lightcpp-pm）。

把仓库里的插件清单（plugins/*/plugin.json）与功能目录（catalog/features.json）
当成单一事实源，提供校验、依赖解析、安装顺序、依赖图与文档生成能力。

用法::

    python tools/lightcpp_pm.py validate
    python tools/lightcpp_pm.py resolve cpp-extension-pack
    python tools/lightcpp_pm.py graph --format mermaid
    python tools/lightcpp_pm.py matrix
    python tools/lightcpp_pm.py coverage
    python tools/lightcpp_pm.py engines
    python tools/lightcpp_pm.py info clang-core
    python tools/lightcpp_pm.py docs [--check]
"""
from __future__ import annotations

import argparse
import json
import re
import sys
import unicodedata
from collections import OrderedDict, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

LAYERS = ["core", "language", "build-framework", "build-system",
          "debugger", "tooling", "pack"]
LAYER_LABELS = {
    "core": "核心基础层",
    "language": "语言服务器与语言支持",
    "build-framework": "项目与构建系统核心框架",
    "build-system": "具体项目 / 构建系统支持",
    "debugger": "调试器",
    "tooling": "工具与集成",
    "pack": "扩展包",
}
KINDS = ["plugin", "pack"]
PLATFORMS = ["linux", "darwin", "win32"]
REQUIRED_FIELDS = ["id", "name", "nameZh", "version", "publisher", "kind", "layer", "description"]
OPTIONAL_FIELDS = ["platforms", "engines", "dependencies", "recommends", "capabilitySets",
                   "activation", "contributes", "tags", "hostProvided"]
# contributes 下各键的期望形状，用于类型规整
CONTRIBUTE_SHAPES = {
    "commands": "list", "languages": "list", "fileAssociations": "list",
    "buildSystems": "list", "debuggers": "list", "toolchain": "list",
    "compilers": "list", "settings": "list", "knownIssues": "list",
    "packageManager": "object", "testFramework": "object", "buildTaskEngine": "object",
    "debugSupport": "object", "scm": "object", "lsp": "object",
    "toolchainProviders": "list",
    # Language-support contributions (cpp-base / clang-core split).
    "syntaxHighlighters": "list", "formatters": "list", "diagnosticsParsers": "list",
    "projectBackends": "list", "languageServers": "list",
}
# GUI 贡献点（contributes.commands / contributes.settings）的形状约束。
# 与 schemas/plugin.schema.json 的 definitions 保持一致。
GUI_COMMAND_ID_RE = re.compile(r"^[A-Za-z][A-Za-z0-9_.-]*$")
GUI_SETTING_KEY_RE = re.compile(r"^[a-z][a-z0-9]*(\.[A-Za-z0-9_-]+)+$")
GUI_SETTING_TYPES = ["boolean", "string", "number", "integer", "enum",
                     "path", "object", "array"]
# 宿主统一调度的贡献点：通用注册插件（core/plugins/RegistrationPlugin.cpp）
# 只把这些 id 登记进注册表，真正的行为由 IDE 宿主实现。声明了其中任意一项
# 的清单才能标记 hostProvided。
HOST_SCHEDULED_CONTRIBUTES = {
    "buildSystems", "debuggers", "lsp", "languageServers",
    "testFramework", "packageManager", "languages",
}
# hostProvided 插件允许同时携带的元数据型贡献点（由宿主生成界面，不需要
# 独立实现逻辑）。除此之外的贡献点都意味着插件要自己写代码。
HOST_ALLOWED_EXTRA = {"commands", "settings", "fileAssociations"}
# core/plugins/RegistrationPlugins/CMakeLists.txt 中的通用注册入口：
#   lightcpp_registration_plugin(<target> <output> <plugin_id> <type> <id>)
REGISTRATION_CALL_RE = re.compile(
    r"lightcpp_registration_plugin\(\s*[^\s)]+\s+[^\s)]+\s+([\w.-]+)\s+")
# 每层允许的成员；None 表示不限制。防止插件改个字段就冒充核心层。
LAYER_MEMBERS = {
    "core": {"cpp-base"},
    "build-framework": {"build-core"},
}
ID_RE = re.compile(r"^[a-z0-9][a-z0-9-]*$")
VERSION_RE = re.compile(r"^\d+\.\d+\.\d+$")


# --------------------------------------------------------------- 文本工具
def dwidth(text: str) -> int:
    """按终端显示宽度计算字符串宽度（CJK 记 2）。"""
    return sum(2 if unicodedata.east_asian_width(ch) in "WF" else 1 for ch in str(text))


def pad(text: str, width: int) -> str:
    text = str(text)
    return text + " " * max(0, width - dwidth(text))


def escape_cell(text) -> str:
    """Markdown 表格单元转义：| 会拆列，换行会断开表格。"""
    return str(text).replace("|", "\\|").replace("\n", " ")


def render_table(headers, rows) -> str:
    headers = [escape_cell(h) for h in headers]
    rows = [[escape_cell(c) for c in row] for row in rows]
    widths = [max(dwidth(h), 3) for h in headers]
    for row in rows:
        for i, cell in enumerate(row):
            widths[i] = max(widths[i], dwidth(cell))
    def line(cells):
        return "| " + " | ".join(pad(c, widths[i]) for i, c in enumerate(cells)) + " |"
    out = [line(headers), "|" + "|".join("-" * (w + 2) for w in widths) + "|"]
    out += [line(r) for r in rows]
    return "\n".join(out)


def render_long_table(headers, rows) -> str:
    """宽表用：先整体转义，再交给 render_table 排版。"""
    return render_table(headers, rows)


# --------------------------------------------------------------- 数据加载
class Normalized:
    """规整结果：data 为可安全消费的字典，bad 为类型错误说明。"""

    __slots__ = ("data", "bad")

    def __init__(self, data: dict, bad: list[str]):
        self.data = data
        self.bad = bad


def normalize_plugin(raw: dict) -> Normalized:
    """把插件清单规整成稳定形状。

    校验器本身不能因为"清单写错"而崩溃——那正是它要报告的情况。
    所有"应为对象/数组/字符串"的字段在这里统一纠正，并把原始类型错误记录下来，
    由 validate 转成 E001 输出。
    """
    data = dict(raw)
    bad: list[str] = []

    for key in ("dependencies", "recommends"):
        value = data.get(key)
        if value is None:
            continue
        if not isinstance(value, dict):
            bad.append(f"{key} 必须是对象，实际是 {type(value).__name__}")
            data[key] = {}
            continue
        cleaned = {}
        for dep, spec in value.items():
            if key == "dependencies":
                if not isinstance(spec, str):
                    bad.append(f"{key}.{dep} 的版本约束必须是字符串")
                    spec = "*"
            elif not isinstance(spec, dict):
                bad.append(f"{key}.{dep} 必须是对象")
                spec = {"version": "*"}
            cleaned[dep] = spec
        data[key] = cleaned

    for key in ("capabilitySets", "activation", "platforms", "tags"):
        value = data.get(key)
        if value is None:
            continue
        if isinstance(value, str):
            bad.append(f"{key} 必须是数组，实际是字符串（是否少写了方括号？）")
            data[key] = [value]
        elif not isinstance(value, list):
            bad.append(f"{key} 必须是数组，实际是 {type(value).__name__}")
            data[key] = []

    for key in ("id", "name", "nameZh", "version", "publisher", "kind", "layer", "description"):
        if key in data and not isinstance(data[key], str):
            bad.append(f"{key} 必须是字符串，实际是 {type(data[key]).__name__}")
            data[key] = str(data[key])

    if "hostProvided" in data and not isinstance(data["hostProvided"], bool):
        bad.append(f"hostProvided 必须是布尔值，实际是 {type(data['hostProvided']).__name__}")
        data["hostProvided"] = bool(data["hostProvided"])

    contributes = data.get("contributes")
    if contributes is not None and not isinstance(contributes, dict):
        bad.append("contributes 必须是对象")
        data["contributes"] = {}
    elif isinstance(contributes, dict):
        fixed = dict(contributes)
        for key, shape in CONTRIBUTE_SHAPES.items():
            if key not in fixed:
                continue
            value = fixed[key]
            if shape == "list" and isinstance(value, str):
                bad.append(f"contributes.{key} 必须是数组，实际是字符串（是否少写了方括号？）")
                fixed[key] = [value]
            elif shape == "list" and not isinstance(value, list):
                bad.append(f"contributes.{key} 必须是数组")
                fixed[key] = []
            elif shape == "object" and not isinstance(value, dict):
                bad.append(f"contributes.{key} 必须是对象")
                fixed[key] = {}
        data["contributes"] = fixed

    return Normalized(data, bad)


class Repo:
    def __init__(self, root: Path = ROOT):
        self.root = Path(root)
        self.plugins: dict[str, dict] = {}
        self.catalog: dict = {}
        self.invariants: list[dict] = []
        self.load_errors: list[str] = []
        self.type_errors: dict[str, list[str]] = {}
        self.registration_ids: set[str] = set()
        self._load()

    def _load(self):
        for path in sorted((self.root / "plugins").glob("*/plugin.json")):
            rel = path.relative_to(self.root)
            try:
                data = json.loads(path.read_text(encoding="utf-8"))
            except json.JSONDecodeError as exc:
                self.load_errors.append(f"{rel}: JSON 解析失败 {exc}")
                continue
            except OSError as exc:
                self.load_errors.append(f"{rel}: 无法读取 {exc}")
                continue
            if not isinstance(data, dict):
                self.load_errors.append(f"{rel}: 顶层必须是 JSON 对象")
                continue
            n = normalize_plugin(data)
            # 用副本拼接，避免 extend 自引用（列表在迭代中被追加 -> 无限增长直到 OOM）
            issues = [f"{rel}: {m}" for m in n.bad]
            self.type_errors[path.parent.name] = issues
            plugin = n.data
            plugin["_dir"] = path.parent.name
            plugin["_path"] = path
            pid = plugin.get("id") if isinstance(plugin.get("id"), str) else path.parent.name
            if pid in self.plugins:
                self.load_errors.append(
                    f"{rel}: 与 plugins/{self.plugins[pid]['_dir']} 重复声明了同一个 id {pid}")
                continue
            self.plugins[pid] = plugin
        self.catalog = self._load_catalog(self.root / "catalog" / "features.json")
        inv_path = self.root / "catalog" / "invariants.json"
        raw_inv = json.loads(inv_path.read_text(encoding="utf-8"))
        rules = raw_inv.get("rules", []) if isinstance(raw_inv, dict) else []
        self.invariants = [r for r in rules if isinstance(r, dict)]
        self.registration_ids = self._load_registration_ids()

    def _load_registration_ids(self) -> set[str]:
        """通用注册插件（共享 RegistrationPlugin.cpp 入口）的清单 id。

        清单里的 hostProvided 必须与这里对应：这些插件没有独立实现代码，
        行为由宿主按注册的 id 调度。仓库不含 core/plugins（例如只装清单的
        发布包）时返回空集，对应的一致性校验自动跳过。
        """
        path = (self.root / "core" / "plugins" / "RegistrationPlugins"
                / "CMakeLists.txt")
        try:
            text = path.read_text(encoding="utf-8")
        except OSError:
            return set()
        return {m.group(1) for m in REGISTRATION_CALL_RE.finditer(text)}

    def _load_catalog(self, path: Path) -> dict:
        """容错加载：结构不对时退化成空目录并记录错误，避免整个 CLI 崩掉。"""
        try:
            raw = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError) as exc:
            self.load_errors.append(f"{path.name}: 无法解析 {exc}")
            return {"domains": [], "sets": []}
        catalog = raw if isinstance(raw, dict) else {}
        domains = [d for d in catalog.get("domains", []) if isinstance(d, dict) and "id" in d]
        sets = [s for s in catalog.get("sets", []) if isinstance(s, dict) and "id" in s]
        for s in sets:
            feats = [f for f in s.get("features", []) if isinstance(f, dict) and "id" in f]
            if len(feats) != len(s.get("features", [])):
                self.load_errors.append(f"功能集 {s['id']}: 存在缺少 id 的功能条目")
            s["features"] = feats
            if not isinstance(s.get("plugins", []), list):
                self.load_errors.append(f"功能集 {s['id']}: plugins 必须是数组")
                s["plugins"] = []
            for f in feats:
                for key in ("plugins", "except"):
                    if key in f and not isinstance(f[key], list):
                        self.load_errors.append(f"功能 {f['id']}: {key} 必须是数组")
                        f.pop(key)
        return {"domains": domains, "sets": sets}

    # -- 查询 ---------------------------------------------------------
    def by_layer(self, layer: str) -> list[dict]:
        return [p for p in self.plugins.values() if p.get("layer") == layer]

    def sets(self) -> dict[str, dict]:
        return {s["id"]: s for s in self.catalog["sets"]}

    def features(self):
        for s in self.catalog["sets"]:
            for f in s["features"]:
                yield s, f

    def feature_owners(self, s: dict, f: dict) -> list[str]:
        owners = list(f.get("plugins", s.get("plugins", [])))
        blocked = set(f.get("except", []))
        return [p for p in owners if p not in blocked]


# --------------------------------------------------------------- 版本
def parse_version(text: str) -> tuple[int, int, int]:
    if not VERSION_RE.match(text or ""):
        raise ValueError(f"非法版本号: {text!r}")
    parts = tuple(int(x) for x in text.split("."))
    if any(p > 65535 for p in parts):
        raise ValueError(f"版本号段超出范围 (0-65535): {text!r}")
    return parts  # type: ignore[return-value]


def satisfies(version: str, constraint: str) -> bool:
    """支持 *、x.y.z、^x.y.z、~x.y.z、>=x.y.z。"""
    constraint = (constraint or "*").strip()
    if constraint in ("*", "", "latest"):
        return True
    ver = parse_version(version)
    if constraint.startswith("^"):
        base = parse_version(constraint[1:])
        if base[0] > 0:
            return ver >= base and ver[0] == base[0]
        if base[1] > 0:
            return ver >= base and ver[:2] == base[:2]
        return ver == base
    if constraint.startswith("~"):
        base = parse_version(constraint[1:])
        return ver >= base and ver[:2] == base[:2]
    if constraint.startswith(">="):
        return ver >= parse_version(constraint[2:])
    return ver == parse_version(constraint)


# --------------------------------------------------------------- 校验
def validate(repo: Repo, strict: bool = False) -> list[tuple[str, str, str]]:
    """返回 [(level, code, message)]，level 为 error / warning。"""
    problems: list[tuple[str, str, str]] = [("error", "LOAD", m) for m in repo.load_errors]
    err = lambda code, msg: problems.append(("error", code, msg))
    warn = lambda code, msg: problems.append(("warning", code, msg))

    catalog_sets = repo.sets()
    # 设置键按契约是全局唯一的；这里跨插件登记，避免两个插件各自"合法"
    # 却争抢同一个键。
    setting_owners: dict[str, str] = {}

    for pid, p in repo.plugins.items():
        where = p["_dir"]
        for field in REQUIRED_FIELDS:
            if not p.get(field):
                err("E001", f"{where}: 缺少必填字段 {field}")
        for msg in repo.type_errors.get(where, []):
            err("E001", f"{where}: 字段类型错误 —— {msg}")
        known = set(REQUIRED_FIELDS) | set(OPTIONAL_FIELDS) | {"$schema"}
        for key in p:
            if key not in known and not key.startswith("_"):
                err("E026", f"{where}: 未知字段 {key}（拼写错误？）")
        if p.get("description") and len(p["description"]) < 8:
            err("E027", f"{where}: description 至少 8 个字符")
        if p.get("id") != where:
            err("E002", f"{where}: id ({p.get('id')}) 与目录名不一致")
        if p.get("id") and not ID_RE.match(p["id"]):
            err("E003", f"{where}: id 必须匹配 {ID_RE.pattern}")
        if p.get("kind") not in KINDS:
            err("E004", f"{where}: kind 必须是 {KINDS} 之一")
        if p.get("layer") not in LAYERS:
            err("E005", f"{where}: layer 必须是 {LAYERS} 之一")
        if p.get("kind") == "pack" and p.get("layer") != "pack":
            err("E006", f"{where}: 扩展包的 layer 必须为 pack")
        if p.get("kind") == "plugin" and p.get("layer") == "pack":
            err("E007", f"{where}: 非扩展包不能使用 pack 层级")
        allowed = LAYER_MEMBERS.get(p.get("layer"))
        if allowed is not None and p.get("id") not in allowed:
            err("E028", f"{where}: {p.get('layer')} 层只允许 {sorted(allowed)}")
        if p.get("version") and not VERSION_RE.match(p["version"]):
            err("E008", f"{where}: version 需为 x.y.z")
        for plat in p.get("platforms", []):
            if plat not in PLATFORMS:
                err("E009", f"{where}: 未知平台 {plat}")

        # GUI 贡献点：命令 id 与设置键都必须在插件内唯一，设置类型必须
        # 是宿主认识的编辑器类型。这里校验的是数据契约，界面由宿主生成。
        contributes = p.get("contributes") or {}
        if isinstance(contributes, dict):
            command_ids: set[str] = set()
            for index, command in enumerate(contributes.get("commands") or []):
                if not isinstance(command, dict):
                    err("E033", f"{where}: commands[{index}] 必须是对象")
                    continue
                cid = command.get("id")
                title = command.get("title")
                if not isinstance(cid, str) or not GUI_COMMAND_ID_RE.match(cid):
                    err("E033", f"{where}: commands[{index}].id 非法（{cid!r}）")
                elif cid in command_ids:
                    err("E034", f"{where}: 命令 id 重复: {cid}")
                else:
                    command_ids.add(cid)
                if not isinstance(title, str) or not title.strip():
                    err("E033", f"{where}: commands[{index}] 缺少 title")
            setting_keys: set[str] = set()
            for index, setting in enumerate(contributes.get("settings") or []):
                if not isinstance(setting, dict):
                    err("E035", f"{where}: settings[{index}] 必须是对象")
                    continue
                key = setting.get("key")
                if not isinstance(key, str) or not GUI_SETTING_KEY_RE.match(key):
                    err("E035", f"{where}: settings[{index}].key 非法（{key!r}）")
                elif key in setting_keys:
                    err("E036", f"{where}: 设置键重复: {key}")
                else:
                    setting_keys.add(key)
                    owner = setting_owners.get(key)
                    if owner is not None:
                        err("E038", f"{where}: 设置键 {key} 已被 {owner} 声明（全局唯一）")
                    else:
                        setting_owners[key] = where
                kind = setting.get("type")
                if kind not in GUI_SETTING_TYPES:
                    err("E037", f"{where}: 设置 {key!r} 的 type 非法（{kind!r}）")
                elif kind == "enum" and not isinstance(
                        setting.get("enum") or setting.get("options"), list):
                    err("E037", f"{where}: enum 设置 {key!r} 需要 enum 或 options 数组")

            # hostProvided 表示运行时行为由宿主统一调度，插件侧只做注册。
            # 因此它必须真的声明一个宿主调度贡献点，并且不能声明需要独立
            # 实现代码的扩展点（否则标记就是在掩盖缺失的实现库）。
            if p.get("hostProvided") is True:
                declared = set(contributes)
                if not declared & HOST_SCHEDULED_CONTRIBUTES:
                    err("E039", f"{where}: hostProvided 需要至少一个宿主调度贡献点 "
                                f"（{', '.join(sorted(HOST_SCHEDULED_CONTRIBUTES))}）")
                unexpected = declared - HOST_SCHEDULED_CONTRIBUTES - HOST_ALLOWED_EXTRA
                if unexpected:
                    err("E040", f"{where}: hostProvided 不能声明需要独立实现的贡献点: "
                                f"{', '.join(sorted(unexpected))}")

        # 依赖
        for dep, constraint in (p.get("dependencies") or {}).items():
            target = repo.plugins.get(dep)
            if target is None:
                err("E010", f"{where}: 依赖的插件不存在: {dep}")
                continue
            try:
                if not satisfies(target.get("version", "0.0.0"), constraint):
                    err("E011", f"{where}: 依赖 {dep} 的版本 {target.get('version')} "
                                f"不满足约束 {constraint}")
            except ValueError as exc:
                err("E012", f"{where}: 依赖 {dep} 的版本约束非法 ({exc})")
            if target.get("kind") == "pack":
                err("E013", f"{where}: 不能把扩展包 {dep} 声明为依赖")

        # 推荐（含自动连带安装）
        for dep, spec in (p.get("recommends") or {}).items():
            if dep not in repo.plugins:
                err("E014", f"{where}: 推荐的插件不存在: {dep}")
                continue
            if isinstance(spec, dict):
                if spec.get("autoInstall") and not spec.get("reason"):
                    err("E015", f"{where}: autoInstall 推荐 {dep} 必须说明 reason")
                if dep in (p.get("dependencies") or {}):
                    warn("W001", f"{where}: {dep} 同时出现在 dependencies 与 recommends 中")

        # 能力集
        for sid in p.get("capabilitySets", []):
            if sid not in catalog_sets:
                err("E016", f"{where}: 未知功能集 {sid}")

        # 扩展包
        if p.get("kind") == "pack":
            if p.get("contributes"):
                err("E017", f"{where}: 扩展包不得声明 contributes（不含业务逻辑）")
            if not (p.get("dependencies") or {}):
                err("E018", f"{where}: 扩展包必须至少包含一个成员")
            if p.get("capabilitySets"):
                err("E019", f"{where}: 扩展包不得声明 capabilitySets")

    # 依赖环
    for cycle in find_cycles(repo):
        err("E020", "存在依赖环: " + " -> ".join(cycle))

    # 通用注册入口与清单标记必须一致：RegistrationPlugins 构建出来的插件
    # 没有独立实现，清单漏标 hostProvided 会让"宿主提供"和"实现缺失"混在
    # 一起，正是标记要消除的歧义。
    for pid in sorted(repo.registration_ids):
        p = repo.plugins.get(pid)
        if p is None:
            err("E041", f"通用注册插件 {pid} 没有对应的 plugins/{pid}/plugin.json")
        elif p.get("hostProvided") is not True:
            err("E041", f"{p['_dir']}: 由 RegistrationPlugins 构建，"
                        f"必须标记 hostProvided: true")

    # 功能集引用与覆盖率
    used_sets: set[str] = set()
    for p in repo.plugins.values():
        used_sets.update(p.get("capabilitySets", []))
    for sid in catalog_sets:
        if sid not in used_sets:
            err("E021", f"功能集 {sid} 没有任何插件声明")

    domain_ids = {d["id"] for d in repo.catalog["domains"]}
    seen_sets: dict[str, int] = defaultdict(int)
    for s in repo.catalog["sets"]:
        seen_sets[s["id"]] += 1
    for sid, count in seen_sets.items():
        if count > 1:
            err("E029", f"功能集 id {sid} 重复出现 {count} 次（复制粘贴？）")

    for s in repo.catalog["sets"]:
        if s.get("domain") not in domain_ids:
            err("E030", f"功能集 {s['id']}: 未知功能域 {s.get('domain')!r}")
        if not s["features"]:
            err("E031", f"功能集 {s['id']} 没有任何功能")
        for f in s["features"]:
            for name in f.get("except", []):
                if name not in repo.plugins:
                    err("E032", f"功能 {f['id']}: except 指向不存在的插件 {name}")
            for owner in repo.feature_owners(s, f):
                if owner not in repo.plugins:
                    err("E022", f"功能 {f['id']} 归属的插件不存在: {owner}")
            if f.get("status", "required") == "required" and not repo.feature_owners(s, f):
                err("E023", f"必需功能 {f['id']} 没有归属插件")
            if f.get("status", "required") != "required" and not f.get("note"):
                warn("W002", f"功能 {f['id']} 状态为 {f['status']} 但缺少 note 说明")

    # LSP 互斥组
    groups: dict[str, list[tuple[str, str]]] = defaultdict(list)
    for p in repo.plugins.values():
        lsp = (p.get("contributes") or {}).get("lsp") or {}
        if lsp.get("exclusiveGroup"):
            groups[lsp["exclusiveGroup"]].append((p["id"], lsp.get("engine", "?")))
    for group, members in groups.items():
        if len(members) < 2:
            err("E024", f"互斥组 {group} 只有 {len(members)} 个成员")
        engines = [e for _, e in members]
        if len(set(engines)) != len(engines):
            err("E025", f"互斥组 {group} 内 engine 重名: {engines}")

    # 计划不变量
    problems.extend(check_invariants(repo))

    if not strict:
        problems = [p for p in problems if p[0] == "error"] + \
                   [p for p in problems if p[0] == "warning" and p[1] != "W002"]
    return problems


def find_cycles(repo: Repo) -> list[list[str]]:
    color: dict[str, int] = {}
    stack: list[str] = []
    cycles: list[list[str]] = []

    def visit(node: str):
        color[node] = 1
        stack.append(node)
        for dep in (repo.plugins.get(node, {}).get("dependencies") or {}):
            if dep not in repo.plugins:
                continue
            if color.get(dep, 0) == 1:
                idx = stack.index(dep)
                cycles.append(stack[idx:] + [dep])
            elif color.get(dep, 0) == 0:
                visit(dep)
        stack.pop()
        color[node] = 2

    for pid in repo.plugins:
        if color.get(pid, 0) == 0:
            visit(pid)
    return cycles


def check_invariants(repo: Repo) -> list[tuple[str, str, str]]:
    out: list[tuple[str, str, str]] = []
    for rule in repo.invariants:
        rid, rtype = rule.get("id"), rule.get("type")
        if rtype == "dependency":
            p = repo.plugins.get(rule["plugin"], {})
            for target in rule["on"]:
                if target not in (p.get("dependencies") or {}):
                    out.append(("error", "E100",
                                f"[{rid}] {rule['plugin']} 必须依赖 {target}"))
        elif rtype == "autoInstall":
            p = repo.plugins.get(rule["plugin"], {})
            spec = (p.get("recommends") or {}).get(rule["target"], {})
            if not (isinstance(spec, dict) and spec.get("autoInstall")):
                out.append(("error", "E101",
                            f"[{rid}] {rule['plugin']} 必须自动连带安装 {rule['target']}"))
        elif rtype == "packMembers":
            p = repo.plugins.get(rule["pack"], {})
            actual = set((p.get("dependencies") or {}).keys())
            expected = set(rule["members"])
            if actual != expected:
                missing = sorted(expected - actual)
                extra = sorted(actual - expected)
                out.append(("error", "E102",
                            f"[{rid}] {rule['pack']} 成员不符：缺少 {missing}，多余 {extra}"))
        elif rtype == "layerDependency":
            for p in repo.by_layer(rule["layer"]):
                for target in rule["on"]:
                    if target not in (p.get("dependencies") or {}):
                        out.append(("error", "E103",
                                    f"[{rid}] {p['id']} 必须依赖 {target}"))
        elif rtype == "exclusiveGroup":
            members = {p["id"] for p in repo.plugins.values()
                       if ((p.get("contributes") or {}).get("lsp") or {}).get("exclusiveGroup")
                       == rule["group"]}
            if members != set(rule["members"]):
                out.append(("error", "E104",
                            f"[{rid}] 互斥组 {rule['group']} 成员不符: {sorted(members)}"))
        else:
            out.append(("error", "E105", f"[{rid}] 未知的不变量类型 {rtype}"))
    return out


# --------------------------------------------------------------- 解析
def resolve(repo: Repo, roots: list[str]) -> tuple[OrderedDict, dict[str, str]]:
    """返回 (安装闭包, 来源说明)。闭包按依赖优先排序。"""
    unknown = [r for r in roots if r not in repo.plugins]
    if unknown:
        raise KeyError("未知插件: " + ", ".join(unknown))

    reason: dict[str, str] = {}
    queue: list[str] = []
    for r in roots:
        reason[r] = "直接安装"
        queue.append(r)

    while queue:
        cur = queue.pop(0)
        p = repo.plugins[cur]
        for dep in (p.get("dependencies") or {}):
            if dep not in reason:
                reason[dep] = f"由 {cur} 引入"
                queue.append(dep)
        for dep, spec in (p.get("recommends") or {}).items():
            if dep not in reason and isinstance(spec, dict) and spec.get("autoInstall"):
                reason[dep] = f"自动连带安装（{cur}）"
                queue.append(dep)

    order = topo_sort(repo, list(reason))
    return OrderedDict((pid, repo.plugins[pid]) for pid in order), reason


def topo_sort(repo: Repo, ids: list[str]) -> list[str]:
    result: list[str] = []
    seen: set[str] = set()

    def visit(pid: str, trail: tuple[str, ...]):
        if pid in seen:
            return
        if pid in trail:
            raise ValueError("依赖环: " + " -> ".join(trail + (pid,)))
        for dep in (repo.plugins[pid].get("dependencies") or {}):
            if dep in ids:
                visit(dep, trail + (pid,))
        seen.add(pid)
        result.append(pid)

    for pid in ids:
        visit(pid, ())
    return result


def exclusive_conflicts(repo: Repo, ids) -> list[str]:
    groups: dict[str, list[str]] = defaultdict(list)
    for pid in ids:
        lsp = (repo.plugins[pid].get("contributes") or {}).get("lsp") or {}
        if lsp.get("exclusiveGroup"):
            groups[lsp["exclusiveGroup"]].append(f"{pid} ({lsp.get('engine')})")
    return [f"互斥组 {g}: " + " / ".join(members) + " —— 同时安装，运行时仅启用其一"
            for g, members in groups.items() if len(members) > 1]


# --------------------------------------------------------------- 输出
def cmd_validate(repo: Repo, args) -> int:
    problems = validate(repo, strict=args.strict)
    errors = [p for p in problems if p[0] == "error"]
    warnings = [p for p in problems if p[0] == "warning"]
    for level, code, msg in problems:
        print(f"{'✗' if level == 'error' else '!'} [{code}] {msg}")
    print()
    print(f"插件 {len(repo.plugins)} 个 · 功能集 {len(repo.catalog['sets'])} 个 · "
          f"功能 {sum(len(s['features']) for s in repo.catalog['sets'])} 条")
    print(f"错误 {len(errors)} 个，警告 {len(warnings)} 个")
    return 1 if errors else 0


def cmd_resolve(repo: Repo, args) -> int:
    closure, reason = resolve(repo, args.plugins)
    if args.json:
        print(json.dumps({
            "roots": args.plugins,
            "order": list(closure),
            "reason": reason,
            "conflicts": exclusive_conflicts(repo, closure),
        }, ensure_ascii=False, indent=2))
        return 0
    print(f"安装计划：{', '.join(args.plugins)}")
    rows = []
    for i, (pid, p) in enumerate(closure.items(), 1):
        rows.append([str(i), pid, LAYER_LABELS[p["layer"]], p["version"], reason[pid]])
    print(render_table(["#", "插件", "层级", "版本", "来源"], rows))
    packs = [pid for pid, p in closure.items() if p.get("kind") == "pack"]
    print(f"\n共 {len(closure)} 个组件（{len(packs)} 个扩展包，"
          f"{len(closure) - len(packs)} 个插件）")
    for line in exclusive_conflicts(repo, closure):
        print(f"注意：{line}")
    return 0


def cmd_info(repo: Repo, args) -> int:
    p = repo.plugins.get(args.plugin)
    if not p:
        print(f"未知插件: {args.plugin}", file=sys.stderr)
        return 1
    print(f"{p['nameZh']} ({p['id']})  v{p['version']}  [{p['kind']} / {p['layer']}]")
    print(f"  {p['description']}")
    if p.get("platforms"):
        print(f"  平台: {', '.join(p['platforms'])}")
    if p.get("dependencies"):
        print("  依赖: " + ", ".join(f"{k} {v}" for k, v in p["dependencies"].items()))
    if p.get("recommends"):
        for k, v in p["recommends"].items():
            flag = "自动连带安装" if isinstance(v, dict) and v.get("autoInstall") else "推荐"
            print(f"  {flag}: {k} —— {v.get('reason', '')}")
    if p.get("capabilitySets"):
        print("  功能集: " + ", ".join(p["capabilitySets"]))
        catalog_sets = repo.sets()
        for sid in p["capabilitySets"]:
            s = catalog_sets.get(sid)
            if s is None:
                print(f"    - {sid}（未在 catalog 中定义）")
                continue
            feats = [f["label"] for f in s["features"] if p["id"] in repo.feature_owners(s, f)]
            print(f"    - {s['label']}（{len(feats)} 条）")
    return 0


def cmd_engines(repo: Repo, args) -> int:
    groups: dict[str, list[tuple[str, str]]] = defaultdict(list)
    for p in repo.plugins.values():
        lsp = (p.get("contributes") or {}).get("lsp") or {}
        if lsp.get("exclusiveGroup"):
            groups[lsp["exclusiveGroup"]].append((p["id"], lsp.get("engine", "?")))
    if not groups:
        print("没有声明互斥引擎组")
        return 0
    for group, members in groups.items():
        print(f"互斥组 {group}:")
        for pid, engine in members:
            print(f"  - {pid} -> {engine}")
        print("  同一项目只启用其中一个，另一个保持安装但处于停用状态。")
    return 0


def cmd_matrix(repo: Repo, args) -> int:
    rows = []
    for layer in LAYERS:
        for p in sorted(repo.by_layer(layer), key=lambda x: x["id"]):
            rows.append([p["id"], p["nameZh"], str(len(p.get("dependencies") or {})),
                         str(len(p.get("capabilitySets", []))),
                         ",".join(p.get("platforms", ["all"])) or "all"])
    if args.json:
        print(json.dumps([dict(zip(["id", "name", "deps", "sets", "platforms"], r))
                          for r in rows], ensure_ascii=False, indent=2))
        return 0
    print(render_table(["插件", "名称", "依赖数", "功能集", "平台"], rows))
    return 0


def cmd_coverage(repo: Repo, args) -> int:
    stats: dict[str, dict[str, int]] = defaultdict(lambda: defaultdict(int))
    for s, f in repo.features():
        stats[s["domain"]][f.get("status", "required")] += 1
    labels = {d["id"]: d["label"] for d in repo.catalog["domains"]}
    rows = []
    for domain in labels:
        d = stats.get(domain, {})
        total = sum(d.values())
        rows.append([labels[domain], str(total), str(d.get("required", 0)),
                     str(d.get("planned", 0)), str(d.get("known-issue", 0))])
    print(render_table(["功能域", "合计", "已实现目标", "规划中", "已知问题"], rows))
    total = sum(len(s["features"]) for s in repo.catalog["sets"])
    print(f"\n合计 {total} 条功能。规划中 / 已知问题项不计入 v0.1 验收范围。")
    return 0


def cmd_graph(repo: Repo, args) -> int:
    ids = [pid for pid, p in repo.plugins.items()
           if args.layer is None or p["layer"] == args.layer]
    if args.format == "dot":
        print("digraph lightcpp {")
        print('  rankdir=LR; node [shape=box, fontname="Helvetica"];')
        for pid in ids:
            print(f'  "{pid}";')
        for pid in ids:
            for dep in (repo.plugins[pid].get("dependencies") or {}):
                if dep in ids:
                    print(f'  "{pid}" -> "{dep}";')
        print("}")
        return 0

    print("```mermaid")
    print("graph LR")
    for layer in LAYERS:
        members = [p for p in repo.by_layer(layer) if p["id"] in ids]
        if not members:
            continue
        print(f'  subgraph {layer}["{LAYER_LABELS[layer]}"]')
        for p in sorted(members, key=lambda x: x["id"]):
            print(f'    {p["id"]}["{p["nameZh"]}"]')
        print("  end")
    for pid in ids:
        for dep in (repo.plugins[pid].get("dependencies") or {}):
            if dep in ids:
                print(f"  {pid} --> {dep}")
    print("```")
    return 0


# --------------------------------------------------------------- 文档生成
DOC_HEADER = "<!-- 由 tools/lightcpp_pm.py docs 生成，请勿手工编辑 -->\n"


def build_plugins_doc(repo: Repo) -> str:
    out = [DOC_HEADER, "# 插件清单", "",
           f"共 **{len(repo.plugins)}** 个组件："
           f"{sum(1 for p in repo.plugins.values() if p['kind'] == 'plugin')} 个插件，"
           f"{sum(1 for p in repo.plugins.values() if p['kind'] == 'pack')} 个扩展包。",
           ""]
    for layer in LAYERS:
        members = sorted(repo.by_layer(layer), key=lambda x: x["id"])
        if not members:
            continue
        out += [f"## {LAYER_LABELS[layer]}", ""]
        for p in members:
            out += [f"### `{p['id']}` — {p['nameZh']}", "", p["description"], ""]
            deps = ", ".join(f"`{d}`" for d in (p.get("dependencies") or {}))
            sets = ", ".join(f"`{s}`" for s in p.get("capabilitySets", []))
            out.append(f"- 依赖：{deps or '无'}")
            if sets:
                out.append(f"- 功能集：{sets}")
            out.append(f"- 平台：{', '.join(p.get('platforms', [])) or '全平台'}")
            recs = p.get("recommends") or {}
            if recs:
                out.append("- 推荐：" + "；".join(
                    f"`{k}`（{'自动安装' if isinstance(v, dict) and v.get('autoInstall') else '建议安装'}）"
                    for k, v in recs.items()))
            contributes = p.get("contributes") or {}
            if isinstance(contributes, dict):
                gui_commands = [c for c in (contributes.get("commands") or [])
                                if isinstance(c, dict)]
                if gui_commands:
                    out.append("- 命令（%d）：%s" % (
                        len(gui_commands),
                        "、".join(c.get("title") or c.get("id", "")
                                 for c in gui_commands)))
                gui_settings = [s for s in (contributes.get("settings") or [])
                                if isinstance(s, dict)]
                if gui_settings:
                    out.append("- 设置（%d）：%s" % (
                        len(gui_settings),
                        "、".join("`%s`" % s.get("key", "") for s in gui_settings)))
            out.append("")
    return "\n".join(out) + "\n"


def build_features_doc(repo: Repo) -> str:
    labels = {d["id"]: d["label"] for d in repo.catalog["domains"]}
    out = [DOC_HEADER, "# 功能目录", "",
           "规划中的每一条能力都登记在此，并用 `plugins` / `except` 标注归属，"
           "`tools/lightcpp_pm.py validate` 会强制要求所有 `required` 功能有归属。", ""]
    total = 0
    for domain_id, domain_label in labels.items():
        sets = [s for s in repo.catalog["sets"] if s["domain"] == domain_id]
        if not sets:
            continue
        out += [f"## {domain_label}", ""]
        rows = []
        for s in sets:
            for f in s["features"]:
                total += 1
                owners = repo.feature_owners(s, f)
                status = f.get("status", "required")
                rows.append([f"`{f['id']}`", f["label"],
                             "规划中" if status == "planned" else
                             ("已知问题" if status == "known-issue" else "目标"),
                             ", ".join(f"`{o}`" for o in owners) or "—"])
        out += [render_table(["功能 ID", "说明", "状态", "归属插件"], rows).rstrip(), ""]
    out += [f"合计 **{total}** 条功能。"]
    return "\n".join(out) + "\n"


def cmd_docs(repo: Repo, args) -> int:
    targets = {
        repo.root / "docs" / "PLUGINS.md": build_plugins_doc(repo),
        repo.root / "docs" / "FEATURES.md": build_features_doc(repo),
    }
    failed = False
    for path, content in targets.items():
        if args.check:
            current = path.read_text(encoding="utf-8") if path.exists() else ""
            if current != content:
                print(f"文档已过期: {path.relative_to(repo.root)}（请运行 docs 重新生成）")
                failed = True
        else:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(content, encoding="utf-8")
            print(f"已生成 {path.relative_to(repo.root)}")
    return 1 if failed else 0


# --------------------------------------------------------------- 入口
def main(argv=None) -> int:
    parser = argparse.ArgumentParser(
        prog="lightcpp-pm", description="LightCpp 插件生态管理工具")
    sub = parser.add_subparsers(dest="command", required=True)

    p = sub.add_parser("validate", help="校验插件清单、依赖关系与功能覆盖")
    p.add_argument("--strict", action="store_true", help="把提示类警告视为问题")
    p.set_defaults(func=cmd_validate)

    p = sub.add_parser("resolve", help="解析安装闭包与安装顺序")
    p.add_argument("plugins", nargs="+")
    p.add_argument("--json", action="store_true")
    p.set_defaults(func=cmd_resolve)

    p = sub.add_parser("info", help="查看单个插件详情")
    p.add_argument("plugin")
    p.set_defaults(func=cmd_info)

    p = sub.add_parser("engines", help="列出互斥引擎组（clangd / ccls）")
    p.set_defaults(func=cmd_engines)

    p = sub.add_parser("matrix", help="输出插件矩阵")
    p.add_argument("--json", action="store_true")
    p.set_defaults(func=cmd_matrix)

    p = sub.add_parser("coverage", help="功能覆盖统计")
    p.set_defaults(func=cmd_coverage)

    p = sub.add_parser("graph", help="输出依赖图")
    p.add_argument("--format", choices=["mermaid", "dot"], default="mermaid")
    p.add_argument("--layer")
    p.set_defaults(func=cmd_graph)

    p = sub.add_parser("docs", help="生成或检查 docs/PLUGINS.md 与 docs/FEATURES.md")
    p.add_argument("--check", action="store_true")
    p.set_defaults(func=cmd_docs)

    args = parser.parse_args(argv)
    repo = Repo()
    try:
        return args.func(repo, args)
    except KeyError as exc:
        print(str(exc).strip("'\""), file=sys.stderr)
        return 2
    except ValueError as exc:
        print(f"解析失败: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
