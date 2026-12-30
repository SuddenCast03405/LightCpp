// QtSupport — kits, generated-file inputs and .qrc contents.
//
// A qmake project builds in stages: moc turns Q_OBJECT headers into C++,
// uic turns .ui files into headers, rcc turns .qrc into C++. The backend
// already runs qmake and make; what it could not show is *which* of those
// inputs exist, which kit's tools will run, or what a .qrc contains.
//
// Kit discovery is filesystem-based: a kit is a directory with qmake and
// moc next to each other. qmake's own `-query` is more precise, but it needs
// to spawn a process for every candidate, which is the host's job once the
// user picks a kit.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugins::Qt {

struct QtKit {
    QString version;   ///< "6.8.2" when the install path reveals it
    QString binDir;
    QString qmake;
    QString moc;
    QString uic;
    QString rcc;
    QString designer;
};

/// Qt installations found on PATH and in the usual install roots.
[[nodiscard]] QList<QtKit> discoverQtKits();

/// Kit rooted at the directory containing `qmake`, or an empty kit.
[[nodiscard]] QtKit kitForQmake(const QString& qmakePath);

struct QtGeneratedInput {
    QString tool;    ///< "moc" / "uic" / "rcc"
    QString source;  ///< the header/.ui/.qrc
    QString output;  ///< the file the tool produces
};

/// What qmake will generate for this .pro: moc for headers with Q_OBJECT,
/// uic for FORMS entries, rcc for RESOURCES entries.
[[nodiscard]] QList<QtGeneratedInput> generatedInputs(const QString& proPath);

struct QrcResource {
    QString prefix;
    QString file;  ///< path as written in the .qrc
    QString alias;
};

[[nodiscard]] QList<QrcResource> readQrc(const QString& qrcPath);

}  // namespace LightCpp::Plugins::Qt
