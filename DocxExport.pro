QT += quick widgets core gui qml xml

CONFIG += c++11

INCLUDEPATH += \
    F:/360Downloads/app/Qt5.12.8/5.12.8/msvc2015_64/include/QtGui/5.12.8 \
    F:/360Downloads/app/Qt5.12.8/5.12.8/msvc2015_64/include/QtCore/5.12.8

DEFINES += QT_DEPRECATED_WARNINGS

SOURCES += \
        docxhelper.cpp \
        main.cpp

HEADERS += \
        docxhelper.h


RESOURCES += qml.qrc

QML_IMPORT_PATH =
QML_DESIGNER_IMPORT_PATH =

qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin

!isEmpty(target.path): INSTALLS += target

message("========== Qt Information ==========")
message("Qt Version: " $$[QT_VERSION])
message("Qt Headers: " $$[QT_INSTALL_HEADERS])
message("Qt Libraries: " $$[QT_INSTALL_LIBS])
message("====================================")
