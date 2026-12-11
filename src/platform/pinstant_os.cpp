// Pinstant platform layer for Scratch Everywhere!: OS paths, threads, timer.
// SPDX-License-Identifier: LGPL-3.0-or-later
// Paths: the engine's own files are served from memory under "romfs/" (see
// main.cpp), the project comes from the game folder ("game:"), and settings
// and caches go to the save folder ("save:").
#include <cstdint>
#include <string>
#include <os.hpp>
#include <thread.hpp>
#include <timer.hpp>
#include <pinstant/pin.h>

namespace OS {
bool toExit = false;
bool loadedSettings = false;
std::string *customProjectsPath = nullptr;
} // namespace OS

bool OS::init() { return true; }
void OS::deinit() {}
std::string OS::getPlatform() { return "Pinstant"; }
bool OS::isEnhancedPlatform() { return true; }
std::string OS::getFilesystemRootPrefix() { return ""; }
std::string OS::getConfigFolderLocation() { return "save:/scratch-everywhere/"; }
std::string OS::getScratchFolderLocation() { return "save:/"; } // upstream keeps its log.txt here
std::string OS::getRomFSLocation() { return "romfs/"; }
bool OS::isOnline() { return false; }
bool OS::initWifi() { return false; }
void OS::deInitWifi() {}
std::string OS::getUsername() { return "player"; }

// ------------------------------------------------------------ threads
// The SDK C++ library is single-threaded. A "thread" runs to completion when it
// is created (upstream only uses threads for background loading and audio
// decoding, both of which also work synchronously).
struct SE_Thread::Impl { bool ran = false; };

SE_Thread::SE_Thread() {}
SE_Thread::~SE_Thread() { delete impl; }

bool SE_Thread::create(void (*entryPoint)(void *), void *args, size_t, int, int, const std::string &) {
    if (!impl) impl = new Impl;
    impl->ran = true;
    entryPoint(args);
    return true;
}
void SE_Thread::join() {}
void SE_Thread::detach() {}
void SE_Thread::sleep(uint16_t milliseconds) { pin_sleep_us((uint64_t)milliseconds * 1000u); }
unsigned int SE_Thread::getCurrentThreadId() { return 1; }

struct SE_Mutex::Impl { int locked = 0; };
SE_Mutex::SE_Mutex() {}
SE_Mutex::~SE_Mutex() { delete impl; }
void SE_Mutex::init() { if (!impl) impl = new Impl; }
void SE_Mutex::lock() {}
void SE_Mutex::unlock() {}
bool SE_Mutex::tryLock() { return true; }

// ------------------------------------------------------------ timer
static inline uint64_t nowNs() { return pin_time_us() * 1000u; }

Timer::Timer(const bool autoStart) { if (autoStart) start(); }
void Timer::start() { startTime = nowNs(); }
uint64_t Timer::getTimeMs() { return (nowNs() - startTime) / 1000000u; }
double Timer::getTimeMsDouble() { return (double)(nowNs() - startTime) / 1000000.0; }
