#pragma once

#include <condition_variable>
#include <mutex>

// Portable counting semaphore (C++17).
// Replaces POSIX sem_t whose sem_init/sem_destroy are deprecated on macOS.
class Semaphore {
public:
    explicit Semaphore(int initial = 0) : m_count(initial) {}

    void post() {
        { std::lock_guard<std::mutex> lk(m_mutex); ++m_count; }
        m_cv.notify_one();
    }

    void wait() {
        std::unique_lock<std::mutex> lk(m_mutex);
        m_cv.wait(lk, [this] { return m_count > 0; });
        --m_count;
    }

    // Returns true and decrements if count > 0, false otherwise (non-blocking).
    bool try_wait() {
        std::lock_guard<std::mutex> lk(m_mutex);
        if (m_count > 0) { --m_count; return true; }
        return false;
    }

    int value() {
        std::lock_guard<std::mutex> lk(m_mutex);
        return m_count;
    }

private:
    std::mutex              m_mutex;
    std::condition_variable m_cv;
    int                     m_count;
};
