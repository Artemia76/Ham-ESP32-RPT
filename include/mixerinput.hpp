/**
 * @file mixerinput.hpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief G.711 mu-law encoder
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

#ifndef MIXERINPUT_HPP
#define MIXERINPUT_HPP

#include <AudioTools.h>

/**
 * @brief One numbered input of the mixer
 * @details The automatic numbering of OutputMixer needs exactly one full block from each
 *          source in each loop. A wav file breaks it: its 44 bytes header is not audio, so
 *          the first block is shorter, then the inputs stay shifted and blocks are lost.
 */
class CMixerInput : public AudioStream
{
public:
    CMixerInput (OutputMixer<int16_t>& pMixer, int pIndex) : _mixer(pMixer), _index(pIndex) {}

    using AudioStream::write;

    /// Always takes everything: the audio-tools copiers wait or loop on a refusal
    size_t write (const uint8_t* pData, size_t pLen) override
    {
        _mixer.write(_index, pData, pLen);
        return pLen;
    }

    /// Bytes to add to have as much audio as another input
    int Missing (const CMixerInput& pReference) const
    {
        int missing = _mixer.available(pReference._index) - _mixer.available(_index);
        return missing > 0 ? missing : 0;
    }

    void Silence (size_t pLen) { _mixer.writeSilence(_index, pLen); }

private:
    OutputMixer<int16_t>& _mixer;
    int _index;
};

#endif //MIXERINPUT_HPP
