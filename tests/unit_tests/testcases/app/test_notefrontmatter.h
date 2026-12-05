#pragma once

#include <QObject>

class TestNoteFrontMatter : public QObject {
    Q_OBJECT

   private Q_SLOTS:
    void readTypes();
    void preserveSource();
    void addAndRemove();
    void invalidEdits();
    void unsupportedYaml_data();
    void unsupportedYaml();
    void panelEdits();
    void panelTypedFields();
    void panelListItems();
    void panelPropertyNameSuggestions();
    void panelRejectsStaleEdit();
};
