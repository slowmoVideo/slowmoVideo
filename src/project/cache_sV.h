/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef CACHE_SV_H
#define CACHE_SV_H

#include <QtCore/QHash>
#include <QtCore/QMutex>
#include <QtCore/QString>

#include <functional>
#include <future>
#include <list>
#include <memory>

/**
  Memory tier of the cache (spec 005): least-recently-used entries within a byte budget.

  Thread-safe. Values are shared and immutable; a value stays valid for its users after it
  was evicted. Keys name what produced the value, e.g.
  "frame:<source fingerprint>:<frame>:<size>" or "flow:<source fingerprint>:<from>-<to>:<size>:<algorithm>".
  A key must always be used with the same value type.
  */
class Cache_sV
{
public:
    struct Stats {
        qint64 bytes = 0;
        qint64 budget = 0;
        int entries = 0;
        qint64 hits = 0;
        qint64 misses = 0;
        qint64 evictions = 0;
    };

    /// The process-wide cache; its budget comes from the preferences (memoryBudget()).
    static Cache_sV &instance();
    /// Budget from the preferences: a share of the RAM (default 25 %, spec 005 Q3)
    static qint64 memoryBudget();
    static int memoryBudgetPercent();
    static void setMemoryBudgetPercent(int percent);
    /// Installed RAM in bytes (0 if unknown)
    static qint64 totalRam();

    explicit Cache_sV(qint64 budgetBytes);

    qint64 budget() const;
    /// Changes the budget; evicts entries if the cache is now too large
    void setBudget(qint64 bytes);

    template<class T>
    std::shared_ptr<const T> get(const QString &key)
    {
        return std::static_pointer_cast<const T>(getRaw(key));
    }

    /// Stores the value; values larger than the budget are not stored.
    template<class T>
    void put(const QString &key, std::shared_ptr<const T> value, qint64 cost)
    {
        putRaw(key, std::static_pointer_cast<const void>(value), cost);
    }

    /**
      Returns the cached value, or computes, stores and returns it. If another thread is
      computing the same key, waits for its result instead of computing it again.
      Exceptions of compute() are passed on to all callers waiting for that key.
      */
    template<class T>
    std::shared_ptr<const T> getOrCompute(const QString &key, const std::function<std::shared_ptr<const T>()> &compute,
                                          const std::function<qint64(const T &)> &cost)
    {
        return std::static_pointer_cast<const T>(getOrComputeRaw(key, [&]() -> std::pair<std::shared_ptr<const void>, qint64> {
            std::shared_ptr<const T> value = compute();
            return std::make_pair(std::static_pointer_cast<const void>(value), value ? cost(*value) : 0);
        }));
    }

    bool contains(const QString &key) const;
    void remove(const QString &key);
    /// Removes all entries whose key starts with the prefix
    void removePrefix(const QString &prefix);
    void clear();
    Stats stats() const;

private:
    struct Entry {
        std::shared_ptr<const void> value;
        qint64 cost;
        std::list<QString>::iterator position;
    };
    using Raw = std::pair<std::shared_ptr<const void>, qint64>;

    std::shared_ptr<const void> getRaw(const QString &key);
    void putRaw(const QString &key, std::shared_ptr<const void> value, qint64 cost);
    std::shared_ptr<const void> getOrComputeRaw(const QString &key, const std::function<Raw()> &compute);
    void insertLocked(const QString &key, std::shared_ptr<const void> value, qint64 cost);
    void removeLocked(const QString &key);
    void evictLocked();

    mutable QMutex m_mutex;
    QHash<QString, Entry> m_entries;
    std::list<QString> m_order; ///< Most recently used first
    QHash<QString, std::shared_future<std::shared_ptr<const void> > > m_inFlight;
    Stats m_stats;
};

#endif // CACHE_SV_H
