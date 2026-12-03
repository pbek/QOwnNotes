#include "test_fakevim.h"

#include <QPlainTextEdit>
#include <QTest>
#include <QTextCursor>

#include "libraries/fakevim/fakevim/fakevimhandler.h"

using FakeVim::Internal::FakeVimHandler;

void TestFakeVim::readOnlyCommands() {
    const QString original = QStringLiteral("first line\nsecond line");
    QPlainTextEdit editor(original);
    FakeVimHandler vim(&editor);
    vim.installEventFilter();
    vim.setupWidget();
    editor.setReadOnly(true);

    QTest::keyClick(&editor, Qt::Key_Delete);
    QCOMPARE(editor.toPlainText(), original);
    QTest::keyClick(&editor, Qt::Key_X);
    QCOMPARE(editor.toPlainText(), original);
    QTest::keyClicks(&editor, "dd");
    QCOMPARE(editor.toPlainText(), original);
    vim.handleReplay(QStringLiteral("dd"));
    vim.handleInput(QStringLiteral("x"));
    QCOMPARE(editor.toPlainText(), original);
    QVERIFY(!editor.document()->isModified());

    editor.setTextInteractionFlags(editor.textInteractionFlags() | Qt::TextSelectableByKeyboard);
    QTest::keyClick(&editor, Qt::Key_Right, Qt::ShiftModifier);
    QCOMPARE(editor.textCursor().selectedText(), QStringLiteral("f"));

    editor.setReadOnly(false);
    editor.moveCursor(QTextCursor::Start);
    QTest::keyClick(&editor, Qt::Key_X);
    QCOMPARE(editor.toPlainText(), QStringLiteral("irst line\nsecond line"));
}

void TestFakeVim::lockingCancelsPendingInput() {
    const QString original = QStringLiteral("first line\nsecond line");
    QPlainTextEdit editor(original);
    FakeVimHandler vim(&editor);
    vim.installEventFilter();
    vim.setupWidget();
    vim.handleCommand(QStringLiteral("nnoremap zx x"));
    vim.handleCommand(QStringLiteral("nnoremap zxx dd"));

    // The shorter mapping would execute after the mapping timeout. Unlocking
    // before that timeout must not bring the pending edit back.
    QTest::keyClicks(&editor, "zx");
    QCOMPARE(editor.toPlainText(), original);
    editor.setReadOnly(true);
    editor.setReadOnly(false);
    QTest::qWait(1100);
    QCOMPARE(editor.toPlainText(), original);

    QTest::keyClick(&editor, Qt::Key_X);
    QCOMPARE(editor.toPlainText(), QStringLiteral("irst line\nsecond line"));

    vim.handleCommand(QStringLiteral("nunmap zx"));
    vim.handleCommand(QStringLiteral("nunmap zxx"));
}
