/**
 * @file audio.cpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief HAM-ESP32-RPT
 * @version 0.1
 * @date 2025-02-13
 * 
 * @copyright Copyright (c) 2025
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

 #include "audio.hpp"
#include "env.hpp"
#include <esp_heap_caps.h>

#ifdef LOG_AUDIO_TIMING
namespace
{
    /// Called by the input copier between the I2S reading and the FFT
    class CReadMark : public BaseConverter
    {
    public:
        size_t convert (uint8_t*, size_t pSize) override { time = micros(); return pSize; }
        uint32_t time = 0;
    };
}
#endif

void* CAudio::operator new (size_t pSize)
{
    void* object = heap_caps_malloc(pSize, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    // Still works from the PSRAM, without the I2S callback
    return object != nullptr ? object : ::operator new(pSize);
}

/*****************************************************************************/

void CAudio::operator delete (void* pObject)
{
    heap_caps_free(pObject);
}

/*****************************************************************************/

 CAudio::CAudio () :
    _info(22050, 1, 16),
    _ctcss(_ctcss_sine),
    _tap(_out),
    _mixer(_tap, 3),
    _mixerIn1(1024,_mixer),
    _mixerIn2(1024,_mixer),
    _multiOutput(_mixerIn1,_fft),
    _source("/wav",".wav"),
    _player(_source,_mixerIn2,_decoder),
    _inCopier(_multiOutput, _in, 1024),
    _ctcss_copier(_mixer,_ctcss),
    _mag_threshold(30.0),
    _1750_hyst(100.0),
    _CTCSSEnabled(false),
    _audio_ok(false),
    _player_ok(false),
    _is_playing(false)
    
{
    _log = CLog::Create();
    _log->Message("Starting Audio... ",false);
    
    //
    // Configure I2S stream input
    //
    auto configin = _in.defaultConfig(RX_MODE); // Create audio stream input config
    configin.copyFrom(_info); // Get default audio parameters
    configin.i2s_format = I2S_STD_FORMAT; // Standard I2S format
    configin.is_master = true; // ESP32 is I2S master
    configin.port_no = 0; // I2S first channel
    configin.pin_ws = AD_LRCK; // LRCK
    configin.pin_bck = AD_SCLK; // SCLK
    configin.pin_data = AD_SDIN; // SDOUT
    configin.pin_mck = AD_MCLK; // MCLK
        if (!_in.begin(configin))
    {
      _log->Message("Failed : Unable to found I2S ADC");
      return;
    }
    
    //
    // Configure out stream
    //
    auto configout = _out.defaultConfig(TX_MODE); // Create audio stream output config
    configout.copyFrom(_info); // Get default audio parameters
    configout.i2s_format = I2S_STD_FORMAT; // Standard I2S format
    configout.is_master = true; // ESP32 is I2S master
    configout.port_no = 1; // I2S first channel
    configout.pin_ws = DA_LRCK; // LRCK
    configout.pin_bck = DA_SCLK; // SCLK
    configout.pin_data = DA_SDIN; // SDOUT
    configout.pin_mck = DA_MCLK; // MCLK
    if (!_out.begin(configout))
    {
      _log->Message("Failed : Unable to found I2S DAC");
      return;
    }

    //
    // Configure Fourrier Fast Transform
    //
    auto tcfg = _fft.defaultConfig();
    tcfg.copyFrom(_info);
    tcfg.length = 512;
    tcfg.window_function = new BufferedWindow(new Hamming());
    tcfg.callback = CAudio::fftResultCB;
    if (!_fft.begin(tcfg))
    {
      _log->Message("Failed : Unable to set FFT");
      return;
    }

    //
    // Configure Player
    //
    _player.setAudioInfo(_info);
    _player.setSilenceOnInactive(true);
    _player.setAutoFade(true);
    _player_ok = _player.begin(0,false);
    if (!_player_ok)
    {
      // The repeater still works without its announces
      _log->Message("No wav file, announces disabled");
    }

    //
    // CTCSS Generator
    //
    _ctcss_sine.setFrequency(62.5);
    if (!_ctcss.begin(_info))
    {
      _log->Message("Failed : Unable to set sine generator");
      return;
    }

    //
    // Configure Mixer
    //
    if (!_mixer.begin(1024))
    {
      _log->Message("Failed : Unable to set mixer");
      return;
    }

    SetVolume(1,0.0); // Set mixer volume for stream input to 0.0
    // Load Config
    _config.begin("audio",false);
    _mag_threshold = _config.getFloat("MagThreshold",30); // Loading saved magnitude threshold
    _audio_ok = true;
    _log->Message("OK");
}

/*****************************************************************************/

bool CAudio::Is1750Detected ()
{
  std::lock_guard<std::recursive_mutex> lock(_mutex);
  if (!_audio_ok) return false;

  // If there is not enough data in buffer, return false
  if (_FFTBuf.size() <3 ) return false;

  // Parsing FFT buffer to detect 1750 Hz tone
  using index_t = decltype(_FFTBuf)::index_t;
	for (index_t i = 0; i < _FFTBuf.size(); i++)
  {
    _log->Message("Freq = " + String(_FFTBuf[i].frequency) + " Magnitude = "+ String(_FFTBuf[i].magnitude),true,CLog::VERBOSE);
    if (
      (_FFTBuf[i].frequency < (1750.0 + _1750_hyst)) &&
      (_FFTBuf[i].frequency > (1750.0 - _1750_hyst)) &&
      (_FFTBuf[i].magnitude > _mag_threshold))
    {
      return true;
    }
	}
  return false;
}

