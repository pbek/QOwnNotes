cmake_minimum_required(VERSION 3.16)
project(QOwnNotesTests LANGUAGES C CXX)

# Unit tests for QOwnNotes
#
# Usage: cmake -S tests -B build-tests -DCMAKE_BUILD_TYPE=Debug cmake --build
# build-tests --parallel ./build-tests/bin/tests -platform minimal (or: ctest
# --test-dir build-tests --output-on-failure)

# BEGIN options
option(QON_TESTS_COVERAGE "Build the unit tests with gcov code coverage" OFF)
option(QON_QLITEHTML_TESTS "Build QLiteHtml preview regression tests" OFF)
option(QON_KDE_INTEGRATION_TESTS "Build isolated KDE global shortcut tests" OFF)
option(QON_BUNDLED_LIBGIT2_TESTS "Build the bundled libgit2 regression test"
       OFF)
# END options

if(QON_KDE_INTEGRATION_TESTS)
  add_subdirectory(kde)
endif()

if(QON_BUNDLED_LIBGIT2_TESTS)
  add_subdirectory(bundled-libgit2)
endif()

set(QON_SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../src)
get_filename_component(QON_SRC_DIR ${QON_SRC_DIR} ABSOLUTE)
set(QON_TESTS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/unit_tests)

# The unit tests are only built with Qt6
set(QT_VERSION_MAJOR 6)
set(QT_DEFAULT_MAJOR_VERSION 6)

# Qt6 requires C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

find_program(CCACHE_FOUND ccache)
if(CCACHE_FOUND)
  message(STATUS "ccache found")
  set_property(GLOBAL PROPERTY RULE_LAUNCH_COMPILE ccache)
  set_property(GLOBAL PROPERTY RULE_LAUNCH_LINK ccache)
endif()

find_package(
  Qt${QT_VERSION_MAJOR} REQUIRED
  COMPONENTS Core
             Gui
             Widgets
             Test
             Sql
             Xml
             Network
             WebSockets
             Qml
             PrintSupport
             Concurrent)

#
# Bundled libraries (out-of-tree, so they need an explicit binary directory)
#

# Botan (the tests always use the bundled Botan, like the qmake build did)
add_subdirectory(${QON_SRC_DIR}/libraries/botan libraries/botan
                 EXCLUDE_FROM_ALL)
add_subdirectory(${QON_SRC_DIR}/libraries/jkqtmathtext libraries/jkqtmathtext
                 EXCLUDE_FROM_ALL)

# qtkeychain, configured the same way as in src/CMakeLists.txt
set(BUILD_SHARED_LIBS OFF)
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
set(BUILD_TRANSLATIONS
    OFF
    CACHE BOOL "" FORCE)
set(BUILD_TEST_APPLICATION
    OFF
    CACHE BOOL "" FORCE)
set(BUILD_QTQUICK_DEMO
    OFF
    CACHE BOOL "" FORCE)
set(BUILD_TESTING
    OFF
    CACHE BOOL "" FORCE)
set(BUILD_WITH_QT5
    OFF
    CACHE BOOL "" FORCE)
find_package(PkgConfig QUIET)
if(PKG_CONFIG_FOUND)
  pkg_check_modules(LIBSECRET libsecret-1)
endif()
set(LIBSECRET_SUPPORT
    ${LIBSECRET_FOUND}
    CACHE BOOL "" FORCE)
add_subdirectory(${QON_SRC_DIR}/libraries/qtkeychain libraries/qtkeychain
                 EXCLUDE_FROM_ALL)

add_subdirectory(${QON_SRC_DIR}/libraries/diff_match_patch
                 libraries/diff_match_patch EXCLUDE_FROM_ALL)

set(CREATE_STATIC_LIBRARY ON)
if(MSVC)
  add_compile_definitions(FAKEVIM_STATIC_DEFINE QTCREATOR_UTILS_STATIC_LIB)
endif()
add_subdirectory(${QON_SRC_DIR}/libraries/fakevim libraries/fakevim
                 EXCLUDE_FROM_ALL)

if(QON_QLITEHTML_TESTS)
  add_subdirectory(${QON_SRC_DIR}/libraries/qlitehtml libraries/qlitehtml
                   EXCLUDE_FROM_ALL)
endif()

#
# Test executable
#

