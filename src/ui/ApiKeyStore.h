#pragma once

#include <QObject>
#include <QString>

#include <functional>
#include <memory>

// A chave do PixelLab de quem usa o ArtLab, guardada no cofre de senhas do sistema (QtKeychain: Gerenciador de
// Credenciais no Windows, Chaves no macOS, Secret Service/KWallet no Linux). Sem cofre, a chave fica só na
// memória até fechar o programa (persistent() == false). Nunca vai para QSettings, .pxa ou log.
class ApiKeyStore : public QObject
{
    Q_OBJECT
public:
    // Onde a chave mora. Assíncrono: os callbacks podem ser chamados na hora ou depois.
    struct Backend
    {
        virtual ~Backend() = default;
        // ok == false: cofre indisponível. ok com chave vazia: não há chave guardada.
        virtual void read(std::function<void(bool ok, const QString& key)> done) = 0;
        virtual void write(const QString& key, std::function<void(bool ok)> done) = 0;
        virtual void remove(std::function<void(bool ok)> done) = 0;
    };
    // QtKeychain, serviço "ArtLab", conta "pixellab-api-key".
    static std::unique_ptr<Backend> systemBackend();
    // Cofre que funciona só na memória deste processo (testes).
    static std::unique_ptr<Backend> memoryBackend();

    explicit ApiKeyStore(std::unique_ptr<Backend> backend, QObject* parent = nullptr);
    ~ApiKeyStore() override;

    void load();                     // lê do cofre e emite changed()
    void setKey(const QString& key); // tira espaços e quebras de linha; vazia = forget()
    void forget();                   // apaga do cofre e da memória

    QString key() const { return key_; }
    bool hasKey() const { return !key_.isEmpty(); }
    bool persistent() const { return persistent_; }

signals:
    void changed();

private:
    std::unique_ptr<Backend> backend_;
    std::shared_ptr<bool> alive_; // callbacks que chegam depois do fim do objeto não fazem nada
    QString key_;
    bool persistent_ = true;
};
