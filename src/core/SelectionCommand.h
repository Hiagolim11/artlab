#pragma once

#include <QRect>
#include <QUndoCommand>

class Document;

// Troca a seleção entre "antes" e "depois". Usado como filho de comandos compostos.
class SelectionCommand : public QUndoCommand
{
public:
    SelectionCommand(Document* doc, QRect before, QRect after, QUndoCommand* parent = nullptr);
    void undo() override;
    void redo() override;

private:
    Document* doc_;
    QRect before_;
    QRect after_;
};
