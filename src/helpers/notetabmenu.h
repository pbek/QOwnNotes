#pragma once

#include <QCoreApplication>
#include <QStringList>

namespace NoteTabMenu {
inline QString orderSetting() { return QStringLiteral("noteTabMenuOrder"); }
inline QString hiddenSetting() { return QStringLiteral("hiddenNoteTabMenuActions"); }

inline QString togglePinId() { return QStringLiteral("toggle-pin"); }
inline QString closeOthersId() { return QStringLiteral("close-others"); }
inline QString closeTabId() { return QStringLiteral("close-tab"); }

inline QStringList defaultOrder() { return {togglePinId(), closeOthersId(), closeTabId()}; }

inline QString label(const QString &id) {
    if (id == togglePinId()) {
        return QCoreApplication::translate("NoteTabManager", "Toggle note pinning");
    }
    if (id == closeOthersId()) {
        return QCoreApplication::translate("NoteTabManager", "Close other note tabs");
    }
    if (id == closeTabId()) {
        return QCoreApplication::translate("NoteTabManager", "Close note tab");
    }
    return {};
}

inline QStringList orderedActions(const QStringList &storedOrder) {
    QStringList remaining = defaultOrder();
    QStringList ordered;
    for (const auto &id : storedOrder) {
        // Ignore retired or duplicate IDs; append actions not saved by older versions.
        if (remaining.removeOne(id)) {
            ordered.append(id);
        }
    }
    return ordered + remaining;
}

inline QStringList visibleActions(const QStringList &storedOrder, const QStringList &hidden) {
    QStringList visible = orderedActions(storedOrder);
    for (const auto &id : hidden) {
        visible.removeOne(id);
    }
    return visible;
}
}    // namespace NoteTabMenu
