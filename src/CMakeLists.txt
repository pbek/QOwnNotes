cmake_minimum_required(VERSION 3.10)
project(QOwnNotes)

# Use modern compatibility policies for unmodified third-party submodules on
# CMake 4+, without overriding a higher minimum supplied by the caller.
if(NOT DEFINED CMAKE_POLICY_VERSION_MINIMUM OR CMAKE_POLICY_VERSION_MINIMUM
                                               VERSION_LESS 3.10)
  set(CMAKE_POLICY_VERSION_MINIMUM 3.10)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

list(APPEND CMAKE_MODULE_PATH ${CMAKE_SOURCE_DIR}/cmake)

# BEGIN options
option(QON_QT6_BUILD "Build QOwnNotes with Qt6" OFF)
option(QON_KDE_INTEGRATION "Build with optional KDE Frameworks 6 integration"
       OFF)
option(DEV_MODE "Build QOwnNotes in developer mode" OFF)
option(LANGUAGETOOL_ENABLED "Build with LanguageTool support" ON)
option(HARPER_ENABLED "Build with Harper grammar checker support" ON)

option(BUILD_WITH_LIBGIT2 "Build using system installed libgit2 library" OFF)
option(BUILD_WITH_BUNDLED_LIBGIT2 "Build a pinned static libgit2 for releases"
       OFF)
option(QON_MACOS_BUNDLE "Build a macOS application bundle for deployment" OFF)
option(BUILD_WITH_ASPELL "Build with aspell support" OFF)
# END options

if(QON_KDE_INTEGRATION)
  if(NOT QON_QT6_BUILD)
    message(FATAL_ERROR "QON_KDE_INTEGRATION requires QON_QT6_BUILD=ON")
  endif()
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(
      WARNING
        "KDE integration is currently supported only on Linux; disabling it")
    set(QON_KDE_INTEGRATION OFF)
  endif()
endif()

if(QON_QT6_BUILD)
  set(QT_VERSION_MAJOR 6)
  set(QT_DEFAULT_MAJOR_VERSION 6)
else()
  set(QT_VERSION_MAJOR 5)
endif()

# Reject unsupported Qt 5 versions before configuring bundled libraries.
if(NOT QON_QT6_BUILD)
  find_package(Qt5 5.13 REQUIRED COMPONENTS Core)
endif()

# put the QOwnNotes.exe in build directory
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

# for intellisence
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# include some Botan settings
add_subdirectory(libraries/botan)
# include sonnet core directory, required for building plugins
include_directories(libraries/sonnet/src/core)
# some hunspell settings for windows
include(libraries/sonnet/src/plugins/hunspell/hunspell/CMakeLists.txt)

if(BUILD_WITH_BUNDLED_LIBGIT2)
  include(cmake/BundledLibGit2.cmake)
  set(QON_LIBGIT2_TARGET libgit2package)
elseif(BUILD_WITH_LIBGIT2)
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(LIBGIT2 REQUIRED IMPORTED_TARGET libgit2)
  set(QON_LIBGIT2_TARGET PkgConfig::LIBGIT2)
endif()

if(BUILD_WITH_ASPELL)
  find_path(ASPELL_INCLUDE_DIR aspell.h)
  find_library(ASPELL_LIBRARIES aspell)
  if(NOT ASPELL_INCLUDE_DIR OR NOT ASPELL_LIBRARIES)
    message(
      FATAL_ERROR
        "aspell library or headers not found. Please install aspell-devel "
        "or libaspell-dev.")
  endif()
  include_directories(${ASPELL_INCLUDE_DIR})
endif()

add_executable(QOwnNotes "")

if(APPLE AND QON_MACOS_BUNDLE)
  file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/version.h" QON_VERSION_LINE)
  string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" QON_VERSION
               "${QON_VERSION_LINE}")
  set_target_properties(
    QOwnNotes
    PROPERTIES MACOSX_BUNDLE TRUE
               MACOSX_BUNDLE_GUI_IDENTIFIER com.PBE.QOwnNotes
               MACOSX_BUNDLE_BUNDLE_NAME QOwnNotes
               MACOSX_BUNDLE_BUNDLE_VERSION "${QON_VERSION}"
               MACOSX_BUNDLE_SHORT_VERSION_STRING "${QON_VERSION}"
               MACOSX_BUNDLE_ICON_FILE QOwnNotes.icns)
  target_sources(QOwnNotes PRIVATE QOwnNotes.icns)
  set_source_files_properties(QOwnNotes.icns PROPERTIES MACOSX_PACKAGE_LOCATION
                                                        Resources)
elseif(WIN32)
  set_target_properties(QOwnNotes PROPERTIES WIN32_EXECUTABLE TRUE)
  target_sources(QOwnNotes PRIVATE QOwnNotes.rc)
endif()

if(QON_KDE_INTEGRATION)
  find_package(ECM 6.0 REQUIRED NO_MODULE)
  list(APPEND CMAKE_MODULE_PATH ${ECM_FIND_MODULE_DIR})
  find_package(
    KF6 6.0 REQUIRED
    COMPONENTS ColorScheme
               CoreAddons
               Crash
               GlobalAccel
               Notifications
               Purpose
               WindowSystem)
  # Part of Plasma rather than KDE Frameworks, so its version follows Plasma
  find_package(PlasmaActivities 6.0 REQUIRED)
  target_compile_definitions(QOwnNotes PRIVATE QON_KDE_INTEGRATION)
  target_link_libraries(
    QOwnNotes
    PRIVATE KF6::ColorScheme
            KF6::CoreAddons
            KF6::Crash
            KF6::GlobalAccel
            KF6::Notifications
            KF6::PurposeWidgets
            KF6::WindowSystem
            Plasma::Activities)
  target_sources(
    QOwnNotes
    PRIVATE services/kdecolorschemeservice.cpp
            services/kdecolorschemeservice.h
            services/kdeglobalshortcutmanager.cpp
            services/kdeglobalshortcutmanager.h
            services/kdesharemenu.cpp
            services/kdesharemenu.h
            services/plasmaactivitieslibrary.cpp
            services/plasmaactivitieslibrary.h
            kde/kde.qrc)
