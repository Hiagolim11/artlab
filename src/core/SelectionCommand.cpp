#include "SelectionCommand.h"

#include "Document.h"

#include <utility>

SelectionCommand::SelectionCommand(Document* doc, QRegion before, QRegion after, QUndoCommand* parent)
    : QUndoCommand(parent)
    , doc_(doc)
    , before_(std::move(before))
    , after_(std::move(after))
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
