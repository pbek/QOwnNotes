#ifndef QOWNNOTES_PCH_H
#define QOWNNOTES_PCH_H

#if defined __cplusplus
/* Add C++ includes here */

#if defined(HAVE_LIBSECRET)
// Include GLib through libsecret before Qt defines its signals macro.
#include <libsecret/secret.h>
#endif

#include <QDateTime>
#include <QDebug>
#include <QDialog>
#include <QDir>
#include <QFileSystemWatcher>
#include <QHash>
#include <QJsonObject>
#include <QKeySequence>
#include <QLabel>
#include <QList>
#include <QLoggingCategory>
#include <QMainWindow>
#include <QMetaType>
#include <QObject>
#include <QPair>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QSyntaxHighlighter>
#include <QSystemTrayIcon>
#include <QTimer>
#include <QVector>
#include <QWidget>
#include <string>
#include <utility>

#include "services/settingsservice.h"

#endif

#endif    // QOWNNOTES_PCH_H
