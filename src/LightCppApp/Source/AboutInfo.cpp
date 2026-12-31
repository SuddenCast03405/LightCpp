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

    // The project lives on GitHub; the trunk is `master`. Kept here rather
    // than in the dialog so the links are part of what AboutInfoTests checks.
    static const QString home =
        QStringLiteral("https://github.com/SuddenCast03405/LightCpp");
    info.homepageUrl = home;
    info.docsUrl = home + QStringLiteral("/tree/master/docs");
    info.releasesUrl = home + QStringLiteral("/releases");
    info.licenseName = QStringLiteral("GNU General Public License v3.0");
    info.licenseUrl = home + QStringLiteral("/blob/master/LICENSE");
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
                .arg(tr("A lightweight IDE built on Qt 6 Widgets with a "
                        "plugin ecosystem kernel."));

    html += QStringLiteral("<table cellspacing='0' cellpadding='2'>");
    html += row(tr("Version"), info.appVersion);
    html += row(tr("Qt version"), info.qtVersion);
    html += row(tr("Qt ABI"), info.qtAbi);
    html += QStringLiteral("</table>");

    // Where the project lives, how it is licensed and where updates come
    // from. A build that knows no URLs (a snapshot without them) simply
    // shows no project table rather than dead links.
    if (!info.licenseName.isEmpty() || !info.homepageUrl.isEmpty()
        || !info.docsUrl.isEmpty() || !info.releasesUrl.isEmpty()) {
        const auto link = [](const QString& url, const QString& text) {
            if (url.isEmpty()) {
                return text.toHtmlEscaped();
            }
            return QStringLiteral("<a href='%1'>%2</a>")
                .arg(url.toHtmlEscaped(), text.toHtmlEscaped());
        };
        const auto linkedRow = [&link](const QString& label, const QString& url) {
            return QStringLiteral("<tr><td style='padding-right:14px;color:#666;'>%1"
                                  "</td><td>%2</td></tr>")
                .arg(label.toHtmlEscaped(), link(url, url));
        };
        html += QStringLiteral("<h4 style='margin-bottom:2px;'>%1</h4>")
                    .arg(tr("Project"));
        html += QStringLiteral("<table cellspacing='0' cellpadding='2'>");
        if (!info.licenseName.isEmpty()) {
            html += QStringLiteral("<tr><td style='padding-right:14px;color:#666;'>%1"
                                   "</td><td>%2</td></tr>")
                        .arg(tr("License").toHtmlEscaped(),
                             info.licenseUrl.isEmpty()
                                 ? info.licenseName.toHtmlEscaped()
                                 : link(info.licenseUrl, info.licenseName));
        }
        if (!info.homepageUrl.isEmpty()) {
            html += linkedRow(tr("Project homepage"), info.homepageUrl);
        }
        if (!info.docsUrl.isEmpty()) {
            html += linkedRow(tr("Documentation"), info.docsUrl);
        }
        if (!info.releasesUrl.isEmpty()) {
            html += linkedRow(tr("Updates"), info.releasesUrl);
        }
        html += QStringLiteral("</table>");
    }

    html += QStringLiteral("<h4 style='margin-bottom:2px;'>%1</h4>")
                .arg(tr("IDE build compiler"));
    if (!info.hasCompiler) {
        html += QStringLiteral("<p>%1</p>")
                    .arg(tr("The compiler that built this IDE could not be "
                            "determined."));
        return html;
    }

    QString described = info.compilerName;
    if (!info.compilerVersion.isEmpty()) {
        described = described.isEmpty()
            ? info.compilerVersion
            : QStringLiteral("%1 %2").arg(described, info.compilerVersion);
    }
    if (described.isEmpty()) {
        described = tr("Compiler (no details provided)");
    }

    html += QStringLiteral("<table cellspacing='0' cellpadding='2'>");
    html += row(tr("Compiler"), described);
    html += row(tr("Compiler ABI"),
                info.compilerAbi.isEmpty() ? tr("Unknown") : info.compilerAbi);
    html += row(tr("Compiler version"),
                info.compilerVersion.isEmpty() ? tr("Unknown")
                                               : info.compilerVersion);
    html += row(tr("Target platform"), info.compilerTarget);
    html += row(tr("Path"), info.compilerPath);
    html += QStringLiteral("</table>");

    if (!info.compilerVerboseOutput.isEmpty()) {
        html += QStringLiteral("<h4 style='margin-bottom:2px;'>%1</h4>")
                    .arg((info.compilerProbeTitle.isEmpty()
                              ? tr("Compiler -v output")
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
