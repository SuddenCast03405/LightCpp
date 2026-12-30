// Tests for the three C/C++ assistance modules cpp-base owns: semantic
// classification, header/source switching, and missing-include suggestions.

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QTemporaryDir>

#include "CppIncludeAssistant.hpp"
#include "CppSemanticClassifier.hpp"
#include "CppSourceSwitch.hpp"

namespace Semantic = LightCpp::Plugin::CppBase::Semantic;
namespace SourceSwitch = LightCpp::Plugin::CppBase::SourceSwitch;
namespace IncludeAssistant = LightCpp::Plugin::CppBase::IncludeAssistant;

namespace {

QStringList classifiedTexts(const QString& line,
                            Semantic::Kind kind,
                            Semantic::Context* context = nullptr)
{
    Semantic::Context local;
    Semantic::Context input = context != nullptr ? *context : local;
    const QList<Semantic::Span> spans =
        Semantic::classifyLine(line, input,
                               context != nullptr ? context : &local);
    QStringList texts;
    for (const Semantic::Span& span : spans) {
        if (span.kind == kind) {
            texts.append(line.mid(span.start, span.length));
        }
    }
    return texts;
}

void writeFile(const QString& path, const QByteArray& contents = {})
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(contents);
}

}  // namespace

TEST(CppSemanticClassifier, DefinesAndUsesMacros)
{
    EXPECT_EQ(classifiedTexts(QStringLiteral("#define MAX_SIZE 10"),
                              Semantic::Kind::Macro),
              QStringList{QStringLiteral("MAX_SIZE")});
    EXPECT_EQ(classifiedTexts(QStringLiteral("if (MAX_SIZE > 0) {"),
                              Semantic::Kind::Macro),
              QStringList{QStringLiteral("MAX_SIZE")});
}

TEST(CppSemanticClassifier, MacroInsideLiteralOrCommentIsNotAClassification)
{
    EXPECT_TRUE(classifiedTexts(QStringLiteral("const char* s = \"MAX_SIZE\";"),
                                Semantic::Kind::Macro)
                    .isEmpty());
    EXPECT_TRUE(classifiedTexts(QStringLiteral("// MAX_SIZE is used here"),
                                Semantic::Kind::Macro)
                    .isEmpty());
}

TEST(CppSemanticClassifier, StandardNamespaceAndLibraryType)
{
    EXPECT_EQ(classifiedTexts(QStringLiteral("std::vector<int> v;"),
                              Semantic::Kind::Namespace),
              QStringList{QStringLiteral("std")});
    EXPECT_EQ(classifiedTexts(QStringLiteral("std::vector<int> v;"),
                              Semantic::Kind::Type),
              QStringList{QStringLiteral("vector")});
}

TEST(CppSemanticClassifier, NamespaceDeclarationNamesEveryPart)
{
    const QStringList names =
        classifiedTexts(QStringLiteral("namespace foo::bar {"),
                        Semantic::Kind::Namespace);
    EXPECT_EQ(names, (QStringList{QStringLiteral("foo"), QStringLiteral("bar")}));
}

TEST(CppSemanticClassifier, StructAndClassDeclareTypes)
{
    EXPECT_EQ(classifiedTexts(QStringLiteral("struct Point {"),
                              Semantic::Kind::Type),
              QStringList{QStringLiteral("Point")});
    EXPECT_EQ(classifiedTexts(QStringLiteral("class Widget final {"),
                              Semantic::Kind::Type),
              QStringList{QStringLiteral("Widget")});
}

TEST(CppSemanticClassifier, MemberAccessAndMemberNaming)
{
    EXPECT_EQ(classifiedTexts(QStringLiteral("p->member = 1;"),
                              Semantic::Kind::Member),
              QStringList{QStringLiteral("member")});
    EXPECT_EQ(classifiedTexts(QStringLiteral("object.field = 1;"),
                              Semantic::Kind::Member),
              QStringList{QStringLiteral("field")});
    EXPECT_EQ(classifiedTexts(QStringLiteral("m_value = 2;"),
                              Semantic::Kind::Member),
              QStringList{QStringLiteral("m_value")});
}

TEST(CppSemanticClassifier, AutoIntroducesALocal)
{
    EXPECT_EQ(classifiedTexts(QStringLiteral("auto count = 0;"),
                              Semantic::Kind::Local),
              QStringList{QStringLiteral("count")});
}

TEST(CppSemanticClassifier, EnumBodyEnumeratorsOnOneLine)
{
    const QStringList names =
        classifiedTexts(QStringLiteral("enum Color { Red, Green };"),
                        Semantic::Kind::Enumerator);
    EXPECT_EQ(names, (QStringList{QStringLiteral("Red"),
                                  QStringLiteral("Green")}));
}

