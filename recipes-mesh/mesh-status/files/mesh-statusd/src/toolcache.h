#pragma once

#include "document.h"

#include <QtGlobal>

// Dernières sorties des outils et leur date. Sous émulation, lancer les trois
// outils coûte environ 1 s de processeur : on ne les relance que si leurs
// sorties ont plus de maxAgeMs. Le temps est passé en paramètre (horloge
// monotone, en ms), pour que les tests n'attendent pas.
class ToolCache
{
public:
    explicit ToolCache(qint64 maxAgeMs) : m_maxAgeMs(maxAgeMs) {}

    bool hasData() const { return m_storedAtMs >= 0; }
    // Vrai si le cache est vide, ou plus vieux que maxAgeMs
    bool isStale(qint64 nowMs) const;
    // Âge des sorties en ms, -1 si le cache est vide
    qint64 ageMs(qint64 nowMs) const;

    void store(const ToolOutputs &outputs, qint64 nowMs);
    const ToolOutputs &outputs() const { return m_outputs; }

private:
    qint64 m_maxAgeMs;
    qint64 m_storedAtMs = -1;
    ToolOutputs m_outputs;
};
