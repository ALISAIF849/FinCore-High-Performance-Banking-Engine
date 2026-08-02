#ifndef WINLOCK_H
#define WINLOCK_H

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

// Minimal RAII mutex built on a native CRITICAL_SECTION.
// std::mutex isn't usable here: this toolchain (MinGW.org GCC 6.3.0) has no
// <thread>/<mutex> implementation at all (no win32 pthread shim).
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

#endif // WINLOCK_H