endif()

if(QON_LIBGIT2_TARGET)
  target_compile_definitions(QOwnNotes PUBLIC USE_LIBGIT2)
  target_link_libraries(QOwnNotes PRIVATE ${QON_LIBGIT2_TARGET})
endif()

if(BUILD_WITH_ASPELL)
  target_compile_definitions(QOwnNotes PUBLIC ASPELL_ENABLED)
  target_link_libraries(QOwnNotes PRIVATE ${ASPELL_LIBRARIES})
endif()

if(LANGUAGETOOL_ENABLED)
  target_compile_definitions(QOwnNotes PUBLIC LANGUAGETOOL_ENABLED)
endif()

if(HARPER_ENABLED)
  target_compile_definitions(QOwnNotes PUBLIC HARPER_ENABLED)
endif()

if(CMAKE_BUILD_TYPE MATCHES Debug)
  message("Debug build configuration detected")
  add_definitions(-DQT_DEBUG)
else()
  message("Non-debug build configuration detected")
endif()

set_target_properties(
  QOwnNotes
  PROPERTIES CXX_STANDARD 11
             CXX_STANDARD_REQUIRED ON
             AUTOMOC ON
             AUTOUIC ON
             AUTORCC ON
             AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}")

if(UNIX AND DEV_MODE)
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(
      QOwnNotes
      PRIVATE -Wall -Wextra -pedantic -Wno-gnu-zero-variadic-macro-arguments
              -Wno-error=deprecated-declarations)
  else()
    target_compile_options(QOwnNotes PRIVATE -Wall -Wextra -pedantic
                                             -Wno-error=deprecated-declarations)
  endif()

  # enable werror on linux
  if(NOT APPLE)
    message("Werror enabled on linux")
    target_compile_options(QOwnNotes PRIVATE -Werror)

    # Older Qt headers trigger this warning introduced in GCC 14
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION
                                                VERSION_GREATER_EQUAL 14)
      target_compile_options(QOwnNotes PRIVATE -Wno-error=template-id-cdtor)
    endif()

    # Qt5's QSharedPointer placement delete triggers a false positive in GCC 11+
    if(NOT QON_QT6_BUILD
       AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU"
       AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 11)
      target_compile_options(QOwnNotes PRIVATE -Wno-error=mismatched-new-delete)
    endif()
  endif()
endif()

target_include_directories(QOwnNotes PRIVATE ${CMAKE_CURRENT_LIST_DIR}
                                             ${CMAKE_CURRENT_BINARY_DIR})

# Disable shared library building of libraries
set(BUILD_SHARED_LIBS OFF)
# QHotKey library Disable building tests inside QHotKey library
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
set(BUILD_WITH_QT6 ${QON_QT6_BUILD})
set(BUILD_TRANSLATIONS
    OFF
    CACHE BOOL "" FORCE)
set(BUILD_TEST_APPLICATION
    OFF
    CACHE BOOL "" FORCE)
set(BUILD_QTQUICK_DEMO
    OFF
    CACHE BOOL "" FORCE)
if(QON_QT6_BUILD)
  set(BUILD_WITH_QT5
      OFF
      CACHE BOOL "" FORCE)
else()
  set(BUILD_WITH_QT5
      ON
      CACHE BOOL "" FORCE)
endif()
set(BUILD_TESTING
    OFF
    CACHE BOOL "" FORCE)

find_package(PkgConfig QUIET)
if(PKG_CONFIG_FOUND)
  pkg_check_modules(LIBSECRET libsecret-1)
endif()
set(LIBSECRET_SUPPORT
    ${LIBSECRET_FOUND}
    CACHE BOOL "" FORCE)
add_subdirectory(libraries/qtkeychain EXCLUDE_FROM_ALL)
if(QT_VERSION_MAJOR EQUAL 5 AND Qt5Core_VERSION VERSION_LESS 5.15.0)
  # qtkeychain references QDataStream::Qt_5_15, which is unavailable in legacy
  # Qt 5 builds.
  target_compile_definitions(qt5keychain PRIVATE Qt_5_15=Qt_5_0)
endif()

set(QHOTKEY_EXAMPLES OFF)
add_subdirectory(libraries/qhotkey EXCLUDE_FROM_ALL)

# FakeVim library
set(CREATE_STATIC_LIBRARY ON)
if(MSVC)
  add_compile_definitions(FAKEVIM_STATIC_DEFINE QTCREATOR_UTILS_STATIC_LIB)
endif()
add_subdirectory(libraries/fakevim EXCLUDE_FROM_ALL)
add_subdirectory(libraries/diff_match_patch EXCLUDE_FROM_ALL)

option(USE_QLITEHTML "Build using QLiteHtml for preview" ON)
# QLiteHtml requires Qt 6+
if(USE_QLITEHTML AND QT_VERSION_MAJOR LESS 6)
  message(WARNING "QLiteHtml requires Qt 6+, disabling USE_QLITEHTML")
  set(USE_QLITEHTML OFF)
