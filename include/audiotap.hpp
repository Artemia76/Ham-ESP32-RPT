/**
 * @file audiotap.hpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief Copy of the transmitted audio for the streaming
 * @version 0.1
 * @date 2026-12-12
 * 
 * @copyright Copyright (c) 2026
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

#ifndef AUDIOTAP_HPP
#define AUDIOTAP_HPP

#include <atomic>
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/stream_buffer.h>

/**
 * @brief Output placed between the mixer and the I2S
 * @details The radio always comes first: audio goes to the I2S as before, then is
 *          copied without ever waiting. If the streaming is late, the block is only
 *          lost for the streaming.
 *          One writer (main loop) and one reader (streaming task).
 */
class CAudioTap : public Print
{
public:
    static constexpr size_t BUFFER_SIZE = 16384; // About 370 ms

    CAudioTap (Print& pOutput) : _output(pOutput)
    {
        _buffer = xStreamBufferCreate(BUFFER_SIZE, 1024);
    }

    size_t write (uint8_t pByte) override { return _output.write(pByte); }

    size_t write (const uint8_t* pData, size_t pLen) override
    {
        size_t written = _output.write(pData, pLen);
        if (_transmitting && _listening && _buffer != nullptr)
        {
            // Whole blocks only, to stay aligned on samples
            if (xStreamBufferSpacesAvailable(_buffer) >= pLen) xStreamBufferSend(_buffer, pData, pLen, 0);
            else _dropped++;
        }
        return written;
    }

    /// Called by the repeater: only transmissions are streamed
    void SetTransmitting (bool pOn) { _transmitting = pOn; }

    /// Called by the streaming task: copy only if somebody reads
    void SetListening (bool pOn) { _listening = pOn; }

    /// Read audio, for the streaming task only
    size_t Read (uint8_t* pData, size_t pLen, uint32_t pTimeout)
    {
        if (_buffer == nullptr) { delay(pTimeout); return 0; }
        return xStreamBufferReceive(_buffer, pData, pLen, pdMS_TO_TICKS(pTimeout));
    }

    uint32_t Dropped () const { return _dropped; }

private:
    Print& _output;
    StreamBufferHandle_t _buffer;
    std::atomic<bool> _transmitting{false};
    std::atomic<bool> _listening{false};
    std::atomic<uint32_t> _dropped{0};
};

#endif //AUDIOTAP_HPP
