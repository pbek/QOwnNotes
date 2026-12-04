file(GLOB JKQTMATHTEXT_SOURCES jkqtcommon/*.cpp jkqtmathtext/*.cpp
     jkqtmathtext/nodes/*.cpp jkqtmathtext/parsers/*.cpp)

add_library(qon_mathtext STATIC ${JKQTMATHTEXT_SOURCES}
                                jkqtmathtext/resources/xits.qrc)
set_target_properties(qon_mathtext PROPERTIES AUTOMOC ON AUTORCC ON)
target_include_directories(qon_mathtext SYSTEM
                           PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(qon_mathtext PRIVATE JKQTMATHTEXT_COMPILED_WITH_XITS)
target_link_libraries(qon_mathtext PUBLIC Qt${QT_VERSION_MAJOR}::Widgets)
if(MSVC)
  target_compile_options(qon_mathtext PRIVATE /utf-8)
  target_compile_definitions(qon_mathtext PRIVATE _USE_MATH_DEFINES NOMINMAX)
endif()
