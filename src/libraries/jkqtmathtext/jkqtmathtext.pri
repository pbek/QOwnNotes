INCLUDEPATH += $$PWD
SOURCES += $$files($$PWD/jkqtcommon/*.cpp) \
           $$files($$PWD/jkqtmathtext/*.cpp) \
           $$files($$PWD/jkqtmathtext/nodes/*.cpp) \
           $$files($$PWD/jkqtmathtext/parsers/*.cpp)
HEADERS += $$files($$PWD/jkqtcommon/*.h) \
           $$files($$PWD/jkqtmathtext/*.h) \
           $$files($$PWD/jkqtmathtext/nodes/*.h) \
           $$files($$PWD/jkqtmathtext/parsers/*.h)
RESOURCES += $$PWD/jkqtmathtext/resources/xits.qrc
DEFINES += JKQTMATHTEXT_COMPILED_WITH_XITS
win32-msvc* {
    DEFINES += _USE_MATH_DEFINES NOMINMAX
    QMAKE_CXXFLAGS += /utf-8
}