# Don't use globbing, so the list of tested sources stays explicit
set(TEST_SOURCE_FILES
    ${QON_TESTS_DIR}/main.cpp
    ${QON_TESTS_DIR}/testcases/app/test_cryptoservice.cpp
    ${QON_TESTS_DIR}/testcases/app/test_cryptoservice.h
    ${QON_TESTS_DIR}/testcases/app/test_fakevim.cpp
    ${QON_TESTS_DIR}/testcases/app/test_fakevim.h
    ${QON_TESTS_DIR}/testcases/app/test_htmlentities.cpp
    ${QON_TESTS_DIR}/testcases/app/test_htmlentities.h
    ${QON_TESTS_DIR}/testcases/app/test_languagetool.cpp
    ${QON_TESTS_DIR}/testcases/app/test_languagetool.h
    ${QON_TESTS_DIR}/testcases/app/test_layoutpresetwidget.cpp
    ${QON_TESTS_DIR}/testcases/app/test_layoutpresetwidget.h
    ${QON_TESTS_DIR}/testcases/app/test_metricsservice.cpp
    ${QON_TESTS_DIR}/testcases/app/test_metricsservice.h
    ${QON_TESTS_DIR}/testcases/app/test_navigationwidget.cpp
    ${QON_TESTS_DIR}/testcases/app/test_navigationwidget.h
    ${QON_TESTS_DIR}/testcases/app/test_network.cpp
    ${QON_TESTS_DIR}/testcases/app/test_network.h
    ${QON_TESTS_DIR}/testcases/app/test_nextclouddeckservice.cpp
    ${QON_TESTS_DIR}/testcases/app/test_nextclouddeckservice.h
    ${QON_TESTS_DIR}/testcases/app/test_nextclouddeckdialog.cpp
    ${QON_TESTS_DIR}/testcases/app/test_nextclouddeckdialog.h
    ${QON_TESTS_DIR}/testcases/app/test_notefolderdetection.cpp
    ${QON_TESTS_DIR}/testcases/app/test_notefolderdetection.h
    ${QON_TESTS_DIR}/testcases/app/test_notefrontmatter.cpp
    ${QON_TESTS_DIR}/testcases/app/test_notefrontmatter.h
    ${QON_TESTS_DIR}/testcases/app/test_savedpropertyview.cpp
    ${QON_TESTS_DIR}/testcases/app/test_savedpropertyview.h
    ${QON_TESTS_DIR}/testcases/app/test_notes.cpp
    ${QON_TESTS_DIR}/testcases/app/test_notes.h
    ${QON_TESTS_DIR}/testcases/app/test_openaiservice.cpp
    ${QON_TESTS_DIR}/testcases/app/test_openaiservice.h
    ${QON_TESTS_DIR}/testcases/app/test_previewdetails.cpp
    ${QON_TESTS_DIR}/testcases/app/test_previewdetails.h
    ${QON_TESTS_DIR}/testcases/app/test_qmarkdowntextedit.cpp
    ${QON_TESTS_DIR}/testcases/app/test_qmarkdowntextedit.h
    ${QON_TESTS_DIR}/testcases/app/test_script.cpp
    ${QON_TESTS_DIR}/testcases/app/test_script.h
    ${QON_TESTS_DIR}/testcases/app/test_searchwidgets.cpp
    ${QON_TESTS_DIR}/testcases/app/test_searchwidgets.h
    ${QON_TESTS_DIR}/testcases/app/test_settingsservice.cpp
    ${QON_TESTS_DIR}/testcases/app/test_settingsservice.h
    ${QON_TESTS_DIR}/testcases/app/test_tagchipswidget.cpp
    ${QON_TESTS_DIR}/testcases/app/test_tagchipswidget.h
    ${QON_TESTS_DIR}/testcases/app/test_timepickerbutton.cpp
    ${QON_TESTS_DIR}/testcases/app/test_timepickerbutton.h
    ${QON_TESTS_DIR}/testcases/app/test_markdownformattoolbar.cpp
    ${QON_TESTS_DIR}/testcases/app/test_markdownformattoolbar.h
    ${QON_TESTS_DIR}/testcases/app/test_todosettingswidget.cpp
    ${QON_TESTS_DIR}/testcases/app/test_todosettingswidget.h
    ${QON_TESTS_DIR}/testcases/app/test_touchscrolling.cpp
    ${QON_TESTS_DIR}/testcases/app/test_touchscrolling.h
    ${QON_TESTS_DIR}/testcases/app/test_utilsgit.cpp
    ${QON_TESTS_DIR}/testcases/app/test_utilsgit.h
    ${QON_TESTS_DIR}/testcases/app/test_utilsmisc.cpp
    ${QON_TESTS_DIR}/testcases/app/test_utilsmisc.h
    ${QON_TESTS_DIR}/testcases/app/mocklanguagetoolserver.cpp
    ${QON_TESTS_DIR}/testcases/app/mocklanguagetoolserver.h)