endif()
if(USE_QLITEHTML)
  add_definitions(-DUSE_QLITEHTML=1)
  # Build qlitehtml as a static library by default to avoid shared library
  # issues
  if(NOT QLITEHTML_LIBRARY_TYPE)
    set(QLITEHTML_LIBRARY_TYPE STATIC)
  endif()
  # QOwnNotes relies on the bundled litehtml sources.
  set(CMAKE_DISABLE_FIND_PACKAGE_litehtml ON)
  add_subdirectory(libraries/qlitehtml EXCLUDE_FROM_ALL)
endif()

message("Using Qt version ${QT_VERSION_MAJOR}")
set(QT_NO_CREATE_VERSIONLESS_FUNCTIONS ON)

find_package(
  Qt${QT_VERSION_MAJOR}
  COMPONENTS
  REQUIRED
  LinguistTools
  Core
  Widgets
  Gui
  Sql
  Svg
  Network
  Xml
  PrintSupport
  WebSockets
  Qml
  Concurrent)

add_subdirectory(libraries/jkqtmathtext EXCLUDE_FROM_ALL)
target_link_libraries(QOwnNotes PRIVATE qon_mathtext)

if(QON_QT6_BUILD)
  find_package(Qt6 REQUIRED COMPONENTS Quick)
  target_link_libraries(QOwnNotes PRIVATE Qt6::Quick)
endif()

find_program(CCACHE_FOUND ccache)

if(CCACHE_FOUND)
  message(STATUS "ccache found")
  set_property(GLOBAL PROPERTY RULE_LAUNCH_COMPILE ccache)
  set_property(GLOBAL PROPERTY RULE_LAUNCH_LINK ccache)
endif(CCACHE_FOUND)

set(RESOURCE_FILES
    breeze-qownnotes.qrc
    breeze-dark-qownnotes.qrc
    qownnotes.qrc
    demonotes.qrc
    images.qrc
    texts.qrc
    configurations.qrc
    libraries/qmarkdowntextedit/media.qrc
    libraries/qdarkstyle/style.qrc
    libraries/qkeysequencewidget/qkeysequencewidget/qkeysequencewidget.qrc)

