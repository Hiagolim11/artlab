#include "SelectionCommand.h"

#include "Document.h"

SelectionCommand::SelectionCommand(Document* doc, QRect before, QRect after, QUndoCommand* parent)
    : QUndoCommand(parent)
    , doc_(doc)
    , before_(before)
    , after_(after)
{
}

void SelectionCommand::undo()
{
    doc_->setSelection(before_);
}

void SelectionCommand::redo()
{
    doc_->setSelection(after_);
}