# Application sources that are needed by the tests
set(APP_SOURCE_FILES
    version.h
    release.h
    api/noteapi.cpp
    api/noteapi.h
    api/notesubfolderapi.cpp
    api/notesubfolderapi.h
    api/scriptapi.cpp
    api/scriptapi.h
    api/tagapi.cpp
    api/tagapi.h
    dialogs/filedialog.cpp
    dialogs/filedialog.h
    dialogs/joplinimportdialog.cpp
    dialogs/joplinimportdialog.h
    dialogs/joplinimportdialog.ui
    dialogs/localtrashdialog.cpp
    dialogs/localtrashdialog.h
    dialogs/masterdialog.cpp
    dialogs/masterdialog.h
    dialogs/nextclouddeckdialog.cpp
    dialogs/nextclouddeckdialog.h
    dialogs/nextclouddeckdialog.ui
    dialogs/quickopennotedialog.cpp
    dialogs/quickopennotedialog.h
    dialogs/scripteditordialog.cpp
    dialogs/scripteditordialog.h
    dialogs/scriptrepositorydialog.cpp
    dialogs/scriptrepositorydialog.h
    dialogs/scriptrepositorydialog.ui
    dialogs/trashdialog.cpp
    dialogs/trashdialog.h
    entities/bookmark.cpp
    entities/bookmark.h
    entities/calendaritem.cpp
    entities/calendaritem.h
    entities/cloudconnection.cpp
    entities/cloudconnection.h
    entities/colormode.cpp
    entities/colormode.h
    entities/commandsnippet.cpp
    entities/commandsnippet.h
    entities/note.cpp
    entities/note.h
    entities/notehistory.cpp
    entities/notehistory.h
    entities/notefolder.cpp
    entities/notefolder.h
    entities/notesubfolder.cpp
    entities/notesubfolder.h
    entities/script.cpp
    entities/script.h
    entities/tag.cpp
    entities/tag.h
    entities/trashitem.cpp
    entities/trashitem.h
    helpers/clientproxy.cpp
    helpers/clientproxy.h
    helpers/codetohtmlconverter.cpp
    helpers/flowlayout.cpp
    helpers/flowlayout.h
    helpers/notetabmenu.h
    helpers/codetohtmlconverter.h
    helpers/markdownsyntaxhighlighter.cpp
    helpers/markdownsyntaxhighlighter.h
    helpers/htmlentities.cpp
    helpers/htmlentities.h
    helpers/nomenuiconstyle.cpp
    helpers/nomenuiconstyle.h
    libraries/fuzzy/kfuzzymatcher.cpp
    libraries/md4c/src/entity.c
    libraries/md4c/src/entity.h
    libraries/md4c/src/md4c-html.c
    libraries/md4c/src/md4c-html.h
    libraries/md4c/src/md4c.c
    libraries/md4c/src/md4c.h
    libraries/piwiktracker/piwiktracker.cpp
    libraries/piwiktracker/piwiktracker.h
    libraries/qr-code-generator/QrCode.cpp
    libraries/qmarkdowntextedit/linenumberarea.h
    libraries/qmarkdowntextedit/markdownhighlighter.cpp
    libraries/qmarkdowntextedit/markdownhighlighter.h
    libraries/qmarkdowntextedit/qmarkdowntextedit.cpp
    libraries/qmarkdowntextedit/qmarkdowntextedit.h
    libraries/qmarkdowntextedit/qownlanguagedata.cpp
    libraries/qmarkdowntextedit/qownlanguagedata.h
    libraries/qmarkdowntextedit/qplaintexteditsearchwidget.cpp
    libraries/qmarkdowntextedit/qplaintexteditsearchwidget.h
    libraries/qmarkdowntextedit/qplaintexteditsearchwidget.ui
    libraries/qtwaitingspinner/waitingspinnerwidget.cpp
    libraries/qtwaitingspinner/waitingspinnerwidget.h
    libraries/simplecrypt/simplecrypt.cpp
    libraries/simplecrypt/simplecrypt.h
    libraries/versionnumber/versionnumber.cpp
    libraries/versionnumber/versionnumber.h
    services/cloudservice.cpp
    services/cloudservice.h
    services/nextclouddeckservice.cpp
    services/nextclouddeckservice.h
    services/cryptoservice.cpp
    services/cryptoservice.h
    services/databaseservice.cpp
    services/databaseservice.h
    services/languagetoolclient.cpp
    services/languagetoolclient.h
    services/languagetooltypes.h
    services/metricsservice.cpp
    services/metricsservice.h
    services/openaiservice.cpp
    services/openaiservice.h
    services/scriptingservice.cpp
    services/scriptingservice.h
    services/settingsservice.cpp
    services/settingsservice.h
    services/webappclientservice.cpp
    services/webappclientservice.h
    threads/scriptthread.cpp
    threads/scriptthread.h
    utils/gui.cpp
    widgets/notedragtreewidget.cpp
    widgets/notedragtreewidget.h
    utils/directorycopy.cpp
    utils/directorycopy.h
    utils/gui.h
    utils/git.cpp
    utils/git.h
    utils/listutils.cpp
    utils/callouts.cpp
    utils/callouts.h
    utils/markdownformatting.cpp
    utils/markdownformatting.h
    widgets/markdownformattoolbar.cpp
    widgets/markdownformattoolbar.h
    utils/listutils.h
    utils/notefolderdetection.cpp
    utils/notefolderdetection.h
    utils/notefrontmatter.cpp
    utils/notefrontmatter.h
    utils/savedpropertyview.cpp
    utils/savedpropertyview.h
    services/savedpropertyviewstore.cpp
    services/savedpropertyviewstore.h
    widgets/savedpropertyviewswidget.cpp
    widgets/savedpropertyviewswidget.h
    utils/mathpreview.cpp
    utils/mathpreview.h
    utils/misc.cpp
    utils/unlinkedmentions.cpp
    utils/misc.h
    utils/previewdetails.cpp
    utils/previewdetails.h
    utils/schema.cpp
    utils/schema.h
    utils/urlhandlerresolver.cpp
    widgets/logwidget.cpp
    widgets/label.cpp
    widgets/label.h
    widgets/layoutpresetwidget.cpp
    widgets/layoutpresetwidget.h
    widgets/layoutpresetwidget.ui
    widgets/logwidget.h
    widgets/lineedit.cpp
    widgets/lineedit.h
    widgets/loadingoverlaywidget.cpp
    widgets/loadingoverlaywidget.h
    widgets/nextclouddecklabeldelegate.cpp
    widgets/nextclouddecklabeldelegate.h
    widgets/notepropertieswidget.cpp
    widgets/notepropertieswidget.h
    widgets/tagchipswidget.cpp
    widgets/tagchipswidget.h
    widgets/timepickerbutton.cpp
    widgets/timepickerbutton.h
    widgets/backlinkwidget.cpp
    widgets/backlinkwidget.h
    widgets/navigationwidget.cpp
    widgets/navigationwidget.h
    widgets/notepreviewwidget.cpp
    widgets/notepreviewwidget.h
    widgets/notelinkpreview.cpp
    widgets/notelinkpreview.h
    widgets/passwordlineedit.cpp
    widgets/passwordlineedit.h
    widgets/qrcodewidget.cpp
    widgets/qrcodewidget.h
    widgets/qtexteditsearchwidget.cpp
    widgets/qtexteditsearchwidget.h
    widgets/qtexteditsearchwidget.ui
    widgets/scriptlistwidget.cpp
    widgets/scriptlistwidget.h
    widgets/scriptsettingwidget.cpp
    widgets/scriptsettingwidget.h
    widgets/scriptsettingwidget.ui
    widgets/settings/aisettingswidget.cpp
    widgets/settings/aisettingswidget.h
    widgets/settings/aisettingswidget.ui
    widgets/settings/scriptingsettingswidget.cpp
    widgets/settings/scriptingsettingswidget.h
    widgets/settings/scriptingsettingswidget.ui
    qownnotes.qrc
    widgets/settings/todosettingswidget.cpp
    widgets/settings/todosettingswidget.h
    widgets/settings/todosettingswidget.ui
    widgets/settings/webapplicationsettingswidget.cpp
    widgets/settings/webapplicationsettingswidget.h
    widgets/settings/webapplicationsettingswidget.ui)
