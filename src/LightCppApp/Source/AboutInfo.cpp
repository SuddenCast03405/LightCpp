#include "LightCpp/App/AboutInfo.hpp"

#include "LightCppBuildInfo.hpp"

#include <QCoreApplication>

namespace LightCpp::App {

QString qtAbiDescription()
{
    return QString::fromUtf8(LIGHTCPP_ABOUT_QT_ABI);
}

QString compilerAbiDescription()
{
    return QString::fromUtf8(LIGHTCPP_ABOUT_COMPILER_ABI);
}

AboutInfo buildAboutInfo()
{
    AboutInfo info;
    info.appVersion = QString::fromUtf8(LIGHTCPP_ABOUT_APP_VERSION);
    info.qtVersion = QString::fromUtf8(LIGHTCPP_ABOUT_QT_VERSION);
    info.qtAbi = qtAbiDescription();
    info.compilerName = QString::fromUtf8(LIGHTCPP_ABOUT_COMPILER_NAME);
    info.compilerVersion =
        QString::fromUtf8(LIGHTCPP_ABOUT_COMPILER_VERSION);
    info.compilerAbi = compilerAbiDescription();
    info.compilerTarget =
        QString::fromUtf8(LIGHTCPP_ABOUT_COMPILER_TARGET);
    info.compilerPath = QString::fromUtf8(LIGHTCPP_ABOUT_COMPILER_PATH);
    info.compilerProbeTitle =
        QString::fromUtf8(LIGHTCPP_ABOUT_PROBE_TITLE);
    info.compilerVerboseOutput =
        QString::fromUtf8(LIGHTCPP_ABOUT_COMPILER_PROBE);
    info.hasCompiler =
        !info.compilerPath.isEmpty() || !info.compilerName.isEmpty();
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
