/**
 * @file tonedetector.hpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief Detection of the 1750 Hz call tone
 * @version 0.1
 * @date 2026-12-12
 * 
 * @copyright Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *    This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 * 
 *    You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>
 */

#ifndef TONEDETECTOR_HPP
#define TONEDETECTOR_HPP

#include <cmath>
#include <cstdint>

/**
 * @brief Find a 1750 Hz tone in successive FFT frames
 * @details A frame is good if its main peak is between 1650 and 1850 Hz, holds most of
 *          the voice band energy and is loud enough. The tone is detected when most of the
 *          last frames are good. Does not depend on the hardware, see test/host.
 *          The FFT must use a Hann window: the interpolation between bins relies on it.
 */
class CToneDetector
{
public:
    static constexpr int FFT_LENGTH = 1024;
    static constexpr int FFT_STRIDE = 512; // One frame each 23 ms at 22050 Hz

    static constexpr float FREQ_MIN = 1645.0f; // 1650 to 1850 Hz as some radios are not accurate,
    static constexpr float FREQ_MAX = 1855.0f; // with 5 Hz for the noise
    static constexpr float PURITY_MIN = 0.6f;  // Part of the voice band energy in the tone
    static constexpr int VOTES_MIN = 6;        // Good frames needed in the last 8 ones

    explicit CToneDetector (float pSampleRate) :
        _binHz(pSampleRate / FFT_LENGTH),
        _searchMin((int)(1550.0f / _binHz)),
        _searchMax((int)(1950.0f / _binHz) + 1),
        _voiceMin((int)(300.0f / _binHz) + 1), // Above the CTCSS tones
        _voiceMax((int)(3000.0f / _binHz))
    {}

    /**
     * @brief Analyse one FFT frame
     *
     * @param pPower function giving the squared magnitude of a bin, samples being -1.0 to 1.0
     * @param pThreshold minimum level, see Level()
     */
    template <typename Power>
    void Update (Power pPower, float pThreshold)
    {
        int peak = _searchMin;
        for (int i = _searchMin + 1; i <= _searchMax; i++)
        {
            if (pPower(i) > pPower(peak)) peak = i;
        }

        float tone = 0.0f;
        for (int i = peak - 2; i <= peak + 2; i++) tone += pPower(i);
        float voice = 0.0f;
        for (int i = _voiceMin; i <= _voiceMax; i++) voice += pPower(i);

        _frequency = peak * _binHz;
        if (pPower(peak) > 0.0f)
        {
            // Exact position between two bins for a Hann window
            float before = pPower(peak - 1);
            float after = pPower(peak + 1);
            float ratio = std::sqrt((after > before ? after : before) / pPower(peak));
            float shift = (2.0f * ratio - 1.0f) / (1.0f + ratio);
            _frequency += (after > before ? shift : -shift) * _binHz;
        }
        _purity = voice > 0.0f ? tone / voice : 0.0f;
        _level = LEVEL_SCALE * std::sqrt(tone);

        bool good = _frequency >= FREQ_MIN && _frequency <= FREQ_MAX &&
                    _purity >= PURITY_MIN && _level > pThreshold;
        _history = (uint8_t)((_history << 1) | (good ? 1 : 0));
    }

    /// True if most of the last frames hold the tone
    bool Detected () const { return __builtin_popcount(_history) >= VOTES_MIN; }

    // Last frame, to adjust the settings
    float Frequency () const { return _frequency; }
    float Purity () const { return _purity; }

    /// 138 for a full scale tone, whatever its position between two bins. Same scale as the
    /// peak of the former 512 points Hamming FFT, to keep the meaning of the saved thresholds
    float Level () const { return _level; }

private:
    // Amplitude of a tone = sqrt(4 * energy / (N * sum(window^2))), sum(window^2) = 3/8 N
    // for Hann (1.63299 = sqrt(8/3)). Then 0.54 * 512 / 2 for the former FFT
    static constexpr float LEVEL_SCALE = 2.0f * 1.63299f / FFT_LENGTH * (0.54f * 512 / 2);

    const float _binHz;
    const int _searchMin;
    const int _searchMax;
    const int _voiceMin;
    const int _voiceMax;

    uint8_t _history = 0; // One bit per frame, the last 8 ones
    float _frequency = 0.0f;
    float _purity = 0.0f;
    float _level = 0.0f;
};

#endif //TONEDETECTOR_HPP
