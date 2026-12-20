// Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
// SPDX-License-Identifier: GPL-3.0-or-later
// 1750 Hz detection on synthetic signals, with the same window and stride as the firmware
#include <cmath>
#include <functional>
#include <random>
#include <vector>
#include "tonedetector.hpp"
#include "check.hpp"

static constexpr double RATE = 22050.0;
static constexpr int N = CToneDetector::FFT_LENGTH;
using Signal = std::function<double(int)>;

static Signal tone(double pFreq, double pLevel) {
    return [=](int i) { return pLevel * sin(2 * M_PI * pFreq * i / RATE); };
}

static Signal operator+(Signal a, Signal b) {
    return [=](int i) { return a(i) + b(i); };
}

static Signal noise(double pRms) {
    static std::mt19937 generator(1);
    static std::vector<double> samples;
    std::normal_distribution<double> normal;
    while (samples.size() < 200000) samples.push_back(normal(generator));
    return [=](int i) { return pRms * samples[i]; };
}

struct Result { int detected = 0; int frames = 0; CToneDetector detector{(float)RATE}; };

static Result run(Signal pSignal, double pSeconds = 0.5, float pThreshold = 30) {
    Result result;
    std::vector<float> power(N / 2);
    for (int start = 0; start + N <= pSeconds * RATE; start += CToneDetector::FFT_STRIDE) {
        std::vector<double> x(N);
        for (int i = 0; i < N; i++) x[i] = pSignal(start + i) * 0.5 * (1 - cos(2 * M_PI * i / (N - 1)));
        for (int k = 0; k < 160; k++) { // Goertzel, enough for the bins used
            double c = 2 * cos(2 * M_PI * k / N), s1 = 0, s2 = 0;
            for (double v : x) { double s = v + c * s1 - s2; s2 = s1; s1 = s; }
            power[k] = s1 * s1 + s2 * s2 - c * s1 * s2;
        }
        result.detector.Update([&](int i) { return power.at(i); }, pThreshold);
        result.detected += result.detector.Detected();
        result.frames++;
    }
    return result;
}

int main() {
    // Band
    for (double f : {1650., 1700., 1744., 1750., 1800., 1850.}) {
        Result r = run(tone(f, 0.35) + noise(0.02));
        CHECK(r.detector.Detected());
        CHECK(fabs(r.detector.Frequency() - f) < 2);
        CHECK(r.detected == r.frames - CToneDetector::VOTES_MIN + 1);
    }
    for (double f : {1000., 1450., 1540., 1600., 1630., 1640., 1860., 1870., 1900., 1960., 2100.})
        CHECK(run(tone(f, 0.35) + noise(0.02)).detected == 0);

    // Level: 138 at full scale, between two bins or not
    for (double f : {1744., 1750., 1765.7}) CHECK(fabs(run(tone(f, 0.5)).detector.Level() - 69.1) < 1);
    CHECK(run(tone(1750, 0.20)).detected == 0);
    CHECK(run(tone(1750, 0.24)).detected > 0);

    // Not a pure tone, even without threshold
    CHECK(run([](int) { return 0.0; }, 0.5, 0).detected == 0);
    CHECK(run(noise(0.3), 5, 0).detected == 0);
    CHECK(run(tone(1750, 0.3) + tone(1000, 0.3), 0.5, 0).detected == 0);

    // Too short, then gone
    auto burst = [](double pSeconds) { return [=](int i) { return i < pSeconds * RATE ? tone(1750, 0.35)(i) : 0.0; }; };
    CHECK(run(burst(0.08), 1).detected == 0);
    CHECK(run(burst(0.30), 1).detected > 0);
    CHECK(!run(burst(0.30), 1).detector.Detected());

    // CTCSS and DC of the ADC do not hide the tone
    CHECK(run(tone(1750, 0.25) + tone(88.5, 0.5) + [](int) { return 0.1; }).detector.Detected());

    DONE();
}