set(SOURCE_FILES
    dialogs/welcomedialog.cpp
    dialogs/welcomedialog.h
    dialogs/welcomedialog.ui
    dialogs/issueassistantdialog.cpp
    dialogs/issueassistantdialog.h
    dialogs/issueassistantdialog.ui
    dialogs/aboutdialog.cpp
    dialogs/aboutdialog.h
    dialogs/aboutdialog.ui
    dialogs/linkdialog.cpp
    dialogs/linkdialog.h
    dialogs/linkdialog.ui
    dialogs/notediffdialog.cpp
    dialogs/notediffdialog.h
    dialogs/notediffdialog.ui
    dialogs/textdiffdialog.cpp
    dialogs/textdiffdialog.h
    dialogs/textdiffdialog.ui
    dialogs/settingsdialog.cpp
    dialogs/settingsdialog.h
    dialogs/settingsdialog.ui
    dialogs/tododialog.cpp
    dialogs/tododialog.h
    dialogs/tododialog.ui
    dialogs/trashdialog.cpp
    dialogs/trashdialog.h
    dialogs/trashdialog.ui
    dialogs/localtrashdialog.cpp
    dialogs/localtrashdialog.h
    dialogs/localtrashdialog.ui
    dialogs/nextclouddeckdialog.cpp
    dialogs/nextclouddeckdialog.h
    dialogs/nextclouddeckdialog.ui
    dialogs/updatedialog.cpp
    dialogs/updatedialog.h
    dialogs/updatedialog.ui
    dialogs/versiondialog.cpp
    dialogs/versiondialog.h
    dialogs/versiondialog.ui
    dialogs/passworddialog.cpp
    dialogs/passworddialog.h
    dialogs/passworddialog.ui
    dialogs/masterdialog.cpp
    dialogs/masterdialog.h
    dialogs/tagadddialog.cpp
    dialogs/tagadddialog.h
    dialogs/tagadddialog.ui
    dialogs/newnotedialog.cpp
    dialogs/newnotedialog.h
    dialogs/newnotedialog.ui
    dialogs/sharedialog.cpp
    dialogs/sharedialog.h
    dialogs/sharedialog.ui
    dialogs/evernoteimportdialog.cpp
    dialogs/evernoteimportdialog.h
    dialogs/evernoteimportdialog.ui
    dialogs/joplinimportdialog.cpp
    dialogs/joplinimportdialog.h
    dialogs/joplinimportdialog.ui
    dialogs/serverbookmarksimportdialog.cpp
    dialogs/serverbookmarksimportdialog.h
    dialogs/serverbookmarksimportdialog.ui
    dialogs/storedimagesdialog.cpp
    dialogs/storedimagesdialog.h
    dialogs/storedimagesdialog.ui
    dialogs/storedattachmentsdialog.cpp
    dialogs/storedattachmentsdialog.h
    dialogs/storedattachmentsdialog.ui
    dialogs/scripteditordialog.cpp
    dialogs/scripteditordialog.h
    dialogs/scriptrepositorydialog.cpp
    dialogs/scriptrepositorydialog.h
    dialogs/scriptrepositorydialog.ui
    dialogs/dictionarymanagerdialog.cpp
    dialogs/dictionarymanagerdialog.h
    dialogs/dictionarymanagerdialog.ui
    dialogs/actiondialog.cpp
    dialogs/actiondialog.h
    dialogs/actiondialog.ui
    dialogs/calloutdialog.cpp
    dialogs/calloutdialog.h
    dialogs/calloutdialog.ui
    dialogs/tabledialog.cpp
    dialogs/tabledialog.h
    dialogs/tabledialog.ui
    dialogs/markdowntabledialog.cpp
    dialogs/markdowntabledialog.h
    dialogs/markdowntabledialog.ui
    dialogs/notedialog.cpp
    dialogs/notedialog.h
    dialogs/notedialog.ui
    dialogs/notebookmarkdialog.cpp
    dialogs/notebookmarkdialog.h
    dialogs/notebookmarkdialog.ui
    dialogs/websockettokendialog.cpp
    dialogs/websockettokendialog.h
    dialogs/websockettokendialog.ui
    dialogs/imagedialog.cpp
    dialogs/imagedialog.h
    dialogs/imagedialog.ui
    dialogs/commandbar.cpp
    dialogs/commandbar.h
    dialogs/quickopennotedialog.cpp
    dialogs/quickopennotedialog.h
    dialogs/attachmentdialog.cpp
    dialogs/attachmentdialog.h
    dialogs/attachmentdialog.ui
    dialogs/filedialog.cpp
    dialogs/filedialog.h
    models/commandmodel.cpp
    models/commandmodel.h
    entities/calendaritem.cpp
    entities/calendaritem.h
    entities/note.cpp
    entities/note.h
    entities/trashitem.cpp
    entities/trashitem.h
    entities/notesubfolder.cpp
    entities/notesubfolder.h
    entities/notehistory.cpp
    entities/notehistory.h
    entities/notefolder.cpp
    entities/notefolder.h
    entities/colormode.cpp
    entities/colormode.h
    entities/cloudconnection.cpp
    entities/cloudconnection.h
    entities/tag.cpp
    entities/tag.h
    entities/script.cpp
    entities/script.h
    helpers/flowlayout.cpp
    helpers/flowlayout.h
    helpers/notetabmenu.h
    helpers/htmlentities.cpp
    helpers/htmlentities.h
    helpers/clientproxy.cpp
    helpers/clientproxy.h
    helpers/toolbarcontainer.cpp
    helpers/toolbarcontainer.h
    helpers/qownnotesmarkdownhighlighter.cpp
    helpers/qownnotesmarkdownhighlighter.h
    helpers/LanguageCache.h
    helpers/qownspellchecker.cpp
    helpers/qownspellchecker.h
    helpers/codetohtmlconverter.cpp
    helpers/codetohtmlconverter.h
    helpers/markdownsyntaxhighlighter.cpp
    helpers/markdownsyntaxhighlighter.h
    helpers/nomenuiconstyle.cpp
    helpers/nomenuiconstyle.h
    api/noteapi.cpp
    api/noteapi.h
    api/notesubfolderapi.cpp
    api/notesubfolderapi.h
    api/tagapi.cpp
    api/tagapi.h
    api/scriptapi.cpp
    api/scriptapi.h
    libraries/qmarkdowntextedit/linenumberarea.h
    libraries/qmarkdowntextedit/qownlanguagedata.cpp
    libraries/qmarkdowntextedit/qownlanguagedata.h
    libraries/qmarkdowntextedit/markdownhighlighter.cpp
    libraries/qmarkdowntextedit/markdownhighlighter.h
    libraries/qmarkdowntextedit/qmarkdowntextedit.cpp
    libraries/qmarkdowntextedit/qmarkdowntextedit.h
    libraries/qmarkdowntextedit/qplaintexteditsearchwidget.cpp
    libraries/qmarkdowntextedit/qplaintexteditsearchwidget.h
    libraries/qmarkdowntextedit/qplaintexteditsearchwidget.ui
    libraries/simplecrypt/simplecrypt.cpp
    libraries/simplecrypt/simplecrypt.h
    libraries/versionnumber/versionnumber.cpp
    libraries/versionnumber/versionnumber.h
    libraries/singleapplication/singleapplication.h
    libraries/singleapplication/singleapplication.cpp
    libraries/singleapplication/singleapplication_p.h
    libraries/singleapplication/singleapplication_p.cpp
    libraries/qttoolbareditor/src/toolbar_editor.cpp
    libraries/qttoolbareditor/src/toolbar_editor.hpp
    libraries/qttoolbareditor/src/toolbar_editor.ui
    libraries/qtcsv/src/include/qtcsv_global.h
    libraries/qtcsv/src/include/abstractdata.h
    libraries/qtcsv/src/include/reader.h
    libraries/qtcsv/src/sources/reader.cpp
    libraries/qtcsv/src/sources/filechecker.h
    libraries/qtcsv/src/sources/symbols.h
    libraries/qtwaitingspinner/waitingspinnerwidget.h
    libraries/qtwaitingspinner/waitingspinnerwidget.cpp
    services/databaseservice.cpp
    services/databaseservice.h
    services/cloudservice.cpp
    services/cloudservice.h
    services/nextclouddeckservice.cpp
    services/nextclouddeckservice.h
    services/screenshotscenario.cpp
    services/screenshotscenario.h
    services/updateservice.cpp
    services/updateservice.h
    services/metricsservice.cpp
    services/metricsservice.h
    services/cryptoservice.cpp
    services/cryptoservice.h
    services/scriptingservice.cpp
    services/scriptingservice.h
    services/notificationservice.cpp
    services/notificationservice.h
    services/windowactivationservice.cpp
    services/windowactivationservice.h
    services/openaiservice.cpp
    services/openaiservice.h
    services/languagetoolclient.cpp
    services/languagetoolclient.h
    services/languagetoolchecker.cpp
    services/languagetoolchecker.h
    services/languagetooltypes.h
    services/harperclient.cpp
    services/harperclient.h
    services/harperchecker.cpp
    services/harperchecker.h
    services/harpertypes.h
    services/markdownlspignoredrules.cpp
    services/markdownlspignoredrules.h
    services/markdownlspclient.cpp
    services/markdownlspclient.h
    services/markdownlspdocumenttracker.cpp
    services/markdownlspdocumenttracker.h
    services/settingsservice.cpp
    services/settingsservice.h
    libraries/piwiktracker/piwiktracker.h
    libraries/piwiktracker/piwiktracker.cpp
    libraries/qkeysequencewidget/qkeysequencewidget/src/qkeysequencewidget_p.h
    libraries/qkeysequencewidget/qkeysequencewidget/src/qkeysequencewidget.h
    libraries/qkeysequencewidget/qkeysequencewidget/src/qkeysequencewidget.cpp
    libraries/sonnet/src/core/backgroundchecker.cpp
    libraries/sonnet/src/core/backgroundchecker.h
    libraries/sonnet/src/core/backgroundchecker_p.h
    libraries/sonnet/src/core/client.cpp
    libraries/sonnet/src/core/client_p.h
    libraries/sonnet/src/core/core_debug.cpp
    libraries/sonnet/src/core/core_debug.h
    libraries/sonnet/src/core/guesslanguage.cpp
    libraries/sonnet/src/core/guesslanguage.h
    libraries/sonnet/src/core/languagefilter.cpp
    libraries/sonnet/src/core/languagefilter_p.h
    libraries/sonnet/src/core/loader.cpp
    libraries/sonnet/src/core/loader_p.h
    libraries/sonnet/src/core/settings.cpp
    libraries/sonnet/src/core/settings_p.h
    libraries/sonnet/src/core/sonnetcore_export.h
    libraries/sonnet/src/core/speller.cpp
    libraries/sonnet/src/core/speller.h
    libraries/sonnet/src/core/spellerplugin.cpp
    libraries/sonnet/src/core/spellerplugin_p.h
    libraries/sonnet/src/core/textbreaks.cpp
    libraries/sonnet/src/core/textbreaks_p.h
    libraries/sonnet/src/core/tokenizer.cpp
    libraries/sonnet/src/core/tokenizer_p.h
    libraries/fuzzy/kfuzzymatcher.cpp
    libraries/qr-code-generator/QrCode.hpp
    libraries/qr-code-generator/QrCode.cpp
    threads/scriptthread.cpp
    threads/scriptthread.h
    widgets/qownnotesmarkdowntextedit.cpp
    widgets/qownnotesmarkdowntextedit.h
    widgets/documentoverviewwidget.cpp
    widgets/documentoverviewwidget.h
    widgets/notepropertieswidget.cpp
    widgets/notepropertieswidget.h
    widgets/savedpropertyviewswidget.cpp
    widgets/savedpropertyviewswidget.h
    widgets/navigationwidget.cpp
    widgets/navigationwidget.h
    widgets/loadingoverlaywidget.cpp
    widgets/loadingoverlaywidget.h
    widgets/nextclouddecklabeldelegate.cpp
    widgets/nextclouddecklabeldelegate.h
    widgets/tagchipswidget.cpp
    widgets/tagchipswidget.h
    widgets/timepickerbutton.cpp
    widgets/timepickerbutton.h
    widgets/markdownformattoolbar.cpp
    widgets/markdownformattoolbar.h
    widgets/filenavigationwidget.cpp
    widgets/filenavigationwidget.h
    widgets/backlinkwidget.cpp
    widgets/backlinkwidget.h
    widgets/notepreviewwidget.cpp
    widgets/notepreviewwidget.h
    widgets/notelinkpreview.cpp
    widgets/notelinkpreview.h
    widgets/combobox.cpp
    widgets/combobox.h
    widgets/graphicsview.cpp
    widgets/graphicsview.h
    widgets/scriptlistwidget.cpp
    widgets/scriptlistwidget.h
    widgets/notefolderlistwidget.cpp
    widgets/notefolderlistwidget.h
    widgets/fontcolorwidget.ui
    widgets/fontcolorwidget.cpp
    widgets/fontcolorwidget.h
    widgets/logwidget.cpp
    widgets/logwidget.h
    widgets/logwidget.ui
    widgets/label.cpp
    widgets/label.h
    widgets/qrcodewidget.cpp
    widgets/qrcodewidget.h
    widgets/lineedit.cpp
    widgets/lineedit.h
    widgets/passwordlineedit.cpp
    widgets/passwordlineedit.h
    widgets/scriptsettingwidget.cpp
    widgets/scriptsettingwidget.h
    widgets/scriptsettingwidget.ui
    widgets/qtexteditsearchwidget.cpp
    widgets/qtexteditsearchwidget.h
    widgets/qtexteditsearchwidget.ui
    widgets/notetreewidgetitem.cpp
    widgets/notetreewidgetitem.h
    widgets/notetreewidgetitem.ui
    widgets/notefilepathlabel.cpp
    widgets/notefilepathlabel.h
    widgets/layoutpresetwidget.cpp
    widgets/layoutpresetwidget.h
    widgets/layoutpresetwidget.ui
    widgets/settings/colormodesettingswidget.cpp
    widgets/settings/colormodesettingswidget.h
    widgets/settings/colormodesettingswidget.ui
    widgets/settings/layoutssettingswidget.cpp
    widgets/settings/layoutssettingswidget.h
    widgets/settings/plasmaactivitiessettingswidget.cpp
    widgets/settings/plasmaactivitiessettingswidget.h
    widgets/settings/gitsettingswidget.cpp
    widgets/settings/gitsettingswidget.h
    widgets/settings/gitsettingswidget.ui
    widgets/settings/localtrashsettingswidget.cpp
    widgets/settings/localtrashsettingswidget.h
    widgets/settings/localtrashsettingswidget.ui
    widgets/settings/debugoptionsettingswidget.cpp
    widgets/settings/debugoptionsettingswidget.h
    widgets/settings/debugoptionsettingswidget.ui
    widgets/settings/editorfontcolorsettingswidget.cpp
    widgets/settings/editorfontcolorsettingswidget.h
    widgets/settings/editorfontcolorsettingswidget.ui
    widgets/settings/previewfontsettingswidget.cpp
    widgets/settings/previewfontsettingswidget.h
    widgets/settings/previewfontsettingswidget.ui
    widgets/settings/debugsettingswidget.cpp
    widgets/settings/debugsettingswidget.h
    widgets/settings/debugsettingswidget.ui
    widgets/settings/languagetoolsettingswidget.cpp
    widgets/settings/languagetoolsettingswidget.h
    widgets/settings/languagetoolsettingswidget.ui
    widgets/settings/harpersettingswidget.cpp
    widgets/settings/harpersettingswidget.h
    widgets/settings/harpersettingswidget.ui
    widgets/settings/markdownlspsettingswidget.cpp
    widgets/settings/markdownlspsettingswidget.h
    widgets/settings/markdownlspsettingswidget.ui
    widgets/settings/networksettingswidget.cpp
    widgets/settings/networksettingswidget.h
    widgets/settings/networksettingswidget.ui
    widgets/settings/cloudsettingswidget.cpp
    widgets/settings/cloudsettingswidget.h
    widgets/settings/cloudsettingswidget.ui
    widgets/settings/todosettingswidget.cpp
    widgets/settings/todosettingswidget.h
    widgets/settings/todosettingswidget.ui
    widgets/settings/aisettingswidget.cpp
    widgets/settings/aisettingswidget.h
    widgets/settings/aisettingswidget.ui
    widgets/settings/webcompanionsettingswidget.cpp
    widgets/settings/webcompanionsettingswidget.h
    widgets/settings/webcompanionsettingswidget.ui
    widgets/settings/editorsettingswidget.cpp
    widgets/settings/editorsettingswidget.h
    widgets/settings/editorsettingswidget.ui
    widgets/settings/webapplicationsettingswidget.cpp
    widgets/settings/webapplicationsettingswidget.h
    widgets/settings/webapplicationsettingswidget.ui
    widgets/settings/mcpserversettingswidget.cpp
    widgets/settings/mcpserversettingswidget.h
    widgets/settings/mcpserversettingswidget.ui
    widgets/settings/notefoldersettingswidget.cpp
    widgets/settings/notefoldersettingswidget.h
    widgets/settings/notefoldersettingswidget.ui
    widgets/settings/panelssettingswidget.cpp
    widgets/settings/panelssettingswidget.h
    widgets/settings/panelssettingswidget.ui
    widgets/settings/interfacesettingswidget.cpp
    widgets/settings/interfacesettingswidget.h
    widgets/settings/interfacesettingswidget.ui
    widgets/settings/generalsettingswidget.cpp
    widgets/settings/generalsettingswidget.h
    widgets/settings/generalsettingswidget.ui
    widgets/settings/scriptingsettingswidget.cpp
    widgets/settings/scriptingsettingswidget.h
    widgets/settings/scriptingsettingswidget.ui
    widgets/todoitemtreewidget.cpp
    widgets/todoitemtreewidget.h
    widgets/htmlpreviewwidget.h
    widgets/htmlpreviewwidget.cpp
    widgets/notesubfoldertree.cpp
    widgets/notesubfoldertree.h
    widgets/notedragtreewidget.cpp
    widgets/notedragtreewidget.h
    utils/directorycopy.cpp
    utils/directorycopy.h
    widgets/noterelationscene.cpp
    widgets/noterelationscene.h
    managers/spellcheckmanager.cpp
    managers/spellcheckmanager.h
    managers/systemtraymanager.cpp
    managers/systemtraymanager.h
    managers/exportprintmanager.cpp
    managers/exportprintmanager.h
    managers/noteencryptionmanager.cpp
    managers/noteencryptionmanager.h
    managers/distractionfreemanager.cpp
    managers/distractionfreemanager.h
    managers/notetabmanager.cpp
    managers/notetabmanager.h
    managers/aitoolbarmanager.cpp
    managers/aitoolbarmanager.h
    managers/layoutmanager.cpp
    managers/layoutmanager.h
    managers/tagmanager.cpp
    managers/tagmanager.h
    managers/noteoperationsmanager.cpp
    managers/noteoperationsmanager.h
    managers/noteindexmanager.cpp
    managers/noteindexmanager.h
    managers/searchfiltermanager.cpp
    managers/searchfiltermanager.h
    managers/mediainsertionmanager.cpp
    managers/mediainsertionmanager.h
    managers/navigationmanager.cpp
    managers/navigationmanager.h
    managers/notetreemanager.cpp
    managers/notetreemanager.h
    utils/mathpreview.cpp
    utils/misc.cpp
    utils/misc.h
    utils/unlinkedmentions.cpp
    utils/unlinkedmentions.h
    utils/previewdetails.cpp
    utils/previewdetails.h
    utils/git.cpp
    utils/git.h
    utils/cli.cpp
    utils/cli.h
    utils/gui.cpp
    utils/gui.h
    utils/listutils.cpp
    utils/listutils.h
    utils/notefolderdetection.cpp
    utils/notefolderdetection.h
    utils/notefrontmatter.cpp
    utils/notefrontmatter.h
    utils/savedpropertyview.cpp
    utils/savedpropertyview.h
    services/savedpropertyviewstore.cpp
    services/savedpropertyviewstore.h
    utils/callouts.cpp
    utils/callouts.h
    utils/markdownformatting.cpp
    utils/markdownformatting.h
    utils/schema.cpp
    utils/schema.h
    utils/startuptiming.h
    utils/urlhandler.h
    utils/urlhandler.cpp
    utils/urlhandlerresolver.cpp
    build_number.h
    main.cpp
    mainwindow.cpp
    mainwindow.h
    mainwindow.ui
    release.h
    version.h
    helpers/fakevimproxy.h
    helpers/fakevimproxy.cpp
    services/websocketserverservice.cpp
    services/websocketserverservice.h
    services/webappclientservice.cpp
    services/webappclientservice.h
    services/mcpservice.cpp
    services/mcpservice.h
    entities/bookmark.h
    entities/bookmark.cpp
    entities/commandsnippet.h
    entities/commandsnippet.cpp)