list(TRANSFORM APP_SOURCE_FILES PREPEND ${QON_SRC_DIR}/)

# Trash filtering only needs the base Markdown editor, not the main-window,
# spell-checking, and language-server integrations of the application editor.
set(TRASH_TEST_UI_HEADERS)
foreach(dialog localtrashdialog trashdialog)
  file(READ ${QON_SRC_DIR}/dialogs/${dialog}.ui TRASH_TEST_UI)
  string(REPLACE "QOwnNotesMarkdownTextEdit" "QMarkdownTextEdit" TRASH_TEST_UI
                 "${TRASH_TEST_UI}")
  string(REPLACE "widgets/qownnotesmarkdowntextedit.h"
                 "libraries/qmarkdowntextedit/qmarkdowntextedit.h"
                 TRASH_TEST_UI "${TRASH_TEST_UI}")
  file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/${dialog}.ui "${TRASH_TEST_UI}")
  qt6_wrap_ui(TRASH_TEST_UI_HEADERS ${CMAKE_CURRENT_BINARY_DIR}/${dialog}.ui)
  set_source_files_properties(${QON_SRC_DIR}/dialogs/${dialog}.cpp
                              PROPERTIES SKIP_AUTOUIC ON)
endforeach()

add_executable(tests ${TEST_SOURCE_FILES} ${APP_SOURCE_FILES}
                     ${TRASH_TEST_UI_HEADERS})

