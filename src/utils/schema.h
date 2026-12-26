/*
 * Copyright (c) 2014-2026 Patrizio Bekerle -- <patrizio@bekerle.com>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; version 2 of the License.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License
 * for more details.
 *
 */

#pragma once

#include <libraries/qmarkdowntextedit/markdownhighlighter.h>

#include <QString>
#include <QStringList>
#include <QTextCharFormat>
#include <QVariant>

#include "services/settingsservice.h"

namespace Utils {

namespace Schema {
/**
 * @brief The Settings class
 *
 * This exists to centralize schema settings access, reducing redundant
 * work whenever possible.
 */
class Settings {
   public:
    Settings();

    const QStringList& defaultSchemaKeys() const;
    const QSettings& defaultSchemaSettings() const;

    QString currentSchemaKey() const;
    bool currentSchemaIsDefault() const;

    QStringList getSchemaKeys(const QString& schema) const;

    QVariant getSchemaValue(const QString& key, const QVariant& defaultValue = QVariant(),
                            QString schemaKey = QString()) const;
    QFont getFont(int index, QString schemaKey = QString()) const;
    QColor getForegroundColor(int index, QString schemaKey = QString()) const;
    QColor getBackgroundColor(int index, QString schemaKey = QString()) const;
    bool currentSchemaIsDark() const;

    void setFormatStyle(MarkdownHighlighter::HighlighterState index, QTextCharFormat& format,
                        QString schemaKey = QString()) const;

    QFont getEditorTextFont() const;
    QFont getEditorFixedFont() const;
    QFont getEditorFont(int index) const;

    void adaptFontSize(int index, QFont& font, QString schemaKey = QString()) const;

   private:
    const QSettings _defaultSchemaSettings;
    QMap<QString, int> _defaultSchemaSubkeys;
    QStringList _defaultSchemaKeysList;
    QVector<QStringList> _defaultSchemaSubkeylists;
    mutable QFont _defaultTextEditFont;
    mutable bool _defaultFontSet;
};

extern Settings* schemaSettings;
const int TextPresetIndex = -1;
const int LinkHoverPresetIndex = -2;
const int CalloutNotePresetIndex = -3;
const int CalloutTipPresetIndex = -4;
const int CalloutWarningPresetIndex = -5;

// Callout accents only have a foreground color
bool isCalloutPreset(int index);

QString textSettingsKey(const QString& key, int index);

QString encodeCssTextCharFormat(const QTextCharFormat& format);

QString encodeCssStyleForState(MarkdownHighlighter::HighlighterState index, const QString& htmlTag);

QString encodeCssFont(const QFont& refFont);

QString getSchemaStyles();

QString lightEditorSchemaKey();
}    // namespace Schema
}    // namespace Utils
