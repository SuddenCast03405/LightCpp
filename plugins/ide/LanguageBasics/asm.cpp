// Assembly 语言插件：认领 .asm / .s / .S，x86 与 Arm 助记符高亮。
// 其他架构不提供汇编支持 —— 高亮工厂直接返回空，文件仍可打开但不着色。

#include "SimpleHighlighter.hpp"
#include "SimpleLanguage.hpp"

#include <QSysInfo>

namespace LightCpp::Plugins::Basics {
namespace {

/// 与 manifests/asm/plugin.json 的 architectures 保持一致：只支持 x86 系与 Arm 系。
bool hostArchitectureSupported()
{
    const QString arch = QSysInfo::currentCpuArchitecture().toLower();
    return arch == QStringLiteral("x86_64") || arch == QStringLiteral("i386")
           || arch == QStringLiteral("arm") || arch == QStringLiteral("arm64");
}

HighlightRules asmHighlightRules()
{
    HighlightRules rules;
    rules.name = QStringLiteral("Assembly");
    // 汇编助记符与寄存器大小写不敏感：MASM 惯用大写，GNU as 惯用小写。
    rules.caseInsensitiveKeywords = true;
    rules.lineComments = {QStringLiteral(";"), QStringLiteral("//"), QStringLiteral("@")};
    // Arm GNU as 用 # 作注释，但 #0x10 是立即数：只有行首（允许前导空白）才算注释。
    rules.lineStartComments = {QStringLiteral("#")};
    rules.blockCommentStart = QStringLiteral("/*");
    rules.blockCommentEnd = QStringLiteral("*/");
    rules.stringDelimiters = {QStringLiteral("'"), QStringLiteral("\"")};
    rules.numberPattern = QStringLiteral(
        "\\b(0[xX][0-9a-fA-F]+|[0-9]+(\\.[0-9]+)?)\\b|\\$[0-9a-fA-F]+|%[01]+");

    rules.keywords = {
        // x86 / x86_64 常用助记符（含 AT&T 的 q/l/w/b 后缀变体）。
        QStringLiteral("mov"),    QStringLiteral("movb"),   QStringLiteral("movw"),
        QStringLiteral("movl"),   QStringLiteral("movq"),   QStringLiteral("lea"),
        QStringLiteral("leaq"),   QStringLiteral("push"),   QStringLiteral("pushq"),
        QStringLiteral("pop"),    QStringLiteral("popq"),   QStringLiteral("add"),
        QStringLiteral("addq"),   QStringLiteral("adc"),    QStringLiteral("sub"),
        QStringLiteral("subq"),   QStringLiteral("sbb"),    QStringLiteral("mul"),
        QStringLiteral("imul"),   QStringLiteral("div"),    QStringLiteral("idiv"),
        QStringLiteral("inc"),    QStringLiteral("dec"),    QStringLiteral("neg"),
        QStringLiteral("not"),    QStringLiteral("and"),    QStringLiteral("or"),
        QStringLiteral("xor"),    QStringLiteral("shl"),    QStringLiteral("shr"),
        QStringLiteral("sal"),    QStringLiteral("sar"),    QStringLiteral("rol"),
        QStringLiteral("ror"),    QStringLiteral("cmp"),    QStringLiteral("cmpq"),
        QStringLiteral("test"),   QStringLiteral("jmp"),    QStringLiteral("call"),
        QStringLiteral("callq"),  QStringLiteral("ret"),    QStringLiteral("retq"),
        QStringLiteral("leave"),  QStringLiteral("leaveq"), QStringLiteral("nop"),
        QStringLiteral("int"),    QStringLiteral("syscall"), QStringLiteral("sysenter"),
        QStringLiteral("loop"),   QStringLiteral("rep"),    QStringLiteral("repe"),
        QStringLiteral("repne"),  QStringLiteral("xchg"),   QStringLiteral("cdq"),
        QStringLiteral("cqo"),    QStringLiteral("enter"),  QStringLiteral("pushf"),
        QStringLiteral("popf"),   QStringLiteral("lahf"),   QStringLiteral("sahf"),
        QStringLiteral("hlt"),    QStringLiteral("ud2"),
        // 条件跳转与条件传送。
        QStringLiteral("je"),     QStringLiteral("jne"),    QStringLiteral("jz"),
        QStringLiteral("jnz"),    QStringLiteral("jg"),     QStringLiteral("jge"),
        QStringLiteral("jl"),     QStringLiteral("jle"),    QStringLiteral("ja"),
        QStringLiteral("jae"),    QStringLiteral("jb"),     QStringLiteral("jbe"),
        QStringLiteral("jo"),     QStringLiteral("jno"),    QStringLiteral("js"),
        QStringLiteral("jns"),    QStringLiteral("jp"),     QStringLiteral("jnp"),
        QStringLiteral("cmove"),  QStringLiteral("cmovne"), QStringLiteral("cmovg"),
        QStringLiteral("cmovl"),  QStringLiteral("cmovge"), QStringLiteral("cmovle"),
        QStringLiteral("cmova"),  QStringLiteral("cmovb"),
        // Arm / AArch64 常用助记符。
        QStringLiteral("mvn"),    QStringLiteral("rsb"),    QStringLiteral("rsc"),
        QStringLiteral("mla"),    QStringLiteral("umull"),  QStringLiteral("smull"),
        QStringLiteral("ldr"),    QStringLiteral("ldrb"),   QStringLiteral("ldrh"),
        QStringLiteral("ldrsb"),  QStringLiteral("ldrsh"),  QStringLiteral("str"),
        QStringLiteral("strb"),   QStringLiteral("strh"),   QStringLiteral("ldm"),
        QStringLiteral("stm"),    QStringLiteral("b"),      QStringLiteral("bl"),
        QStringLiteral("bx"),     QStringLiteral("blx"),    QStringLiteral("cbz"),
        QStringLiteral("cbnz"),   QStringLiteral("tst"),    QStringLiteral("teq"),
        QStringLiteral("cmn"),    QStringLiteral("orr"),    QStringLiteral("eor"),
        QStringLiteral("bic"),    QStringLiteral("lsl"),    QStringLiteral("lsr"),
        QStringLiteral("asr"),    QStringLiteral("ror"),    QStringLiteral("svc"),
        QStringLiteral("bkpt"),   QStringLiteral("mrs"),    QStringLiteral("msr"),
        QStringLiteral("dmb"),    QStringLiteral("dsb"),    QStringLiteral("isb"),
        QStringLiteral("wfi"),    QStringLiteral("wfe"),    QStringLiteral("sev"),
        QStringLiteral("yield"),  QStringLiteral("it"),     QStringLiteral("adr"),
        QStringLiteral("adrp"),   QStringLiteral("ldp"),    QStringLiteral("stp"),
        QStringLiteral("madd"),   QStringLiteral("msub"),   QStringLiteral("csel"),
        QStringLiteral("csinc"),  QStringLiteral("cset"),   QStringLiteral("rev"),
        QStringLiteral("rev16"),  QStringLiteral("rev32"),  QStringLiteral("clz"),
        QStringLiteral("ubfx"),   QStringLiteral("sbfx"),
        // 汇编器指令。
        QStringLiteral(".section"), QStringLiteral(".text"),   QStringLiteral(".data"),
        QStringLiteral(".bss"),     QStringLiteral(".global"), QStringLiteral(".globl"),
        QStringLiteral(".align"),   QStringLiteral(".balign"), QStringLiteral(".byte"),
        QStringLiteral(".word"),    QStringLiteral(".long"),   QStringLiteral(".quad"),
        QStringLiteral(".ascii"),   QStringLiteral(".asciz"),  QStringLiteral(".string"),
        QStringLiteral(".equ"),     QStringLiteral(".set"),    QStringLiteral(".org"),
        QStringLiteral(".type"),    QStringLiteral(".size"),   QStringLiteral(".syntax"),
        QStringLiteral(".arch"),    QStringLiteral(".cpu"),    QStringLiteral(".thumb"),
        QStringLiteral(".arm"),     QStringLiteral(".intel_syntax"),
        QStringLiteral(".att_syntax"),
        // MASM 指令。
        QStringLiteral("section"), QStringLiteral("global"), QStringLiteral("segment"),
        QStringLiteral("ends"),    QStringLiteral("proc"),   QStringLiteral("endp"),
        QStringLiteral("equ"),     QStringLiteral("db"),     QStringLiteral("dw"),
        QStringLiteral("dd"),      QStringLiteral("dq"),     QStringLiteral("byte"),
        QStringLiteral("word"),    QStringLiteral("dword"),  QStringLiteral("qword"),
        QStringLiteral("ptr"),     QStringLiteral("offset"), QStringLiteral("public"),
        QStringLiteral("extern"),  QStringLiteral("include"),
    };

    rules.types = {
        // x86 / x86_64 通用寄存器、段寄存器、控制寄存器、浮点与向量寄存器。
        QStringLiteral("al"),   QStringLiteral("ah"),    QStringLiteral("ax"),
        QStringLiteral("eax"),  QStringLiteral("rax"),   QStringLiteral("bl"),
        QStringLiteral("bh"),   QStringLiteral("bx"),    QStringLiteral("ebx"),
        QStringLiteral("rbx"),  QStringLiteral("cl"),    QStringLiteral("ch"),
        QStringLiteral("cx"),   QStringLiteral("ecx"),   QStringLiteral("rcx"),
        QStringLiteral("dl"),   QStringLiteral("dh"),    QStringLiteral("dx"),
        QStringLiteral("edx"),  QStringLiteral("rdx"),   QStringLiteral("si"),
        QStringLiteral("esi"),  QStringLiteral("rsi"),   QStringLiteral("di"),
        QStringLiteral("edi"),  QStringLiteral("rdi"),   QStringLiteral("bp"),
        QStringLiteral("ebp"),  QStringLiteral("rbp"),   QStringLiteral("sp"),
        QStringLiteral("esp"),  QStringLiteral("rsp"),   QStringLiteral("ip"),
        QStringLiteral("eip"),  QStringLiteral("rip"),   QStringLiteral("flags"),
        QStringLiteral("eflags"), QStringLiteral("rflags"), QStringLiteral("cs"),
        QStringLiteral("ds"),   QStringLiteral("es"),    QStringLiteral("ss"),
        QStringLiteral("fs"),   QStringLiteral("gs"),    QStringLiteral("r8"),
        QStringLiteral("r9"),   QStringLiteral("r10"),   QStringLiteral("r11"),
        QStringLiteral("r12"),  QStringLiteral("r13"),   QStringLiteral("r14"),
        QStringLiteral("r15"),  QStringLiteral("cr0"),   QStringLiteral("cr2"),
        QStringLiteral("cr3"),  QStringLiteral("cr4"),   QStringLiteral("xmm0"),
        QStringLiteral("xmm1"), QStringLiteral("xmm2"),  QStringLiteral("xmm3"),
        QStringLiteral("xmm4"), QStringLiteral("xmm5"),  QStringLiteral("xmm6"),
        QStringLiteral("xmm7"), QStringLiteral("ymm0"),  QStringLiteral("ymm1"),
        QStringLiteral("zmm0"), QStringLiteral("zmm1"),  QStringLiteral("mm0"),
        QStringLiteral("mm1"),  QStringLiteral("st0"),   QStringLiteral("st1"),
        // Arm / AArch64 通用与向量寄存器。
        QStringLiteral("r0"),   QStringLiteral("r1"),    QStringLiteral("r2"),
        QStringLiteral("r3"),   QStringLiteral("r4"),    QStringLiteral("r5"),
        QStringLiteral("r6"),   QStringLiteral("r7"),    QStringLiteral("r8"),
        QStringLiteral("r9"),   QStringLiteral("r10"),   QStringLiteral("r11"),
        QStringLiteral("r12"),  QStringLiteral("r13"),   QStringLiteral("r14"),
        QStringLiteral("r15"),  QStringLiteral("lr"),    QStringLiteral("pc"),
        QStringLiteral("cpsr"), QStringLiteral("spsr"),  QStringLiteral("fp"),
        QStringLiteral("ip"),   QStringLiteral("sl"),    QStringLiteral("sb"),
        QStringLiteral("x0"),   QStringLiteral("x1"),    QStringLiteral("x2"),
        QStringLiteral("x3"),   QStringLiteral("x4"),    QStringLiteral("x5"),
        QStringLiteral("x6"),   QStringLiteral("x7"),    QStringLiteral("x8"),
        QStringLiteral("x29"),  QStringLiteral("x30"),   QStringLiteral("xzr"),
        QStringLiteral("w0"),   QStringLiteral("w1"),    QStringLiteral("w2"),
        QStringLiteral("w3"),   QStringLiteral("w4"),    QStringLiteral("w5"),
        QStringLiteral("wzr"),  QStringLiteral("q0"),    QStringLiteral("q1"),
        QStringLiteral("d0"),   QStringLiteral("d1"),    QStringLiteral("s0"),
        QStringLiteral("s1"),   QStringLiteral("v0"),    QStringLiteral("v1"),
    };
    return rules;
}

}  // namespace

LanguageDescriptor asmDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "AsmLanguage";
    d.version = "1.0.0";
    d.extensions = {QStringLiteral("asm"), QStringLiteral("s"), QStringLiteral("S")};
    d.displayName = QStringLiteral("Assembly");
    d.languageId = QStringLiteral("asm");
    d.highlighter = [](QTextDocument* document) -> QSyntaxHighlighter* {
        if (!hostArchitectureSupported()) {
            return nullptr;
        }
        return new SimpleHighlighter(document, asmHighlightRules());
    };
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::asmDescriptor;
using LightCpp::Plugins::Basics::SimpleLanguage;

class AsmLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-asm.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SyntaxHighlighterProvider
                     LightCpp::Plugin::LanguageServerProvider
                     LightCpp::Plugin::SettingsSchemaProvider)
public:
    AsmLanguagePlugin() : SimpleLanguage(asmDescriptor()) {}
};

#include "asm.moc"
