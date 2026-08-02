#ifndef FINCORE_LOCK_H
#define FINCORE_LOCK_H

// Minimal RAII mutex, implemented natively per platform instead of with
// std::mutex: the Windows build here targets a MinGW.org GCC 6.3.0 toolchain
// with no <thread>/<mutex> implementation at all (no win32 pthread shim), so
// std::mutex doesn't compile there. A real POSIX toolchain (Linux/macOS, used
// for e.g. a Docker/Render deployment) does have std::mutex, but pthread
// keeps this file's two platform branches symmetric and dependency-free.

#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

// windows.h (via wingdi.h) defines ERROR as a macro, which collides with
// Banking::LogLevel::ERROR in logger.h. Nothing in this codebase needs the
// Win32 ERROR macro, so drop it.
#ifdef ERROR
#undef ERROR
#endif

namespace Banking {

class Mutex {
public:
    Mutex() { InitializeCriticalSection(&cs); }
    ~Mutex() { DeleteCriticalSection(&cs); }
    Mutex(const Mutex&) = delete;
    Mutex& operator=(const Mutex&) = delete;

    void lock() { EnterCriticalSection(&cs); }
    void unlock() { LeaveCriticalSection(&cs); }

private:
    CRITICAL_SECTION cs;
};

} // namespace Banking

#else // POSIX

#include <pthread.h>

namespace Banking {

class Mutex {
public:
    Mutex() { pthread_mutex_init(&mtx, nullptr); }
    ~Mutex() { pthread_mutex_destroy(&mtx); }
    Mutex(const Mutex&) = delete;
    Mutex& operator=(const Mutex&) = delete;

    void lock() { pthread_mutex_lock(&mtx); }
    void unlock() { pthread_mutex_unlock(&mtx); }

private:
    pthread_mutex_t mtx;
};

} // namespace Banking

#endif

namespace Banking {

class LockGuard {
public:
    explicit LockGuard(Mutex& m) : mutex(m) { mutex.lock(); }
    ~LockGuard() { mutex.unlock(); }
    LockGuard(const LockGuard&) = delete;
    LockGuard& operator=(const LockGuard&) = delete;

private:
    Mutex& mutex;
};

} // namespace Banking

#endif // FINCORE_LOCK_H
