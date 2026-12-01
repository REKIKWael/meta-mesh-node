// Transforme SIGTERM et SIGINT en signal Qt, sans gestionnaire de signal Unix.
// Les deux signaux sont bloqués ; le noyau les dépose dans un descripteur de
// fichier (signalfd) que la boucle d'événements de Qt surveille comme un socket.
#pragma once

#include <QObject>

class QSocketNotifier;

class SignalWatcher : public QObject
{
    Q_OBJECT

public:
    // À appeler au tout début de main(), avant la création de tout thread :
    // un thread hérite du masque de signaux du thread qui le crée.
    static bool blockTerminationSignals();

    explicit SignalWatcher(QObject *parent = nullptr);
    ~SignalWatcher() override;

    bool isValid() const { return m_fd >= 0; }

signals:
    void terminationRequested(int signalNumber);

private:
    int m_fd = -1;
    QSocketNotifier *m_notifier = nullptr;
};
