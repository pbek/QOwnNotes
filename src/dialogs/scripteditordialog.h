#pragma once

#include <QDialog>

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;

class ScriptEditorDialog : public QDialog {
    Q_OBJECT

   public:
    // An empty path starts a new script in the local scripts folder.
    explicit ScriptEditorDialog(QWidget *parent, const QString &path = {}, bool enabled = false);
    bool load();
    QString savedPath() const { return _savedPath; }
    static QString localScriptsPath();
    static QString documentationUrl();

   protected:
    void reject() override;

   private:
    QString targetPath() const;
    QByteArray source() const;
    bool checkSource();
    void save();
    void selectTemplate(int index);
    void updateEditorStatus();
    void showMessage(const QString &message);

    QComboBox *_templates = nullptr;
    QLineEdit *_fileName = nullptr;
    QLabel *_description = nullptr;
    QLabel *_message = nullptr;
    QLabel *_position = nullptr;
    QPlainTextEdit *_editor = nullptr;
    QPushButton *_saveButton = nullptr;
    QPushButton *_checkButton = nullptr;
    QString _path;
    QString _canonicalPath;
    QString _savedPath;
    QByteArray _original;
    QByteArray _lineEnding = "\n";
    bool _hasBom = false;
    bool _enabled;
    int _templateIndex = 0;
};
