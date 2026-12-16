#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

#include <memory>

class QLockFile;
class Sprite;

// Cópia de recuperação deixada por uma sessão que não terminou normalmente.
struct RecoveryEntry
{
    QString id;
    QString projectFile;  // <pasta>/<id>.pxa
    QString originalPath; // arquivo do projeto quando a cópia foi feita (vazio = nunca salvo)
    QString name;         // nome mostrado; id quando o .json está ilegível
    QDateTime savedAt;    // inválido quando o .json está ilegível
};

// Autosave de recuperação de uma janela: <id>.pxa + <id>.json numa pasta, protegidos por
// <id>.lock (QLockFile) enquanto a sessão existe. Saída normal apaga os três arquivos; depois
// de um travamento sobram .pxa/.json com trava morta, e orphans() os encontra.
class RecoverySession
{
public:
    explicit RecoverySession(const QString& dir);
    ~RecoverySession();
    RecoverySession(const RecoverySession&) = delete;
    RecoverySession& operator=(const RecoverySession&) = delete;

    QString id() const { return id_; }
    bool isActive() const;
    bool save(const Sprite& sprite, const QString& originalPath, const QString& name, QString* error);
    void clear();
    bool hasSnapshot() const;

    static QString defaultDir();
    static QList<RecoveryEntry> orphans(const QString& dir);
    static void discard(const QString& dir, const QString& id);

private:
    QString path(const QString& suffix) const;

    QString dir_;
    QString id_;
    std::unique_ptr<QLockFile> lock_;
};
