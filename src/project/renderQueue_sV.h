/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/
#ifndef RENDERQUEUE_SV_H
#define RENDERQUEUE_SV_H

#include <chrono>
#include <condition_variable>
#include <deque>
#include <map>
#include <mutex>

/**
  \brief Jobs for the render workers (spec 006, 6b). Thread-safe.

  pop() blocks until a job is there or the queue is closed.
  */
template<class Job>
class WorkQueue_sV
{
public:
    void push(Job job)
    {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_jobs.push_back(std::move(job));
        }
        m_cond.notify_one();
    }
    /// False when the queue is closed; remaining jobs are dropped
    bool pop(Job &job)
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        m_cond.wait(lock, [this]() { return m_closed || !m_jobs.empty(); });
        if (m_closed) {
            return false;
        }
        job = std::move(m_jobs.front());
        m_jobs.pop_front();
        return true;
    }
    /// Wakes all waiting workers; pop() returns false from now on
    void close()
    {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_closed = true;
        }
        m_cond.notify_all();
    }

private:
    std::mutex m_mutex;
    std::condition_variable m_cond;
    std::deque<Job> m_jobs;
    bool m_closed = false;
};

/**
  \brief Results that are finished in any order and taken in order 0, 1, 2, … (spec 006, 6b).
  Thread-safe.
  */
template<class T>
class ReorderBuffer_sV
{
public:
    void put(int index, T value)
    {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_results[index] = std::move(value);
        }
        m_cond.notify_all();
    }
    /// Takes result next() if it arrives within \c timeoutMs; false otherwise
    bool takeNext(T &value, int timeoutMs)
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        if (!m_cond.wait_for(lock, std::chrono::milliseconds(timeoutMs),
                             [this]() { return m_results.count(m_next) > 0; })) {
            return false;
        }
        auto it = m_results.find(m_next);
        value = std::move(it->second);
        m_results.erase(it);
        m_next++;
        return true;
    }
    /// The first result to take (before any put(); e.g. a resumed render starts later)
    void startAt(int index)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_next = index;
    }
    /// Index of the next result to take
    int next() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_next;
    }
    /// Finished results that are waiting for earlier ones
    int waiting() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return int(m_results.size());
    }

private:
    mutable std::mutex m_mutex;
    std::condition_variable m_cond;
    std::map<int, T> m_results;
    int m_next = 0;
};

#endif // RENDERQUEUE_SV_H