/*****************************************************************************/

void CAudio::fftResultCB(AudioFFTBase &fft)
{
  // Call the signleton instance to handle the FFT result
  CAudio::Create()->fftResult(fft);
}

/*****************************************************************************/

void CAudio::fftResult(AudioFFTBase &fft)
{
  std::lock_guard<std::recursive_mutex> lock(_mutex);
  AudioFFTResult TopScore;
  TopScore.magnitude= 0.0;
  TopScore.frequency= 0.0;
  AudioFFTResult Score[5];
  fft.resultArray(Score);
  for (AudioFFTResult Line : Score)
  {
    if (Line.magnitude > TopScore.magnitude)
    {
      TopScore.frequency = Line.frequency;
      TopScore.magnitude = Line.magnitude;
    }
  }
  // Fill FFT Circular Buffer with new result
  _FFTBuf.push(TopScore);
}

/*****************************************************************************/

bool CAudio::IsCTCSSEnabled()
{
  return _CTCSSEnabled;
}

/*****************************************************************************/

void CAudio::SetVolume(int pChannel, float pValue)
{
  std::lock_guard<std::recursive_mutex> lock(_mutex);
  if (!_audio_ok) return;
  if ((pChannel < 0) || (pChannel > 2)) return;
  if ((pValue < 0.0) || (pValue > 1.0)) return;
  _mixer.setWeight(pChannel, pValue);
}

/*****************************************************************************/

void CAudio::Play(const String& pSound, float pVolume)
{
  std::lock_guard<std::recursive_mutex> lock(_mutex);
  if ((!_audio_ok) || (!_player_ok) || (_is_playing)) return;
  _is_playing = true;
  SetVolume(1,pVolume);
  _player.setVolume(pVolume);
  _player.setPath(String("/wav/" + pSound).c_str());
  _player.setAutoNext(false);
  SetVolume(1,pVolume);
  _is_playing = true;
}

/*****************************************************************************/

bool CAudio::IsPlaying()
{
  return _player.isActive();
}

/*****************************************************************************/

void CAudio::OnUpdate()
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    if (!_audio_ok) return;
    if (_is_playing && !IsPlaying())
    {
      _is_playing = false;
      SetVolume(1,0.0);
    }
 
    // Audio Processing
#ifdef LOG_AUDIO_TIMING
    // Average time of each step: a 512 samples block has to be processed every 23.2 ms
    static CReadMark mark;
    static uint32_t sums[6] = {}, blocks = 0, lastEnd = 0;
    uint32_t t0 = micros();
    mark.time = t0;
    _inCopier.copy(mark);
    uint32_t t1 = micros();
    _player.copy();
    uint32_t t2 = micros();
    _ctcss_copier.copy();
    uint32_t t3 = micros();
#else
    _inCopier.copy();
    _player.copy();
    _ctcss_copier.copy();
#endif

    if (_mixer.size() > 0)
    {
      _mixer.flushMixer();
    }

#ifdef LOG_AUDIO_TIMING
    uint32_t t4 = micros();
    if (lastEnd != 0)
    {
      const uint32_t steps[6] = { mark.time - t0, t1 - mark.time, t2 - t1, t3 - t2, t4 - t3, t0 - lastEnd };
      for (int i = 0; i < 6; i++) sums[i] += steps[i];
      blocks++;
    }
    lastEnd = t4;
    if (blocks >= 100)
    {
      const char* names[6] = { "I2S read", "FFT", "player", "CTCSS+output", "flush", "others" };
      String text = IsPlaying() ? "Audio us (playing):" : "Audio us:";
      for (int i = 0; i < 6; i++)
      {
        text += " " + String(names[i]) + "=" + String(sums[i] / blocks);
        sums[i] = 0;
      }
      blocks = 0;
      _log->Message(text);
    }
#endif
}

/*****************************************************************************/

void CAudio::Suspend()
{
  std::lock_guard<std::recursive_mutex> lock(_mutex);
  _audio_ok = false;
  _player.end();
}

/*****************************************************************************/

float CAudio::Get1750Threshold()
{
  std::lock_guard<std::recursive_mutex> lock(_mutex);
  return _mag_threshold;
}

/*****************************************************************************/

void CAudio::Set1750Threshold(const float& pThreshold)
{
  std::lock_guard<std::recursive_mutex> lock(_mutex);
  _mag_threshold = pThreshold;
  if (_mag_threshold<0.0) _mag_threshold = 0.0;
  if (_mag_threshold>100.0) _mag_threshold = 100.0;
}

/*****************************************************************************/

void CAudio::Save1750Threshold()
{
  std::lock_guard<std::recursive_mutex> lock(_mutex);
  _config.putFloat("MagThreshold",_mag_threshold);
}
