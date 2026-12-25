// BuildSystemTemplates — "New Project" entries for the declarative build
// systems that BuildSystemsBackend can open.
//
// The host writes these files, then opens projectDescriptor through the
// backend above. Keeping the templates next to the backend means a format is
// either openable and creatable here, or absent from both lists — the wizard
// never offers a project the IDE cannot reopen.

#pragma once

#include "LightCpp/Plugin/ProjectTemplateProvider.hpp"

namespace LightCpp::Plugins::BuildSystems {

namespace {

using LightCpp::Plugin::ProjectTemplateDefinition;
using LightCpp::Plugin::ProjectTemplateFile;

ProjectTemplateFile file(const QString& path, const QString& contents)
{
    return ProjectTemplateFile{path, contents};
}

ProjectTemplateDefinition make(const QString& name, const QString& description,
                               const QString& directory,
                               const QString& openAfterCreate,
                               const QString& descriptor,
                               const QVector<ProjectTemplateFile>& files,
                               const QString& language, const QString& icon,
                               const QStringList& tags)
{
    ProjectTemplateDefinition definition;
    definition.name = name;
    definition.description = description;
    definition.suggestedDirectory = directory;
    definition.openAfterCreate = openAfterCreate;
    definition.projectDescriptor = descriptor;
    definition.files = files;
    definition.language = language;
    definition.icon = icon;
    definition.tags = tags;
    return definition;
}

QVector<ProjectTemplateDefinition> buildSystemTemplates()
{
    QVector<ProjectTemplateDefinition> templates;

    templates.append(make(
        QStringLiteral("Maven 应用"),
        QStringLiteral("pom.xml + 一个 Java 主类，用 Maven 构建。"),
        QStringLiteral("maven-app"), QStringLiteral("src/main/java/Main.java"),
        QStringLiteral("pom.xml"),
        {file(QStringLiteral("pom.xml"),
              QStringLiteral(
                  "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                  "<project xmlns=\"http://maven.apache.org/POM/4.0.0\"\n"
                  "         xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\"\n"
                  "         xsi:schemaLocation=\"http://maven.apache.org/POM/4.0.0 "
                  "https://maven.apache.org/xsd/maven-4.0.0.xsd\">\n"
                  "  <modelVersion>4.0.0</modelVersion>\n"
                  "  <groupId>com.example</groupId>\n"
                  "  <artifactId>${PROJECT_NAME}</artifactId>\n"
                  "  <version>1.0.0</version>\n"
                  "  <properties>\n"
                  "    <maven.compiler.release>17</maven.compiler.release>\n"
                  "    <project.build.sourceEncoding>UTF-8</project.build.sourceEncoding>\n"
                  "  </properties>\n"
                  "</project>\n")),
         file(QStringLiteral("src/main/java/Main.java"),
              QStringLiteral("public class Main {\n"
                             "    public static void main(String[] args) {\n"
                             "        System.out.println(\"Hello from "
                             "${PROJECT_NAME}!\");\n"
                             "    }\n"
                             "}\n"))},
        QStringLiteral("Java"), QStringLiteral("console"),
        {QStringLiteral("Console")}));

    templates.append(make(
        QStringLiteral("Gradle 应用"),
        QStringLiteral("build.gradle + settings.gradle + 一个 Java 主类。"),
        QStringLiteral("gradle-app"), QStringLiteral("src/main/java/Main.java"),
        QStringLiteral("build.gradle"),
        {file(QStringLiteral("build.gradle"),
              QStringLiteral("plugins {\n"
                             "    id 'application'\n"
                             "}\n\n"
                             "repositories {\n"
                             "    mavenCentral()\n"
                             "}\n\n"
                             "application {\n"
                             "    mainClass = 'Main'\n"
                             "}\n")),
         file(QStringLiteral("settings.gradle"),
              QStringLiteral("rootProject.name = '${PROJECT_NAME}'\n")),
         file(QStringLiteral("src/main/java/Main.java"),
              QStringLiteral("public class Main {\n"
                             "    public static void main(String[] args) {\n"
                             "        System.out.println(\"Hello from "
                             "${PROJECT_NAME}!\");\n"
                             "    }\n"
                             "}\n"))},
        QStringLiteral("Java"), QStringLiteral("console"),
        {QStringLiteral("Console")}));

    templates.append(make(
        QStringLiteral("Ant 应用"),
        QStringLiteral("build.xml + 一个 Java 主类，用 Ant 编译。"),
        QStringLiteral("ant-app"), QStringLiteral("src/Main.java"),
        QStringLiteral("build.xml"),
        {file(QStringLiteral("build.xml"),
              QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                             "<project name=\"${PROJECT_NAME}\" default=\"compile\">\n"
                             "  <target name=\"compile\">\n"
                             "    <mkdir dir=\"build/classes\"/>\n"
                             "    <javac srcdir=\"src\" destdir=\"build/classes\"/>\n"
                             "  </target>\n"
                             "</project>\n")),
         file(QStringLiteral("src/Main.java"),
              QStringLiteral("public class Main {\n"
                             "    public static void main(String[] args) {\n"
                             "        System.out.println(\"Hello from "
                             "${PROJECT_NAME}!\");\n"
                             "    }\n"
                             "}\n"))},
        QStringLiteral("Java"), QStringLiteral("console"),
        {QStringLiteral("Console")}));

