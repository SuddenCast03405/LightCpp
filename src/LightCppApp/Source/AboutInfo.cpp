#include "LightCpp/App/AboutInfo.hpp"

#include <QCoreApplication>

namespace LightCpp::App {

QString qtAbiDescription()
{
    // Three questions, in the order that decides binary compatibility:
    // which C++ ABI, which standard library, and how wide a pointer is.
    QString abi;
#if defined(_MSC_VER)
    abi = QStringLiteral("MSVC ABI (MSVC STL)");
#elif defined(__MINGW32__)
    abi = QStringLiteral("Itanium C++ ABI (libstdc++)");
#elif defined(_LIBCPP_VERSION)
    abi = QStringLiteral("Itanium C++ ABI (libc++)");
#elif defined(__GLIBCXX__)
    abi = QStringLiteral("Itanium C++ ABI (libstdc++)");
#else
    abi = QCoreApplication::translate("About", "unknown C++ ABI");
#endif

    const int bits = QT_POINTER_SIZE * 8;
    return QCoreApplication::translate("About", "%1 · %2 位")
        .arg(abi)
        .arg(bits);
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
                .arg(tr("编译器"));
    if (!info.hasToolchainPlugin) {
        html += QStringLiteral("<p>%1</p>")
                    .arg(tr("未加载工具链插件，编译器信息不可用。"));
        return html;
    }
    if (!info.hasCompiler) {
        html += QStringLiteral("<p>%1</p>")
                    .arg(tr("当前 Kit 没有配置编译器。"));
        if (!info.kitName.isEmpty()) {
            html += QStringLiteral("<p style='color:#666;'>%1</p>")
                        .arg(tr("Kit：%1").arg(info.kitName.toHtmlEscaped()));
        }
        return html;
    }

    QString described = info.compilerName;
    if (!info.compilerVersion.isEmpty()) {
        described = described.isEmpty()
            ? info.compilerVersion
            : QStringLiteral("%1 %2").arg(described, info.compilerVersion);
    }
    if (described.isEmpty()) {
        described = tr("编译器（插件未提供详情）");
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
    html += row(tr("Kit"), info.kitName);
    html += QStringLiteral("</table>");
    return html;
}

}  // namespace LightCpp::App
