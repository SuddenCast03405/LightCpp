// ClangFormatFormatter — the clang-format command lines `clang-core` supplies.
//
// Before this file the flag construction lived in the IDE
// (LightCppApp/Source/CodeFormatter.cpp): the fact that "C/C++ formatting is
// clang-format run with -style=file" was compiled into the host, which meant
// `clang-core`'s manifest promised formatting it could not deliver. The
// process, the timeout and the undo grouping stay in the host; only the
// question "what command line" moved here.
//
// Kept free of QProcess on purpose: the answers are pure strings, so they can
// be asserted without a clang-format binary and without a running event loop.

#pragma once

#include <QString>
#include <QStringList>

#include "LightCpp/Plugin/LanguageSupport.hpp"

namespace LightCpp::Plugin::ClangCore {

class ClangFormatFormatter : public DocumentFormatter {
public:
    /// Used when the project has no `.clang-format` of its own. Microsoft
    /// braces every block on its own line, which is what this IDE's own
    /// sources use.
    static constexpr const char* kFallbackStyle = "Microsoft";

    ClangFormatFormatter() = default;
    ~ClangFormatFormatter() override = default;

    [[nodiscard]] QString languageId() const override;
    [[nodiscard]] QStringList filePatterns() const override;
    [[nodiscard]] bool isAvailable(const FormatOptions& options) const override;

    [[nodiscard]] FormatCommand
    commandForBuffer(const QString& filePath,
                     const FormatOptions& options) const override;
    [[nodiscard]] FormatCommand
    commandForFile(const QString& filePath,
                   const FormatOptions& options) const override;
    [[nodiscard]] FormatCommand
    commandForRange(const QString& filePath, const FormatRange& range,
                    const FormatOptions& options) const override;
    [[nodiscard]] FormatConfigInfo
    discoverConfig(const QString& filePath) const override;
    [[nodiscard]] bool supportsFormatOnSave() const override;

    /// The executable to run: the settings override when set, else
    /// clang-format found on PATH. Empty when neither exists.
    [[nodiscard]] static QString resolveProgram(const FormatOptions& options);

    /// `-style=file` plus the fallback, shared by both command kinds. Public
    /// so the argument order is assertable without building a command.
    [[nodiscard]] static QStringList baseArguments(const FormatOptions& options);
};

}  // namespace LightCpp::Plugin::ClangCore