    templates.append(make(
        QStringLiteral("npm 应用"),
        QStringLiteral("package.json + index.js，用 npm 运行和检查。"),
        QStringLiteral("npm-app"), QStringLiteral("index.js"),
        QStringLiteral("package.json"),
        {file(QStringLiteral("package.json"),
              QStringLiteral("{\n"
                             "  \"name\": \"${PROJECT_NAME}\",\n"
                             "  \"version\": \"1.0.0\",\n"
                             "  \"private\": true,\n"
                             "  \"scripts\": {\n"
                             "    \"build\": \"node --check index.js\",\n"
                             "    \"start\": \"node index.js\"\n"
                             "  }\n"
                             "}\n")),
         file(QStringLiteral("index.js"),
              QStringLiteral("console.log('Hello from ${PROJECT_NAME}!');\n"))},
        QStringLiteral("JavaScript"), QStringLiteral("console"),
        {QStringLiteral("Console")}));

    templates.append(make(
        QStringLiteral("TypeScript 应用"),
        QStringLiteral("package.json + tsconfig.json + src/index.ts。"),
        QStringLiteral("ts-app"), QStringLiteral("src/index.ts"),
        QStringLiteral("tsconfig.json"),
        {file(QStringLiteral("package.json"),
              QStringLiteral("{\n"
                             "  \"name\": \"${PROJECT_NAME}\",\n"
                             "  \"version\": \"1.0.0\",\n"
                             "  \"private\": true,\n"
                             "  \"scripts\": {\n"
                             "    \"build\": \"tsc\",\n"
                             "    \"start\": \"node dist/index.js\"\n"
                             "  },\n"
                             "  \"devDependencies\": {\n"
                             "    \"typescript\": \"^5.4.0\"\n"
                             "  }\n"
                             "}\n")),
         file(QStringLiteral("tsconfig.json"),
              QStringLiteral("{\n"
                             "  \"compilerOptions\": {\n"
                             "    \"target\": \"ES2022\",\n"
                             "    \"module\": \"CommonJS\",\n"
                             "    \"moduleResolution\": \"Node\",\n"
                             "    \"outDir\": \"dist\",\n"
                             "    \"strict\": true,\n"
                             "    \"skipLibCheck\": true\n"
                             "  },\n"
                             "  \"include\": [\"src\"]\n"
                             "}\n")),
         file(QStringLiteral("src/index.ts"),
              QStringLiteral("console.log('Hello from ${PROJECT_NAME}!');\n"))},
        QStringLiteral("TypeScript"), QStringLiteral("console"),
        {QStringLiteral("Console")}));

    templates.append(make(
        QStringLiteral("Vite 应用"),
        QStringLiteral("package.json + index.html + src/main.js，用 Vite 构建。"),
        QStringLiteral("vite-app"), QStringLiteral("src/main.js"),
        QStringLiteral("vite.config.js"),
        {file(QStringLiteral("package.json"),
              QStringLiteral("{\n"
                             "  \"name\": \"${PROJECT_NAME}\",\n"
                             "  \"version\": \"1.0.0\",\n"
                             "  \"private\": true,\n"
                             "  \"type\": \"module\",\n"
                             "  \"scripts\": {\n"
                             "    \"dev\": \"vite\",\n"
                             "    \"build\": \"vite build\"\n"
                             "  },\n"
                             "  \"devDependencies\": {\n"
                             "    \"vite\": \"^5.0.0\"\n"
                             "  }\n"
                             "}\n")),
         file(QStringLiteral("index.html"),
              QStringLiteral("<!doctype html>\n"
                             "<html lang=\"en\">\n"
                             "  <head>\n"
                             "    <meta charset=\"UTF-8\"/>\n"
                             "    <title>${PROJECT_NAME}</title>\n"
                             "  </head>\n"
                             "  <body>\n"
                             "    <div id=\"app\"></div>\n"
                             "    <script type=\"module\" src=\"/src/main.js\"></script>\n"
                             "  </body>\n"
                             "</html>\n")),
         file(QStringLiteral("src/main.js"),
              QStringLiteral("document.querySelector('#app').textContent =\n"
                             "    'Hello from ${PROJECT_NAME}!';\n")),
         file(QStringLiteral("vite.config.js"),
              QStringLiteral("import { defineConfig } from 'vite';\n\n"
                             "export default defineConfig({});\n"))},
        QStringLiteral("JavaScript"), QStringLiteral("console"),
        {QStringLiteral("Web")}));

