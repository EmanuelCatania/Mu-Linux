#include "platform/ITimer.h"
#include "platform/LocalTime.h"
#include <SDL3/SDL.h>
#include <cmath>
#ifdef __APPLE__
#include <mach/mach_time.h>
#elif !defined(_WIN32)
#include <time.h>
#include <errno.h>
#endif
#ifdef _WIN32
#include <windows.h>
#endif
namespace Platform {
namespace {
class SDLTimer final : public ITimer {
public:
#ifdef _WIN32
    int64_t CounterFrequency() override {
        LARGE_INTEGER value{};
        return QueryPerformanceFrequency(&value) ? value.QuadPart : 0;
    }
    bool ReadCounter(int64_t& counter) override {
        LARGE_INTEGER value{};
        if (!QueryPerformanceCounter(&value)) return false;
        counter = value.QuadPart;
        return true;
    }
#else
    int64_t CounterFrequency() override { return static_cast<int64_t>(SDL_GetPerformanceFrequency()); }
    bool ReadCounter(int64_t& counter) override {
        counter = static_cast<int64_t>(SDL_GetPerformanceCounter());
        return CounterFrequency() > 0;
    }
#endif
    LocalDateTime LocalTime() override { return ReadLocalTime(); }
    // Origen monotónico SDL; conserva el wrap de 32 bits usado por el cliente.
    uint32_t Ticks() override { return static_cast<uint32_t>(SDL_GetTicks()); }
    uint32_t MultimediaTicks() override { return Ticks(); }
    void SleepMilliseconds(uint32_t milliseconds) override { SDL_Delay(milliseconds); }
    TimerStart Start() override { return {static_cast<int64_t>(SDL_GetPerformanceCounter()), Ticks()}; }
    double Wait(const TimerStart& start, double minimumMilliseconds) override {
        const auto frequency = SDL_GetPerformanceFrequency();
        const double initial = (SDL_GetPerformanceCounter() - static_cast<uint64_t>(start.counter)) * 1000.0 / frequency;
        if (minimumMilliseconds <= 0.0 || initial >= minimumMilliseconds) return initial;
#ifdef __APPLE__
        static mach_timebase_info_data_t tb = [] {
            mach_timebase_info_data_t info{1, 1};
            mach_timebase_info(&info);
            return info;
        }();
        const uint64_t nowMach = mach_absolute_time();
        const uint64_t remainingNs = static_cast<uint64_t>(std::ceil((minimumMilliseconds - initial) * 1000000.0));
        const uint64_t deltaTicks = static_cast<uint64_t>((static_cast<unsigned __int128>(remainingNs) * tb.denom) / tb.numer);
        mach_wait_until(nowMach + deltaTicks);
        return (SDL_GetPerformanceCounter() - static_cast<uint64_t>(start.counter)) * 1000.0 / frequency;
#else
        for (;;) {
            const double elapsed = (SDL_GetPerformanceCounter() - static_cast<uint64_t>(start.counter)) * 1000.0 / frequency;
            if (elapsed >= minimumMilliseconds) return elapsed;
            // DESVIACION: espera suspendida sin el spin final de SDL_DelayPrecise.
            const auto nanoseconds = static_cast<uint64_t>(std::ceil((minimumMilliseconds - elapsed) * 1000000.0));
#ifdef _WIN32
            // SDL usa waitable timer; su fallback trunca a ms. Un mínimo de
            // 1 ms evita repetir esperas de cero si ese timer no está disponible.
            SDL_DelayNS(nanoseconds < 1000000 ? 1000000 : nanoseconds);
#else
            timespec remaining{static_cast<time_t>(nanoseconds / 1000000000),
                               static_cast<long>(nanoseconds % 1000000000)};
            while (clock_nanosleep(CLOCK_MONOTONIC, 0, &remaining, &remaining) == EINTR) {}
#endif
        }
#endif
    }
    void Shutdown() override {}
};
}
ITimer& GetTimer() { static auto* timer = new SDLTimer; return *timer; }
}
