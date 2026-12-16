#include "DialogPresentation.h"

#include "UiMode.h"

#include <QBoxLayout>
#include <QDialog>
#include <QEvent>
#include <QKeyEvent>
#include <QMessageBox>
#include <QScreen>
#include <QScrollArea>

namespace {

// Voltar fecha o diálogo como Cancelar. A tecla chega ao diálogo quando o campo com foco não a usa.
class BackRejects : public QObject
{
public:
    explicit BackRejects(QDialog* dialog)
        : dialog_(dialog)
    {
        dialog_->installEventFilter(this);
    }

    bool eventFilter(QObject* watched, QEvent* ev) override
    {
        if (watched == dialog_ && (ev->type() == QEvent::KeyPress || ev->type() == QEvent::KeyRelease)
            && static_cast<QKeyEvent*>(ev)->key() == Qt::Key_Back) {
            if (ev->type() == QEvent::KeyPress)
                dialog_->reject();
            return true;
        }
        return false;
    }

private:
    QDialog* dialog_;
};

} // namespace

DialogStyle dialogStyleFor(QSize available, bool touch)
{
    if (touch && (available.width() < 900 || available.height() < 600))
        return DialogStyle::FullScreen;
    return DialogStyle::Window;
}

QWidget* touchDialogBody(QDialog* dialog)
{
    if (!touchUi())
        return dialog;
    auto* layout = qobject_cast<QBoxLayout*>(dialog->layout());
    if (!layout)
        layout = new QVBoxLayout(dialog);
    auto* area = new QScrollArea(dialog);
    area->setObjectName(QStringLiteral("dialog-body"));
    area->setFrameShape(QFrame::NoFrame);
    area->setWidgetResizable(true);
    auto* body = new QWidget(area);
    area->setWidget(body);
    layout->addWidget(area, 1);
    return body;
}

void addDialogButtons(QDialog* dialog, QWidget* buttons)
{
    // Sem toque o layout do diálogo é o do conteúdo; com toque é o de fora da área rolável.
    if (auto* layout = qobject_cast<QBoxLayout*>(dialog->layout()))
        layout->addWidget(buttons);
}

int execDialog(QDialog& dialog)
{
    const bool touch = touchUi();
    if (touch)
        enlargeForTouch(&dialog);
    const QScreen* screen = dialog.screen();
    const QSize available = screen ? screen->availableGeometry().size() : QSize();
    if (!qobject_cast<QMessageBox*>(&dialog) && dialogStyleFor(available, touch) == DialogStyle::FullScreen)
        dialog.setWindowState(dialog.windowState() | Qt::WindowMaximized);
    BackRejects back(&dialog);
    return dialog.exec();
}
