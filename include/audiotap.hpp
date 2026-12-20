/**
 * @file audiotap.hpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief Copy of the transmitted audio for the streaming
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

#ifndef AUDIOTAP_HPP
#define AUDIOTAP_HPP

#include <atomic>
#include <AudioTools.h>
#include <AudioTools/Concurrency/RTOS.h>

#include "singleton.hpp"

/**
 * @brief Queue of audio between the main loop and the streaming task
 * @details Raw samples: 22050 Hz, mono, 16 bits. The radio always comes first: the
 *          writer never waits. If the streaming is late, the block is only lost for
 *          the streaming.
 *          One writer (main loop) and one reader (streaming task).
 */
class CAudioTap : public CSingleTon<CAudioTap>
{
    friend class CSingleTon<CAudioTap>;
public:
    static constexpr size_t BUFFER_SIZE = 16384; // About 370 ms

    /// Called with each block sent to the I2S
    void Write (const uint8_t* pData, size_t pLen)
    {
        if (!_transmitting || !_listening) return;
        // Whole blocks only, to stay aligned on samples
        if (_queue.availableForWrite() >= (int)pLen) _queue.write(pData, pLen);
        else _dropped++;
    }

    /// Called by the repeater: only transmissions are streamed
    void SetTransmitting (bool pOn) { _transmitting = pOn; }

    /// Called by the streaming task: copy only if somebody reads
    void SetListening (bool pOn) { _listening = pOn; }

    /// Read audio, for the streaming task only
    size_t Read (uint8_t* pData, size_t pLen, uint32_t pTimeout)
    {
        _buffer.setReadMaxWait(pdMS_TO_TICKS(pTimeout));
        return _queue.readBytes(pData, pLen);
    }

    uint32_t Dropped () const { return _dropped; }

private:
    CAudioTap () : _buffer(BUFFER_SIZE, 1024, 0, 0, DefaultAllocatorRAM), _queue(_buffer)
    {
        _queue.begin();
    }
    ~CAudioTap () {}

    BufferRTOS<uint8_t> _buffer; // Never waits to write
    QueueStream<uint8_t> _queue;
    std::atomic<bool> _transmitting{false};
    std::atomic<bool> _listening{false};
    std::atomic<uint32_t> _dropped{0};
};

#endif //AUDIOTAP_HPP
