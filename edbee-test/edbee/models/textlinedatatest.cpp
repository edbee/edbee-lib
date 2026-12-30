// edbee - Copyright (c) 2012-2025 by Rick Blommers and contributors
// SPDX-License-Identifier: MIT

#include "textlinedatatest.h"

#include "edbee/models/textdocument.h"
#include "edbee/models/textlinedata.h"
#include "edbee/views/textselection.h"
#include "edbee/texteditorcontroller.h"
#include "edbee/texteditorwidget.h"

#include "edbee/debug.h"

namespace edbee {

static QString filledTestString( const TextLineDataManager& ldm)
{
    QString str;
    for (size_t i = 0; i < ldm.length(); ++i) {
        if (ldm.at(i)) {
            str.append("X");
        } else {
            str.append("-");
        }
    }
    return str;
}


/// Detecting 'destructor' and destroy calls
class DestructorTestList : public TextLineDataList
{
public:
    DestructorTestList(int& destroyRef, int& destructorRef)
        : destroyCallCountRef_(destroyRef)
        , destructorCallCountRef_(destructorRef) {}

    virtual ~DestructorTestList()
    {
        ++destructorCallCountRef_;
    }

    virtual void destroy(TextLineDataManager* manager)
    {
        Q_UNUSED(manager);
        ++destroyCallCountRef_;
    }

private:
    int& destroyCallCountRef_;
    int& destructorCallCountRef_;
};


/// Tests the line data manager
void TextLineDataTest::testLineDataManager()
{
    TextLineDataManager ldm;
    testEqual(filledTestString(ldm ), "-");

    // insert a line
    ldm.fillWithEmpty(0, 0, 2);
    testEqual(filledTestString(ldm ), "---");

    // set an item
    int destroyCount = 0;
    int destructCount = 0;
    DestructorTestList* list = new DestructorTestList(destroyCount, destructCount);
    ldm.giveList(1, list);
    testEqual(filledTestString(ldm), "-X-");
    testEqual(destroyCount, 0);
    testEqual(destructCount, 0);

    // inserting an item should move the data items
    ldm.fillWithEmpty(1, 0, 1);
    testEqual(filledTestString(ldm), "--X-");
    testEqual(destroyCount, 0);
    testEqual(destructCount, 0);

    // taking a list item sould not call the destructor or destroy method
    testEqual((quintptr)list, (quintptr)ldm.takeList(2));
    testEqual(filledTestString(ldm ), "----");
    testEqual(destroyCount, 0);
    testEqual(destructCount, 0);

    // giving a list back should work
    ldm.giveList(1, list);
    testEqual( filledTestString(ldm), "-X--");
    testEqual(destroyCount, 0);
    testEqual(destructCount, 0);

    // fill with empty call destroy and the destructor of the list
    ldm.fillWithEmpty(1, 2, 0);
    testEqual(filledTestString(ldm), "--");
    testEqual(destroyCount, 1 );
    testEqual( destructCount, 1);
    qDebug() << "E";
}

/// References issue #66 github
/// Calling setText() with a shorter text (less lines) then the original
/// - Undo it
/// - Cut a text (I suspect multiple lines)
/// - And call setText() again with a shorter text
void TextLineDataTest::testSetTextLineDataIssue66()
{
    TextEditorWidget widget;
    TextDocument* doc = widget.textDocument();
    TextEditorController* controller = widget.controller();
    TextLineDataManager* tdm = doc->lineDataManager();

    doc->setText("a\nb\nc");
    testEqual(filledTestString(*tdm), "---");

    doc->setText("a\nb");
    testEqual(filledTestString(*tdm), "--");

    controller->undo();
    testEqual(filledTestString(*tdm), "---");

    doc->setText("a");
}


/// Undo and redo change the text and the line data one after the other, so textChanged listeners
/// (like the renderer) can ask for the data of a line that has no entry
void TextLineDataTest::testGetLineDataDuringUndoAndRedo()
{
    TextEditorWidget widget;
    TextDocument* doc = widget.textDocument();
    TextEditorController* controller = widget.controller();
    TextLineDataManager* tdm = doc->lineDataManager();

    bool lineWithoutEntrySeen = false;
    connect(doc, &TextDocument::textChanged, this, [&]() {
        size_t lastLine = doc->lineCount() - 1;
        if (lastLine >= tdm->length()) { lineWithoutEntrySeen = true; }
        testTrue(doc->getLineData(lastLine, LineAppendTextLayoutFormatListField) == nullptr);
    });

    // redo of an edit that adds lines
    doc->setText("a");
    controller->replace(0, 1, "a\nb\nc", 0);
    controller->undo();
    testEqual(doc->text(), "a");
    lineWithoutEntrySeen = false;
    controller->redo();
    testTrue(lineWithoutEntrySeen);
    testEqual(doc->text(), "a\nb\nc");
    testEqual(filledTestString(*tdm), "---");

    // undo of a setText that removed lines
    doc->setText("a");
    lineWithoutEntrySeen = false;
    controller->undo();
    testTrue(lineWithoutEntrySeen);
    testEqual(doc->text(), "a\nb\nc");
    testEqual(filledTestString(*tdm), "---");

    // undo of a newline typed at two carets
    doc->setText("abcdef");
    controller->moveCaretToOffset(1, false);
    controller->addCaretAtOffset(4);
    controller->replaceSelection("\n");
    testEqual(filledTestString(*tdm), "---");
    lineWithoutEntrySeen = false;
    controller->undo();
    testTrue(lineWithoutEntrySeen);
    testEqual(doc->text(), "abcdef");
    testEqual(filledTestString(*tdm), "-");
}

} // edbee
