#pragma once

#include <QString>

#include <optional>

namespace LightCpp::Project {

/// The repository root containing `directory`, or nullopt when there is none.
///
/// Git itself walks up from the working directory, so a folder nested inside a
/// repository is still "in a repository". The panel uses this answer before
/// `git status` returns, which is what lets it show "Create Repository" right
/// away instead of flashing a repository page.
[[nodiscard]] std::optional<QString>
gitRepositoryRoot(const QString& directory);

}  // namespace LightCpp::Project