# spellchecker
list(
  APPEND
  SOURCE_FILES
  libraries/sonnet/src/plugins/hunspell/hunspellclient.cpp
  libraries/sonnet/src/plugins/hunspell/hunspellclient.h
  libraries/sonnet/src/plugins/hunspell/hunspelldebug.cpp
  libraries/sonnet/src/plugins/hunspell/hunspelldebug.h
  libraries/sonnet/src/plugins/hunspell/hunspelldict.cpp
  libraries/sonnet/src/plugins/hunspell/hunspelldict.h
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/affentry.cxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/affentry.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/affixmgr.cxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/affixmgr.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/atypes.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/baseaffix.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/csutil.cxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/csutil.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/filemgr.cxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/filemgr.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/hashmgr.cxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/hashmgr.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/htypes.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/hunspell.cxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/hunspell.h
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/hunspell.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/hunvisapi.h
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/hunvisapi.h.in
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/hunzip.cxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/hunzip.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/langnum.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/phonet.cxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/phonet.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/replist.cxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/replist.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/suggestmgr.cxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/suggestmgr.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/utf_info.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/hunspell/w_char.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/parsers/firstparser.cxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/parsers/firstparser.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/parsers/htmlparser.cxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/parsers/htmlparser.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/parsers/latexparser.cxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/parsers/latexparser.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/parsers/manparser.cxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/parsers/manparser.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/parsers/odfparser.cxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/parsers/odfparser.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/parsers/textparser.cxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/parsers/textparser.hxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/parsers/xmlparser.cxx
  libraries/sonnet/src/plugins/hunspell/hunspell/src/parsers/xmlparser.hxx)

