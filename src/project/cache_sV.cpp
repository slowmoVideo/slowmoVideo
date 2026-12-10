/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "cache_sV.h"

#include <QtCore/QSettings>

#include <unistd.h>

namespace {
const int DefaultMemoryPercent = 25;
}

Cache_sV &Cache_sV::instance()
{
    static Cache_sV cache(memoryBudget());
    return cache;
}

qint64 Cache_sV::totalRam()
{
    const long pages = sysconf(_SC_PHYS_PAGES);
    const long pageSize = sysconf(_SC_PAGE_SIZE);
    if (pages <= 0 || pageSize <= 0) {
        return 0;
    }
    return qint64(pages) * pageSize;
}

int Cache_sV::memoryBudgetPercent()
{
    const int percent = QSettings().value("cache/memoryPercent", DefaultMemoryPercent).toInt();
    return qBound(5, percent, 75);
}

void Cache_sV::setMemoryBudgetPercent(int percent)
{
    QSettings().setValue("cache/memoryPercent", qBound(5, percent, 75));
    instance().setBudget(memoryBudget());
}

qint64 Cache_sV::memoryBudget()
{
    const qint64 ram = totalRam();
    // Unknown RAM: 2 GiB
    return ram > 0 ? ram / 100 * memoryBudgetPercent() : qint64(2) << 30;
}

Cache_sV::Cache_sV(qint64 budgetBytes)
{
    m_stats.budget = budgetBytes;
}

qint64 Cache_sV::budget() const
{
    QMutexLocker lock(&m_mutex);
    return m_stats.budget;
}

void Cache_sV::setBudget(qint64 bytes)
{
    QMutexLocker lock(&m_mutex);
    m_stats.budget = bytes;
    evictLocked();
}

std::shared_ptr<const void> Cache_sV::getRaw(const QString &key)
{
    QMutexLocker lock(&m_mutex);
    auto it = m_entries.find(key);
    if (it == m_entries.end()) {
        m_stats.misses++;
        return nullptr;
    }
    m_stats.hits++;
    m_order.splice(m_order.begin(), m_order, it->position);
    return it->value;
}

void Cache_sV::putRaw(const QString &key, std::shared_ptr<const void> value, qint64 cost)
{
    QMutexLocker lock(&m_mutex);
    insertLocked(key, value, cost);
}

void Cache_sV::insertLocked(const QString &key, std::shared_ptr<const void> value, qint64 cost)
{
    removeLocked(key);
    if (!value || cost > m_stats.budget) {
        return;
    }
    m_order.push_front(key);
    m_entries.insert(key, Entry{value, cost, m_order.begin()});
    m_stats.bytes += cost;
    m_stats.entries = m_entries.size();
    evictLocked();
}

void Cache_sV::removeLocked(const QString &key)
{
    auto it = m_entries.find(key);
    if (it == m_entries.end()) {
        return;
    }
    m_stats.bytes -= it->cost;
    m_order.erase(it->position);
    m_entries.erase(it);
    m_stats.entries = m_entries.size();
}

void Cache_sV::evictLocked()
{
    while (m_stats.bytes > m_stats.budget && !m_order.empty()) {
        const QString key = m_order.back();
        removeLocked(key);
        m_stats.evictions++;
    }
}

std::shared_ptr<const void> Cache_sV::getOrComputeRaw(const QString &key, const std::function<Raw()> &compute)
{
    std::promise<std::shared_ptr<const void> > promise;
    {
        QMutexLocker lock(&m_mutex);
        auto it = m_entries.find(key);
        if (it != m_entries.end()) {
            m_stats.hits++;
            m_order.splice(m_order.begin(), m_order, it->position);
            return it->value;
        }
        auto flight = m_inFlight.find(key);
        if (flight != m_inFlight.end()) {
            m_stats.hits++;
            std::shared_future<std::shared_ptr<const void> > future = flight.value();
            lock.unlock();
            return future.get(); // rethrows the exception of the computing thread
        }
        m_stats.misses++;
        m_inFlight.insert(key, promise.get_future().share());
    }

    try {
        const Raw result = compute();
        QMutexLocker lock(&m_mutex);
        insertLocked(key, result.first, result.second);
        m_inFlight.remove(key);
        promise.set_value(result.first);
        return result.first;
    } catch (...) {
        QMutexLocker lock(&m_mutex);
        m_inFlight.remove(key);
        promise.set_exception(std::current_exception());
        throw;
    }
}

bool Cache_sV::contains(const QString &key) const
{
    QMutexLocker lock(&m_mutex);
    return m_entries.contains(key);
}

void Cache_sV::remove(const QString &key)
{
    QMutexLocker lock(&m_mutex);
    removeLocked(key);
}

void Cache_sV::removePrefix(const QString &prefix)
{
    QMutexLocker lock(&m_mutex);
    const QList<QString> keys = m_entries.keys();
    for (const QString &key : keys) {
        if (key.startsWith(prefix)) {
            removeLocked(key);
        }
    }
}

void Cache_sV::clear()
{
    QMutexLocker lock(&m_mutex);
    m_entries.clear();
    m_order.clear();
    m_stats.bytes = 0;
    m_stats.entries = 0;
}

Cache_sV::Stats Cache_sV::stats() const
{
    QMutexLocker lock(&m_mutex);
    return m_stats;
}
