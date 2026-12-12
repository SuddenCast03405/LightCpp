#include "LightCpp/App/AboutInfo.hpp"

#include "LightCppBuildInfo.hpp"

#include <QCoreApplication>
#include <QFileInfo>
#include <QProcess>
#include <QStringList>

namespace LightCpp::App {

namespace {

QString cxxAbiName()
{
    // Three questions, in the order that decides binary compatibility:
    // which C++ ABI, which standard library, and how wide a pointer is.
#if defined(_MSC_VER)
    return QStringLiteral("MSVC ABI (MSVC STL)");
#elif defined(__MINGW32__)
    return QStringLiteral("Itanium C++ ABI (libstdc++)");
#elif defined(_LIBCPP_VERSION)
    return QStringLiteral("Itanium C++ ABI (libc++)");
#elif defined(__GLIBCXX__)
    return QStringLiteral("Itanium C++ ABI (libstdc++)");
#else
    return QCoreApplication::translate("About", "unknown C++ ABI");
#endif
}

QString abiWithPointerWidth()
{
    return QCoreApplication::translate("About", "%1 · %2 位")
        .arg(cxxAbiName())
        .arg(QT_POINTER_SIZE * 8);
}

QString compilerDisplayName(const QString& id)
{
    if (id.compare(QStringLiteral("GNU"), Qt::CaseInsensitive) == 0) {
        return QStringLiteral("GCC");
    }
    if (id.compare(QStringLiteral("AppleClang"), Qt::CaseInsensitive) == 0) {
        return QStringLiteral("Apple Clang");
    }
    return id;
}

bool usesMsvcCommandLine(const QString& id, const QString& frontend,
                         const QString& path)
{
    if (id.compare(QStringLiteral("MSVC"), Qt::CaseInsensitive) == 0
        || frontend.compare(QStringLiteral("MSVC"), Qt::CaseInsensitive) == 0) {
        return true;
    }
    const QString file = QFileInfo(path).fileName();
    return file.compare(QStringLiteral("cl"), Qt::CaseInsensitive) == 0
           || file.compare(QStringLiteral("cl.exe"), Qt::CaseInsensitive) == 0;
}

}  // namespace

QString qtAbiDescription()
{
    return abiWithPointerWidth();
}

QString compilerAbiDescription()
{
    return abiWithPointerWidth();
}

AboutInfo buildCompilerInfo()
{
    AboutInfo info;
    info.compilerPath = QString::fromUtf8(LIGHTCPP_BUILD_COMPILER_PATH);
    const QString compilerId =
        QString::fromUtf8(LIGHTCPP_BUILD_COMPILER_ID);
    info.compilerName = compilerDisplayName(compilerId);
    info.compilerVersion =
        QString::fromUtf8(LIGHTCPP_BUILD_COMPILER_VERSION);

    const QString processor =
        QString::fromUtf8(LIGHTCPP_BUILD_COMPILER_TARGET);
    const QString system = QString::fromUtf8(LIGHTCPP_BUILD_SYSTEM_NAME);
    if (!processor.isEmpty() && !system.isEmpty()) {
        info.compilerTarget =
            QStringLiteral("%1 (%2)").arg(processor, system);
    } else {
        info.compilerTarget = processor.isEmpty() ? system : processor;
    }
    info.compilerAbi = compilerAbiDescription();
    info.hasCompiler =
        !info.compilerPath.isEmpty() || !info.compilerName.isEmpty();

    if (!info.hasCompiler) {
        return info;
    }

    const bool msvc = usesMsvcCommandLine(
        compilerId, QString::fromUtf8(LIGHTCPP_BUILD_COMPILER_FRONTEND),
        info.compilerPath);
    info.compilerProbeTitle =
        msvc ? QCoreApplication::translate("About", "编译器输出")
             : QCoreApplication::translate("About", "编译器 -v 输出");

    QStringList arguments;
    if (!msvc) {
        arguments << QStringLiteral("-v");
    }

    QProcess process;
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start(info.compilerPath, arguments);
    if (!process.waitForStarted(3000)) {
        info.compilerVerboseOutput =
            QCoreApplication::translate("About", "无法启动编译器：%1")
                .arg(process.errorString());
        return info;
    }
    if (!process.waitForFinished(8000)) {
        process.kill();
        process.waitForFinished(1000);
        info.compilerVerboseOutput =
            QCoreApplication::translate("About", "编译器输出超时：%1")
                .arg(process.errorString());
        return info;
    }

    info.compilerVerboseOutput =
        QString::fromLocal8Bit(process.readAll()).trimmed();
    if (info.compilerVerboseOutput.isEmpty()) {
        info.compilerVerboseOutput =
            QCoreApplication::translate("About", "编译器没有输出。");
    }
    return info;
}

namespace {

/// One "label: value" row, or nothing when the value is empty.
QString row(const QString& label, const QString& value)
{
    if (value.isEmpty()) {
        return {};
    }
    return QStringLiteral("<tr><td style='padding-right:14px;color:#666;'>%1"
                          "</td><td>%2</td></tr>")
        .arg(label.toHtmlEscaped(), value.toHtmlEscaped());
}

}  // namespace

QString aboutHtml(const AboutInfo& info)
{
    const auto tr = [](const char* text) {
        return QCoreApplication::translate("About", text);
    };

    QString html = QStringLiteral("<h3>LightC++</h3>");
    html += QStringLiteral("<p>%1</p>")
                .arg(tr("基于 Qt 6 Widgets 的轻量级 IDE，插件生态内核。"));

    html += QStringLiteral("<table cellspacing='0' cellpadding='2'>");
    html += row(tr("版本"), info.appVersion);
    html += row(tr("Qt 版本"), info.qtVersion);
    html += row(tr("Qt ABI"), info.qtAbi);
    html += QStringLiteral("</table>");

    html += QStringLiteral("<h4 style='margin-bottom:2px;'>%1</h4>")
                .arg(tr("IDE 构建编译器"));
    if (!info.hasCompiler) {
        html += QStringLiteral("<p>%1</p>")
                    .arg(tr("无法确定编译本 IDE 的编译器。"));
        return html;
    }

    QString described = info.compilerName;
    if (!info.compilerVersion.isEmpty()) {
        described = described.isEmpty()
            ? info.compilerVersion
            : QStringLiteral("%1 %2").arg(described, info.compilerVersion);
    }
    if (described.isEmpty()) {
        described = tr("编译器（未提供详情）");
    }

    html += QStringLiteral("<table cellspacing='0' cellpadding='2'>");
    html += row(tr("编译器"), described);
    html += row(tr("编译器 ABI"),
                info.compilerAbi.isEmpty() ? tr("未知") : info.compilerAbi);
    html += row(tr("编译器版本"),
                info.compilerVersion.isEmpty() ? tr("未知")
                                               : info.compilerVersion);
    html += row(tr("目标平台"), info.compilerTarget);
    html += row(tr("路径"), info.compilerPath);
    html += row(tr("当前 Kit"), info.kitName);
    html += QStringLiteral("</table>");

    if (!info.compilerVerboseOutput.isEmpty()) {
        html += QStringLiteral("<h4 style='margin-bottom:2px;'>%1</h4>")
                    .arg((info.compilerProbeTitle.isEmpty()
                              ? tr("编译器 -v 输出")
                              : info.compilerProbeTitle)
                             .toHtmlEscaped());
        html += QStringLiteral(
                    "<pre style='white-space:pre-wrap; font-family:monospace;"
                    " font-size:9pt; background:#f6f8fa; padding:8px;"
                    " border:1px solid #d0d7de;'>%1</pre>")
                    .arg(info.compilerVerboseOutput.toHtmlEscaped());
    }
    return html;
}

}  // namespace LightCpp::App