if(BUILD_WITH_ASPELL)
  list(
    APPEND
    SOURCE_FILES
    libraries/sonnet/src/plugins/aspell/aspellclient.cpp
    libraries/sonnet/src/plugins/aspell/aspellclient.h
    libraries/sonnet/src/plugins/aspell/aspelldict.cpp
    libraries/sonnet/src/plugins/aspell/aspelldict.h)
endif()

# md4c
list(APPEND SOURCE_FILES libraries/md4c/src/md4c.c
     libraries/md4c/src/md4c-html.c libraries/md4c/src/entity.c)

# XDG Desktop Portal global shortcuts support for Wayland, KDE Plasma
# activities, and KRunner search support on Linux (all use D-Bus)
if(UNIX AND NOT APPLE)
  find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS DBus)
  list(
    APPEND
    SOURCE_FILES
    services/xdgglobalshortcutmanager.cpp
    services/xdgglobalshortcutmanager.h
    services/plasmaactivityservice.cpp
    services/plasmaactivityservice.h
    services/krunnerservice.cpp
    services/krunnerservice.h
    managers/krunnermanager.cpp
    managers/krunnermanager.h)
endif()

# Translation files
set(QON_TS_FILES
    languages/QOwnNotes_en.ts
    languages/QOwnNotes_de.ts
    languages/QOwnNotes_fr.ts
    languages/QOwnNotes_pl.ts
    languages/QOwnNotes_zh_CN.ts
    languages/QOwnNotes_zh_TW.ts
    languages/QOwnNotes_ru.ts
    languages/QOwnNotes_pt_BR.ts
    languages/QOwnNotes_pt_PT.ts
    languages/QOwnNotes_es.ts
    languages/QOwnNotes_nl.ts
    languages/QOwnNotes_hu.ts
    languages/QOwnNotes_ja.ts
    languages/QOwnNotes_it.ts
    languages/QOwnNotes_ar.ts
    languages/QOwnNotes_uk.ts
    languages/QOwnNotes_cs.ts
    languages/QOwnNotes_hr.ts
    languages/QOwnNotes_ca.ts
    languages/QOwnNotes_sv.ts
    languages/QOwnNotes_id.ts
    languages/QOwnNotes_bn.ts
    languages/QOwnNotes_tr.ts
    languages/QOwnNotes_tl.ts
    languages/QOwnNotes_fil.ts
    languages/QOwnNotes_ceb.ts
    languages/QOwnNotes_hi.ts
    languages/QOwnNotes_hil.ts
    languages/QOwnNotes_ur.ts
    languages/QOwnNotes_fi.ts
    languages/QOwnNotes_el.ts
    languages/QOwnNotes_gl.ts
    languages/QOwnNotes_no.ts
    languages/QOwnNotes_da.ts
    languages/QOwnNotes_ro.ts
    languages/QOwnNotes_sl.ts
    languages/QOwnNotes_sk.ts
    languages/QOwnNotes_eu.ts
    languages/QOwnNotes_sr.ts
    languages/QOwnNotes_fa.ts
    languages/QOwnNotes_ha.ts
    languages/QOwnNotes_bg.ts
    languages/QOwnNotes_is.ts
    languages/QOwnNotes_pa.ts
    languages/QOwnNotes_sq.ts
    languages/QOwnNotes_he.ts
    languages/QOwnNotes_yi.ts
    languages/QOwnNotes_th.ts
    languages/QOwnNotes_sn.ts
    languages/QOwnNotes_km.ts
    languages/QOwnNotes_si.ts
    languages/QOwnNotes_zu.ts
    languages/QOwnNotes_xh.ts
    languages/QOwnNotes_ms.ts
    languages/QOwnNotes_mi.ts
    languages/QOwnNotes_ga.ts
    languages/QOwnNotes_uz.ts
    languages/QOwnNotes_vi.ts
    languages/QOwnNotes_lv.ts
    languages/QOwnNotes_ku.ts
    languages/QOwnNotes_lt.ts
    languages/QOwnNotes_bs.ts
    languages/QOwnNotes_mk.ts
    languages/QOwnNotes_ko.ts
    languages/QOwnNotes_et.ts
    languages/QOwnNotes_en_GB.ts)

