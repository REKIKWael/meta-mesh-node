#include "toolcache.h"

bool ToolCache::isStale(qint64 nowMs) const
{
    return !hasData() || nowMs - m_storedAtMs >= m_maxAgeMs;
}

qint64 ToolCache::ageMs(qint64 nowMs) const
{
    return hasData() ? nowMs - m_storedAtMs : -1;
}

void ToolCache::store(const ToolOutputs &outputs, qint64 nowMs)
{
    m_outputs = outputs;
    m_storedAtMs = nowMs;
}