if(QON_QLITEHTML_TESTS)
  target_sources(
    tests
    PRIVATE ${QON_SRC_DIR}/widgets/htmlpreviewwidget.cpp
            ${QON_SRC_DIR}/widgets/htmlpreviewwidget.h
            ${QON_SRC_DIR}/libraries/qlitehtml/src/qlitehtmlsearchwidget.cpp
            ${QON_SRC_DIR}/libraries/qlitehtml/src/qlitehtmlsearchwidget.h
            ${QON_SRC_DIR}/libraries/qlitehtml/src/qlitehtmlsearchwidget.ui)
  target_compile_definitions(tests PRIVATE USE_QLITEHTML)
  target_link_libraries(tests PRIVATE qlitehtml::qlitehtml)
endif()

add_executable(git-log-recorder helpers/gitlogrecorder.cpp)
target_link_libraries(git-log-recorder PRIVATE Qt${QT_VERSION_MAJOR}::Core)
add_dependencies(tests git-log-recorder)
target_compile_definitions(
  tests PRIVATE GIT_LOG_RECORDER_PATH="$<TARGET_FILE:git-log-recorder>")

set_target_properties(
  tests
  PROPERTIES AUTOMOC ON
             AUTOUIC ON
             AUTORCC ON
             RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

target_include_directories(tests PRIVATE ${QON_SRC_DIR} ${QON_TESTS_DIR}
                                         ${CMAKE_CURRENT_BINARY_DIR})

target_compile_definitions(
  tests PRIVATE INTEGRATION_TESTS ELPP_STL_LOGGING
                ELPP_DISABLE_DEFAULT_CRASH_HANDLING LANGUAGETOOL_ENABLED)

if(MINGW OR MSVC)
  # Qt 5 does not define UNICODE for CMake, only qmake does that automatically
  target_compile_definitions(tests PRIVATE UNICODE _UNICODE)
endif()

if(MSVC)
  target_compile_definitions(tests PRIVATE NOMINMAX)
endif()

target_link_libraries(
  tests
  PRIVATE Qt${QT_VERSION_MAJOR}::Core
          Qt${QT_VERSION_MAJOR}::Gui
          Qt${QT_VERSION_MAJOR}::Widgets
          Qt${QT_VERSION_MAJOR}::Test
          Qt${QT_VERSION_MAJOR}::Sql
          Qt${QT_VERSION_MAJOR}::Xml
          Qt${QT_VERSION_MAJOR}::Network
          Qt${QT_VERSION_MAJOR}::WebSockets
          Qt${QT_VERSION_MAJOR}::Qml
          Qt${QT_VERSION_MAJOR}::PrintSupport
          Qt${QT_VERSION_MAJOR}::Concurrent
          qon_mathtext
          Botan::Botan
          Google::DiffMatchPatch
          fakevim
          qt${QT_VERSION_MAJOR}keychain)

# CryptoService checks via D-Bus if a secret service is available on Linux
if(UNIX AND NOT APPLE)
  find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS DBus)
  target_link_libraries(tests PRIVATE Qt${QT_VERSION_MAJOR}::DBus)
endif()

if(QON_TESTS_COVERAGE)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(tests PRIVATE -g -O0 --coverage)
    target_link_options(tests PRIVATE --coverage)
  else()
    message(WARNING "Code coverage is only supported with GCC and Clang")
  endif()
endif()

#
# CTest integration
#

enable_testing()
add_test(NAME unit_tests COMMAND tests -platform minimal)
