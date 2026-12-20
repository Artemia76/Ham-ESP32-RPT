/**
 * @file audio.hpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief HAM-ESP32-RPT
 * @version 0.1
 * @date 2025-02-13
 * 
 * @copyright Copyright (c) 2025 Gianni Peschiutta (F4IKZ)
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

#ifndef AUDIO_HPP
#define AUDIO_HPP

#include <Preferences.h>
#include <esp_heap_caps.h>
#include <AudioTools.h>
#include <AudioTools/FFT/AudioRealFFT.h>
#include <AudioTools/Disk/AudioSourceLittleFS.h>
#include <atomic>

#include "log.hpp"
#include "app.hpp"
#include "singleton.hpp"
#include "mixerinput.hpp"
#include "tonedetector.hpp"
#include <mutex>


// A/D Converter PINs
#define AD_MCLK 0
#define AD_LRCK 1
#define AD_SCLK 2
#define AD_SDIN 3

// D/A Converter PINs
#define DA_MCLK 4
#define DA_LRCK 5
#define DA_SCLK 6
#define DA_SDIN 7

// CONST
#define CTCSS_LVL 0.2

/**
 * @brief Wav files given by their path, without the list of files of the library
 */
class CWavSource : public AudioSourceLittleFS
{
public:
    bool begin () override { return LittleFS.begin(); }

    /// The library keeps the last file open, which prevents from removing it
    void Close () { file.close(); }
};

/**
 * @brief CAudio class manage audio processing
 * @details This class manage input and output audio for repeater
 *          It also manage CTSS sine wave generation and 1750Hz detection
 *          by using FFT
 */
class CAudio : public CSingleTon<CAudio>, CAppEvent
{
    /**
     * @brief Ensure this class is the only existing one on system
     * 
     */
    friend class CSingleTon <CAudio>;
public:

    /**
     * @brief Keep this object in internal RAM
     * @details Arduino puts objects over 4 KB in PSRAM. The I2S output is part of this one
     *          and its interrupt also runs during flash writes, when PSRAM is not accessible
     */
    static void* operator new (size_t pSize)
    {
        return heap_caps_malloc_prefer(pSize, 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT, MALLOC_CAP_8BIT);
    }
    static void operator delete (void* pObject) { heap_caps_free(pObject); }

    /**
     * @brief Result of the 1750 Hz tone detection, see CToneDetector
     * 
     * @return true if a tone between 1650 and 1850 Hz is present for about 150 ms
     */
    bool Is1750Detected ();

    /**
     * @brief Last measures of the tone detection, to adjust the threshold
     */
    CToneDetector Get1750Tone ();

    /**
     * @brief Get CCTCSS Status : CTCSS is a low frequency tone to trigger remote Radio Receiver
     * 
     * @return true : CTCSS running
     * @return false : CTCSS disabled
     */
    bool IsCTCSSEnabled();

    /**
     * @brief Set the Mixer Volume track
     * 
     * @param pChannel the track number
     * @param pValue  the volume value (0.0 to 1.0)
     */
    void SetVolume(int pChannel, float pValue);

    /**
     * @brief Play a wav file of the LittleFS memory
     * 
     * @param pPath : its full path, nothing is played if empty
     */
    void Play(const String& pPath, float pVolume);

    /**
     * @brief Return the wav player status
     * 
     * @return true if currently playing Wav
     * @return false if player is idle
     */
    bool IsPlaying ();

    /**
     * @brief True from the start of a file until it is closed, main loop only
     */
    bool IsFileOpen () const { return _is_playing; }

    /**
     * @brief True if the audio path is running
     */
    bool IsReady () const { return _audio_ok; }

    /**
     * @brief Stop the audio until the next restart, before replacing the wav files
     */
    void Suspend ();

    float Get1750Threshold();

    void Set1750Threshold(const float& pThreshold);

    /**
     * @brief Write the threshold in flash, which freezes both cores: not while transmitting
     */
    void Save1750Threshold();

protected:

    /**
     * @brief Main loop callback from app
     * 
     */
    void OnUpdate();

private:
    CAudio();
    ~CAudio();

    CLog* _log;
    AudioInfo _info;
    I2SStream _in;
    I2SStream _out;
    CallbackStream _outCopy; // To the I2S, with a copy for the streaming
    SineWaveGenerator<int16_t> _ctcss_sine;
    GeneratedSoundStream<int16_t> _ctcss; 
    OutputMixer<int16_t> _mixer; 
    CMixerInput _mixerIn1; // Received audio
    CMixerInput _mixerIn2; // Wav player
    CMixerInput _mixerIn3; // CTCSS
    AudioRealFFT _fft;
    MultiOutput _multiOutput;
    CToneDetector _tone;
    WAVDecoder _decoder;
    CWavSource _source;
    AudioPlayer _player;
    StreamCopy _inCopier;
    StreamCopy _ctcss_copier;
    Preferences _config;

    bool _CTCSSEnabled;
    std::atomic<bool> _audio_ok;
    bool _player_ok;
    float _mag_threshold;
    bool _is_playing;
    std::recursive_mutex _mutex;
    static void fftResultCB (AudioFFTBase &fft);
    void fftResult(AudioFFTBase &fft);
};

#endif //AUDIO_HPP