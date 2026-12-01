#pragma once

#include <QElapsedTimer>

struct StartupTiming {
    // Accumulate in nanoseconds so short per-note operations are not rounded to zero.
    qint64 uiSetup = 0;
    qint64 settings = 0;
    qint64 scripts = 0;
    qint64 noteIndex = 0;
    qint64 indexScan = 0;
    qint64 indexFileRead = 0;
    qint64 indexDatabase = 0;
    qint64 noteList = 0;

    static qint64 toMilliseconds(qint64 nanoseconds) { return nanoseconds / 1000000; }

    template <typename Function>
    static auto measure(StartupTiming *timing, qint64 StartupTiming::*phase, Function function)
        -> decltype(function()) {
        if (timing == nullptr) {
            return function();
        }

        const PhaseTimer timer(timing->*phase);
        return function();
    }

   private:
    struct PhaseTimer {
        explicit PhaseTimer(qint64 &duration) : duration(duration) { timer.start(); }
        ~PhaseTimer() { duration += timer.nsecsElapsed(); }

        qint64 &duration;
        QElapsedTimer timer;
    };
};