TEST(CppSemanticClassifier, MultiLineEnumCarriesState)
{
    Semantic::Context context;
    classifiedTexts(QStringLiteral("enum Color {"), Semantic::Kind::Enumerator,
                    &context);
    EXPECT_TRUE(context.inEnum());
    EXPECT_EQ(classifiedTexts(QStringLiteral("    Red,"),
                              Semantic::Kind::Enumerator, &context),
              QStringList{QStringLiteral("Red")});
    classifiedTexts(QStringLiteral("};"), Semantic::Kind::Enumerator, &context);
    EXPECT_FALSE(context.inEnum());
}

TEST(CppSemanticClassifier, KeywordsAndBuiltinsStayOut)
{
    EXPECT_TRUE(classifiedTexts(QStringLiteral("class Foo;"),
                                Semantic::Kind::Macro)
                    .isEmpty());
    EXPECT_TRUE(classifiedTexts(QStringLiteral("int value = 0;"),
                                Semantic::Kind::Type)
                    .isEmpty());
}

TEST(CppSourceSwitch, FindsTheSameDirectoryCounterpart)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString header = dir.filePath(QStringLiteral("math.h"));
    const QString source = dir.filePath(QStringLiteral("math.cpp"));
    writeFile(header);
    writeFile(source);

    EXPECT_EQ(SourceSwitch::preferredCounterpart(header),
              QFileInfo(source).absoluteFilePath());
    EXPECT_EQ(SourceSwitch::preferredCounterpart(source),
              QFileInfo(header).absoluteFilePath());
}

TEST(CppSourceSwitch, FindsTheMirroredCounterpartBelowIncludeAndSrc)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString header =
        dir.filePath(QStringLiteral("include/math/matrix.hpp"));
    const QString source = dir.filePath(QStringLiteral("src/math/matrix.cpp"));
    writeFile(header);
    writeFile(source);

    EXPECT_EQ(SourceSwitch::preferredCounterpart(header),
              QFileInfo(source).absoluteFilePath());
    EXPECT_EQ(SourceSwitch::preferredCounterpart(source),
              QFileInfo(header).absoluteFilePath());
}

TEST(CppSourceSwitch, NonCppFilesHaveNoCounterpart)
{
    EXPECT_TRUE(SourceSwitch::candidatePaths(QStringLiteral("/tmp/readme.md"))
                    .isEmpty());
    EXPECT_FALSE(SourceSwitch::isHeaderPath(QStringLiteral("a.txt")));
    EXPECT_TRUE(SourceSwitch::isSourcePath(QStringLiteral("a.cxx")));
}

TEST(CppIncludeAssistant, SuggestsHeadersForUsedSymbols)
{
    const QString text =
        QStringLiteral("#include <string>\n"
                       "\n"
                       "std::string name;\n"
                       "std::vector<int> values;\n");
    const QList<IncludeAssistant::Suggestion> suggestions =
        IncludeAssistant::missingIncludes(text);
    ASSERT_EQ(suggestions.size(), 1);
    EXPECT_EQ(suggestions.first().header, QStringLiteral("<vector>"));
    EXPECT_EQ(suggestions.first().symbol, QStringLiteral("std::vector"));
}

TEST(CppIncludeAssistant, AlreadyIncludedHeadersAreNotSuggested)
{
    const QString text = QStringLiteral("#include <vector>\n"
                                        "std::vector<int> values;\n");
    EXPECT_TRUE(IncludeAssistant::missingIncludes(text).isEmpty());
}

TEST(CppIncludeAssistant, CommentsAndStringsDoNotTriggerSuggestions)
{
    const QString text = QStringLiteral("// std::vector is mentioned here\n"
                                        "const char* s = \"std::vector\";\n");
    EXPECT_TRUE(IncludeAssistant::missingIncludes(text).isEmpty());
}

TEST(CppIncludeAssistant, InsertsAfterTheLastInclude)
{
    const QString text = QStringLiteral("#pragma once\n"
                                        "#include <string>\n"
                                        "\n"
                                        "std::vector<int> values;\n");
    EXPECT_EQ(IncludeAssistant::insertionLine(text), 1);
    const QString updated =
        IncludeAssistant::applyInclude(text, QStringLiteral("<vector>"));
    EXPECT_TRUE(updated.contains(
        QStringLiteral("#include <string>\n#include <vector>\n")));
}

TEST(CppIncludeAssistant, PreservesCrlfLineEndings)
{
    const QString text =
        QStringLiteral("#include <string>\r\n\r\nstd::vector<int> v;\r\n");
    const QString updated =
        IncludeAssistant::applyInclude(text, QStringLiteral("<vector>"));
    EXPECT_TRUE(updated.contains(QStringLiteral("#include <vector>\r\n")));
    EXPECT_FALSE(updated.contains(QStringLiteral("\n\n#")));
}

TEST(CppIncludeAssistant, ApplyIncludeIsIdempotent)
{
    const QString text = QStringLiteral("std::vector<int> v;\n");
    const QString once =
        IncludeAssistant::applyInclude(text, QStringLiteral("<vector>"));
    const QString twice =
        IncludeAssistant::applyInclude(once, QStringLiteral("<vector>"));
    EXPECT_EQ(once, twice);
}