    templates.append(make(
        QStringLiteral("Webpack 应用"),
        QStringLiteral("package.json + webpack.config.js + src/index.js。"),
        QStringLiteral("webpack-app"), QStringLiteral("src/index.js"),
        QStringLiteral("webpack.config.js"),
        {file(QStringLiteral("package.json"),
              QStringLiteral("{\n"
                             "  \"name\": \"${PROJECT_NAME}\",\n"
                             "  \"version\": \"1.0.0\",\n"
                             "  \"private\": true,\n"
                             "  \"scripts\": {\n"
                             "    \"build\": \"webpack --mode production\"\n"
                             "  },\n"
                             "  \"devDependencies\": {\n"
                             "    \"webpack\": \"^5.0.0\",\n"
                             "    \"webpack-cli\": \"^5.0.0\"\n"
                             "  }\n"
                             "}\n")),
         file(QStringLiteral("webpack.config.js"),
              QStringLiteral("const path = require('path');\n\n"
                             "module.exports = {\n"
                             "    entry: './src/index.js',\n"
                             "    output: {\n"
                             "        path: path.resolve(__dirname, 'dist'),\n"
                             "        filename: 'bundle.js'\n"
                             "    }\n"
                             "};\n")),
         file(QStringLiteral("src/index.js"),
              QStringLiteral("console.log('Hello from ${PROJECT_NAME}!');\n"))},
        QStringLiteral("JavaScript"), QStringLiteral("console"),
        {QStringLiteral("Web")}));

    templates.append(make(
        QStringLiteral("HTML 站点"),
        QStringLiteral("index.html + styles.css + main.js，静态站点。"),
        QStringLiteral("html-site"), QStringLiteral("index.html"),
        QStringLiteral("index.html"),
        {file(QStringLiteral("index.html"),
              QStringLiteral("<!doctype html>\n"
                             "<html lang=\"en\">\n"
                             "  <head>\n"
                             "    <meta charset=\"UTF-8\"/>\n"
                             "    <meta name=\"viewport\" content=\"width=device-width, initial-scale=1\"/>\n"
                             "    <title>${PROJECT_NAME}</title>\n"
                             "    <link rel=\"stylesheet\" href=\"styles.css\"/>\n"
                             "  </head>\n"
                             "  <body>\n"
                             "    <main id=\"app\">Hello from ${PROJECT_NAME}!</main>\n"
                             "    <script src=\"main.js\"></script>\n"
                             "  </body>\n"
                             "</html>\n")),
         file(QStringLiteral("styles.css"),
              QStringLiteral("body {\n"
                             "    font-family: system-ui, sans-serif;\n"
                             "    margin: 2rem;\n"
                             "}\n")),
         file(QStringLiteral("main.js"),
              QStringLiteral("console.log('Hello from ${PROJECT_NAME}!');\n"))},
        QStringLiteral("HTML"), QStringLiteral("console"),
        {QStringLiteral("Web")}));

    templates.append(make(
        QStringLiteral("Make 应用"),
        QStringLiteral("Makefile + main.c，用 make 构建 C 程序。"),
        QStringLiteral("make-app"), QStringLiteral("main.c"),
        QStringLiteral("Makefile"),
        {file(QStringLiteral("Makefile"),
              QStringLiteral("CC ?= cc\n"
                             "CFLAGS ?= -std=c17 -Wall -Wextra\n\n"
                             "all: ${PROJECT_NAME}\n\n"
                             "${PROJECT_NAME}: main.c\n"
                             "\t$(CC) $(CFLAGS) -o $@ $<\n\n"
                             "clean:\n"
                             "\trm -f ${PROJECT_NAME}\n")),
         file(QStringLiteral("main.c"),
              QStringLiteral("#include <stdio.h>\n\n"
                             "int main(void)\n{\n"
                             "    printf(\"Hello from ${PROJECT_NAME}!\\n\");\n"
                             "    return 0;\n"
                             "}\n"))},
        QStringLiteral("C"), QStringLiteral("console"),
        {QStringLiteral("Console")}));

    templates.append(make(
        QStringLiteral("Meson 应用"),
        QStringLiteral("meson.build + main.c，用 Meson/Ninja 构建 C 程序。"),
        QStringLiteral("meson-app"), QStringLiteral("main.c"),
        QStringLiteral("meson.build"),
        {file(QStringLiteral("meson.build"),
              QStringLiteral("project('${PROJECT_NAME}', 'c')\n\n"
                             "executable('${PROJECT_NAME}', 'main.c')\n")),
         file(QStringLiteral("main.c"),
              QStringLiteral("#include <stdio.h>\n\n"
                             "int main(void)\n{\n"
                             "    printf(\"Hello from ${PROJECT_NAME}!\\n\");\n"
                             "    return 0;\n"
                             "}\n"))},
        QStringLiteral("C"), QStringLiteral("console"),
        {QStringLiteral("Console")}));

    return templates;
}

}  // namespace

}  // namespace LightCpp::Plugins::BuildSystems
