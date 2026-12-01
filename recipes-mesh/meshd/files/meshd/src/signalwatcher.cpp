#include "signalwatcher.h"

#include <QSocketNotifier>

#include <csignal>
#include <sys/signalfd.h>
#include <unistd.h>

// Les signaux d'arrêt traités par meshd
static sigset_t terminationSignals()
{
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGTERM);   // systemctl stop
    sigaddset(&set, SIGINT);    // Ctrl+C dans un terminal
    return set;
}

bool SignalWatcher::blockTerminationSignals()
{
    const sigset_t set = terminationSignals();
    return pthread_sigmask(SIG_BLOCK, &set, nullptr) == 0;
}

SignalWatcher::SignalWatcher(QObject *parent)
    : QObject(parent)
{
    const sigset_t set = terminationSignals();
    m_fd = signalfd(-1, &set, SFD_NONBLOCK | SFD_CLOEXEC);
    if (m_fd < 0)
        return;

    // Le descripteur devient lisible quand un signal arrive
    m_notifier = new QSocketNotifier(m_fd, QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, [this] {
        signalfd_siginfo info;
        while (::read(m_fd, &info, sizeof info) == sizeof info)
            emit terminationRequested(int(info.ssi_signo));
    });
}

SignalWatcher::~SignalWatcher()
{
    delete m_notifier;          // d'abord ne plus surveiller le descripteur
    if (m_fd >= 0)
        ::close(m_fd);
}