if(QON_QT6_BUILD)
  qt6_add_translation(QON_QM_FILES ${QON_TS_FILES})
else()
  qt5_add_translation(QON_QM_FILES ${QON_TS_FILES})
endif()

add_custom_target(
  translations
  DEPENDS ${QON_QM_FILES}
  COMMENT "Generate translation files")

target_sources(QOwnNotes PRIVATE ${SOURCE_FILES} ${RESOURCE_FILES}
                                 ${QON_QM_FILES})

# Update only the Crowdin source catalog, and only on explicit request. Separate
# library targets are not scanned by qt6_add_lupdate(QOwnNotes). Include their
# production sources across platforms and optional build features so updating on
# one platform does not remove another platform's strings.
file(
  GLOB
  QON_TRANSLATION_LIBRARY_SOURCES
  libraries/fakevim/fakevim/*.cpp
  libraries/fakevim/fakevim/*.h
  libraries/qhotkey/QHotkey/*.cpp
  libraries/qhotkey/QHotkey/*.h
  libraries/qhotkey/QHotkey/*.mm
  libraries/qtkeychain/qtkeychain/*.cpp
  libraries/qtkeychain/qtkeychain/*.h
  libraries/qtkeychain/qtkeychain/*.mm
  libraries/qlitehtml/src/*.cpp
  libraries/qlitehtml/src/*.h
  libraries/qlitehtml/src/*.ui)
if(QON_QT6_BUILD)
  qt6_add_lupdate(
    QOwnNotes
    TS_FILES
    languages/QOwnNotes_en.ts
    LUPDATE_TARGET
    translations-update
    SOURCES
    ${QON_TRANSLATION_LIBRARY_SOURCES}
    OPTIONS
    -verbose)
else()
  add_custom_target(
    translations-update
    COMMAND ${Qt5_LUPDATE_EXECUTABLE} -verbose ${SOURCE_FILES} ${RESOURCE_FILES}
            ${QON_TRANSLATION_LIBRARY_SOURCES} -ts languages/QOwnNotes_en.ts
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Update the English source translation file"
    VERBATIM)
endif()

# The Qt5::Widgets target will also link Qt::Gui and Qt::Core targets
target_link_libraries(
  QOwnNotes
  PRIVATE Qt${QT_VERSION_MAJOR}::Widgets
          Qt${QT_VERSION_MAJOR}::Sql
          Qt${QT_VERSION_MAJOR}::Svg
          Qt${QT_VERSION_MAJOR}::Network
          Qt${QT_VERSION_MAJOR}::Xml
          Qt${QT_VERSION_MAJOR}::PrintSupport
          Qt${QT_VERSION_MAJOR}::WebSockets
          Qt${QT_VERSION_MAJOR}::Qml
          Qt${QT_VERSION_MAJOR}::Concurrent
          QHotkey::QHotkey
          Botan::Botan
          fakevim
          Google::DiffMatchPatch
          qt${QT_VERSION_MAJOR}keychain)

if(WIN32)
  target_link_libraries(QOwnNotes PRIVATE user32)
endif()

if(USE_QLITEHTML)
  target_link_libraries(QOwnNotes PRIVATE qlitehtml::qlitehtml)
endif()

if(BUILD_WITH_ASPELL)
  target_link_libraries(QOwnNotes PRIVATE ${ASPELL_LIBRARIES})
endif()

if(UNIX AND NOT APPLE)
  target_link_libraries(QOwnNotes PRIVATE Qt${QT_VERSION_MAJOR}::DBus)
endif()

if(MINGW OR MSVC)
  # Qt 5 does not define UNICODE for CMake only qmake automatically define
  # UNICODE
  target_compile_definitions(QOwnNotes PRIVATE UNICODE _UNICODE)
endif()

if(MSVC)
  target_compile_definitions(QOwnNotes PRIVATE NOMINMAX)
endif()

add_compile_definitions(QAPPLICATION_CLASS=QApplication)

# Installation

install(
  TARGETS QOwnNotes
  BUNDLE DESTINATION .
  RUNTIME DESTINATION bin)
foreach(
  size
  16x16
  24x24
  32x32
  48x48
  64x64
  96x96
  128x128
  256x256
  512x512
  scalable)
  install(DIRECTORY images/icons/${size} DESTINATION share/icons/hicolor)
endforeach()
install(FILES PBE.QOwnNotes.desktop DESTINATION share/applications)
if(QON_KDE_INTEGRATION)
  # Lists the notification events in Plasma's notification settings
  install(FILES kde/qownnotes.notifyrc DESTINATION share/knotifications6)
  # Lets KRunner search the notes of running instances
  install(FILES krunner/org.qownnotes.QOwnNotes.desktop
          DESTINATION share/krunner/dbusplugins)
endif()
install(FILES ${QON_QM_FILES} DESTINATION share/QOwnNotes/translations)
