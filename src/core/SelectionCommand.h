#pragma once

#include <QRegion>
#include <QUndoCommand>

class Document;

// Troca a seleção entre "antes" e "depois". Usado como filho de comandos compostos.
class SelectionCommand : public QUndoCommand
{
public:
    SelectionCommand(Document* doc, QRegion before, QRegion after, QUndoCommand* parent = nullptr);
    void undo() override;
    void redo() override;

private:
    Document* doc_;
    QRegion before_;
    QRegion after_;
};
