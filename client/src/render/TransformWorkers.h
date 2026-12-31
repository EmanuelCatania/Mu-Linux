#pragma once
#include <algorithm>
#include <array>
#include <cfenv>
#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <thread>
// MXCSR existe en x86/x64.  MSVC no define __SSE__, así que se mira también
// la arquitectura; ARM y wasm no lo tienen.
#if (defined(__SSE__) || defined(_M_X64) || defined(_M_IX86)) && !defined(__EMSCRIPTEN__)
#define MU_HAS_MXCSR 1
#else
#define MU_HAS_MXCSR 0
#endif
#if MU_HAS_MXCSR
#include <xmmintrin.h>
#endif
#ifdef __APPLE__
#include <pthread.h>
#endif

namespace TransformWorkers {
// DESVIACION: equipo acotado y persistente para matemáticas puras. El llamador
// participa y espera antes de reutilizar los datos. No admite llamadas anidadas
// ni concurrentes; pertenece al hilo principal del juego.
class Team {
public:
    using Work = void (*)(void*, std::size_t, std::size_t);
    Team() {
        const unsigned hw = std::thread::hardware_concurrency();
        const unsigned wanted = hw > 1 ? (std::min)(3u, hw - 1) : 0;
        try {
            for (; count_ < wanted; ++count_)
                threads_[count_] = std::thread([this, id = count_] { Worker(id); });
        } catch (...) { /* La ruta restante sigue funcionando sin más hilos. */ }
    }
    ~Team() {
        { std::lock_guard<std::mutex> lock(mutex_); stop_ = true; }
        ready_.notify_all();
        for (unsigned i = 0; i < count_; ++i) threads_[i].join();
    }
    Team(const Team&) = delete;
    Team& operator=(const Team&) = delete;
    unsigned Workers() const { return count_; }
    void Run(std::size_t size, void* context, Work work) {
        if (!count_) { work(context, 0, size); return; }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            size_ = size; context_ = context; work_ = work;
            std::fegetenv(&environment_);
#if MU_HAS_MXCSR
            mxcsr_ = _mm_getcsr();
#endif
            pending_ = count_; ++generation_;
        }
        ready_.notify_all();
        work(context, 0, size / (count_ + 1));
        std::unique_lock<std::mutex> lock(mutex_);
        done_.wait(lock, [this] { return pending_ == 0; });
    }
private:
    void Worker(unsigned id) {
#ifdef __APPLE__
        // P-cores junto al hilo principal, sin latencia de despertar en E-cores.
        pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
        pthread_setname_np("mu97k-xform");
#endif
        std::size_t seen = 0;
        std::unique_lock<std::mutex> lock(mutex_);
        for (;;) {
            ready_.wait(lock, [&] { return stop_ || generation_ != seen; });
            if (stop_) return;
            seen = generation_;
            const auto size = size_; const auto context = context_; const auto work = work_;
            const auto environment = environment_;
            const auto mxcsr = mxcsr_;
            const auto begin = size * (id + 1) / (count_ + 1);
            const auto end = size * (id + 2) / (count_ + 1);
            lock.unlock();
            // Los hilos nuevos no heredan necesariamente el modo FP del juego.
            std::fesetenv(&environment);
#if MU_HAS_MXCSR
            _mm_setcsr(mxcsr);
#else
            (void)mxcsr;  // wasm y ARM: sin MXCSR; el entorno FP ya se copió.
#endif
            work(context, begin, end);
            lock.lock();
            const bool last = --pending_ == 0;
            if (last) {
                lock.unlock();
                done_.notify_one();
                lock.lock();
            }
        }
    }
    std::array<std::thread, 3> threads_;
    unsigned count_ = 0, pending_ = 0, mxcsr_ = 0;
    std::size_t generation_ = 0, size_ = 0;
    std::fenv_t environment_{};
    void* context_ = nullptr;
    Work work_ = nullptr;
    std::mutex mutex_;
    std::condition_variable ready_, done_;
    bool stop_ = false;
};
// Los lotes y la ruta de una malla grande se ejecutan en fases sucesivas.
// Compartir equipo evita conservar dos grupos de hilos inactivos.
inline Team& SharedTeam() { static Team team; return team; }

}
