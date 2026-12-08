#include "toolrunner.h"

#include <QStringList>

#include <iterator>

namespace {

struct Command {
    const char *program;
    QStringList arguments;
    QByteArray input;           // écrit sur l'entrée standard de l'outil
};

// Les quatre outils, dans l'ordre de ToolOutputs
const Command Commands[] = {
    {"batctl", {"meshif", "bat0", "oj"}, {}},
    {"bridge", {"-j", "-batch", "-"}, "vlan show\nmdb show\n"},
    {"ip", {"-j", "-s", "link", "show", "master", "br0"}, {}},
    {"ip", {"-j", "addr", "show", "dev", "bat0"}, {}},
};
constexpr int StepCount = int(std::size(Commands));
constexpr int TimeoutMs = 5000;

}   // namespace

ToolRunner::ToolRunner(QObject *parent)
    : QObject(parent)
{
    m_process.setProcessChannelMode(QProcess::SeparateChannels);
    m_process.setStandardErrorFile(QProcess::nullDevice());
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(TimeoutMs);

    connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        stepDone(status == QProcess::NormalExit && code == 0);
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)       // pas de signal finished() dans ce cas
            stepDone(false);
    });
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        m_process.kill();                           // finished() suivra, en échec
    });
}

void ToolRunner::start()
{
    if (isRunning())
        return;
    m_outputs = ToolOutputs();
    m_step = 0;
    runStep();
}

void ToolRunner::runStep()
{
    const Command &command = Commands[m_step];
    m_process.start(QString::fromLatin1(command.program), command.arguments);
    if (!command.input.isEmpty())
        m_process.write(command.input);
    m_process.closeWriteChannel();
    m_timeout.start();
}

void ToolRunner::stepDone(bool ok)
{
    if (!isRunning())
        return;
    m_timeout.stop();
    const QByteArray output = ok ? m_process.readAllStandardOutput() : QByteArray();
    m_process.readAllStandardOutput();              // vide le tampon dans tous les cas

    switch (m_step) {
    case 0: m_outputs.originators = output; break;
    case 1: m_outputs.bridge = output; break;
    case 2: m_outputs.ports = output; break;
    case 3: m_outputs.addresses = output; break;
    }

    if (++m_step < StepCount) {
        // Lancement depuis la boucle d'événements : QProcess doit d'abord
        // finir de traiter la fin du processus précédent
        QMetaObject::invokeMethod(this, &ToolRunner::runStep, Qt::QueuedConnection);
        return;
    }
    m_step = -1;
    emit finished(m_outputs);
}
