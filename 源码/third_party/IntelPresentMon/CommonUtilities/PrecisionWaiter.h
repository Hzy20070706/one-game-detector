#pragma once
#include <windows.h>
#include <cstdint>
#include <chrono>
#include <thread>
namespace pmon::util {
inline int64_t GetCurrentTimestamp() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }
inline double GetTimestampPeriodSeconds() { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return 1.0 / (double)f.QuadPart; }
inline double TimestampDeltaToSeconds(int64_t a, int64_t b, double p) { return double(b - a) * p; }
class PrecisionWaiter {
public:
    explicit PrecisionWaiter(double = 0) {}
    double Wait(double s, bool = false) { if (s > 0) std::this_thread::sleep_for(std::chrono::duration<double>(s)); return 0; }
};
}
