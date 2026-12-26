// BasicProject — what a FreeBASIC source file means to the IDE.
//
// FreeBASIC has no project descriptor of its own: the program's entry file is
// the project. This type parses that file just far enough to name the output,
// count the sources and build the fbc command line. Keeping it separate from
// the QObject plugin makes the decisions testable without loading a DLL.

#pragma once

#include <QString>
#include <QStringList>

#include "LanguageToolSettings.hpp"

namespace LightCpp::Plugin::Basic {

namespace Support = LightCpp::Plugins::Support;

struct BasicProject {
    QString descriptorPath;
    QString projectDir;
    QString entryFile;
    QString name;
    QString outputFile;
    /// Dialect from a `#lang "qb"` directive, if the file carries one.
    QString dialect;
    int sourceCount = 0;
    bool executable = true;

    /// Name-based check used by Open Project.
    [[nodiscard]] static bool canOpen(const QString& path);

    /// Read `path`, fill this object and keep it ready for buildArguments().
    /// Returns false with `error` filled on a read failure.
    [[nodiscard]] bool open(const QString& path, QString* error);

    [[nodiscard]] static QStringList sourceSuffixes();

    /// The fbc command line for `configuration`. Contains the output path, so
    /// Run Project never starts a binary from another profile.
    [[nodiscard]] QStringList
    buildArguments(const Support::LanguageToolSettings& settings,
                   const QString& configuration) const;

private:
    [[nodiscard]] QString relativeEntry() const;
};

}  // namespace LightCpp::Plugin::Basic
