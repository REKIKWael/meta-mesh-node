#pragma once

#include "document.h"

#include <QObject>
#include <QProcess>
#include <QTimer>

// Lance l'un après l'autre les quatre outils qui décrivent le nœud, puis émet
// finished(). Un outil absent, en échec ou trop long (5 s) laisse une sortie
// vide : buildDocument() la remplace par [].
class ToolRunner : public QObject
{
    Q_OBJECT
public:
    explicit ToolRunner(QObject *parent = nullptr);

    // Sans effet si les outils tournent déjà
    void start();
    bool isRunning() const { return m_step >= 0; }

signals:
    void finished(const ToolOutputs &outputs);

private:
    void runStep();
    void stepDone(bool ok);

    QProcess m_process;
    QTimer m_timeout;
    int m_step = -1;            // -1 : au repos
    ToolOutputs m_outputs;
};
