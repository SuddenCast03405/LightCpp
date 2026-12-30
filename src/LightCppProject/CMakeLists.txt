# LightCppProject: everything the IDE knows about a project on disk.
#
# Build configurations, the CMake and Dev-C++ project models, git status
# parsing, and recognising what a directory contains. Qt Core only — no
# widgets — so all of it can be unit-tested without a display, which is the
# point: these are the parts where a wrong answer is silent (a flag table, an
# INI dialect, a porcelain parser, "is this folder a project").
#
# It links LightCppPlugin for one reason: recognising a project folder asks
# the loaded project backends what they can open, rather than carrying a
# suffix table of its own. That is a static-library dependency in one
# direction only — plugins never link the project library.

add_library(LightCppProject STATIC
    Source/BuildConfiguration.cpp
    Source/CMakeListsEditor.cpp
    Source/CMakeProject.cpp
    Source/CompilerDiagnostics.cpp
    Source/DevCppProject.cpp
    Source/DspProject.cpp
    Source/FolderContents.cpp
    Source/GitRepository.cpp
    Source/GitStatus.cpp
    Source/MsvcProject.cpp
    Source/ProjectText.cpp
)

add_library(LightCpp::Project ALIAS LightCppProject)

target_include_directories(LightCppProject PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Include>
    $<INSTALL_INTERFACE:include>
)

target_compile_features(LightCppProject PUBLIC cxx_std_20)

target_link_libraries(LightCppProject
    PUBLIC Qt6::Core
    # .vcxproj/.vcproj are XML: QDomDocument lives in Qt6::Xml.
    PUBLIC Qt6::Xml
    PRIVATE LightCppWarnings
    # .dev descriptors (and the makefiles generated from them) go through the
    # encoding detector/codec: Dev-C++ writes them in the machine's ANSI page.
    PRIVATE LightCppText LightCppCore
    # FolderContents asks the plugin manager which descriptors exist.
    PRIVATE LightCppPlugin
)
