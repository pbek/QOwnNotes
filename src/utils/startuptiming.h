#pragma once

#include <QElapsedTimer>

struct StartupTiming {
    qint64 uiSetup = 0;
    qint64 settings = 0;
    qint64 scripts = 0;
    qint64 noteIndex = 0;
    qint64 noteList = 0;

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
        ~PhaseTimer() { duration += timer.elapsed(); }

        qint64 &duration;
        QElapsedTimer timer;
    };
};
