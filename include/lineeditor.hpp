/**
 * @file lineeditor.hpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief Command line of the console
 * @version 0.1
 * @date 2026-12-19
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

#ifndef LINEEDITOR_HPP
#define LINEEDITOR_HPP

#include <Arduino.h>

/**
 * @brief Command line typed in a terminal: "command argument"
 */
class CLineEditor
{
public:

    /**
     * @brief Add a received character
     * @param pEcho Receives what the terminal must display, stars for a password
     * @return true if the line is complete, to be read before the next character
     */
    bool Push (char pChar, String& pEcho)
    {
        if (_complete)
        {
            _line = "";
            _complete = false;
        }
        // Enter sends CR, LF or both
        bool second = pChar == '\n' && _previous == '\r';
        _previous = pChar;
        if (second) return false;
        if (pChar == '\r' || pChar == '\n')
        {
            pEcho += "\r\n";
            _complete = true;
            return true;
        }
        if (pChar == '\b' || pChar == 0x7F)
        {
            if (_line.length() == 0) return false;
            // The other bytes of an UTF-8 character are not displayed alone
            size_t end = _line.length() - 1;
            while (!IsSecret() && end > 0 && IsContinuation(_line[end])) end--;
            _line = _line.substring(0, end);
            pEcho += "\b \b";
            return false;
        }
        if ((unsigned char)pChar < ' ' || _line.length() >= MAX_LENGTH) return false;
        pEcho += IsSecret() ? '*' : pChar;
        _line += pChar;
        return false;
    }

    String Command () const
    {
        int space = _line.indexOf(' ');
        return space < 0 ? _line : _line.substring(0, space);
    }

    /// Everything after the first space: names and passwords may contain spaces
    String Argument () const
    {
        int space = _line.indexOf(' ');
        return space < 0 ? String() : _line.substring(space + 1);
    }

private:
    static constexpr size_t MAX_LENGTH = 100;
    static bool IsContinuation (char pChar) { return ((unsigned char)pChar & 0xC0) == 0x80; }
    bool IsSecret () const { return strncmp(_line.c_str(), "pass ", 5) == 0; }

    String _line;
    bool _complete = false;
    char _previous = 0;
};

#endif //LINEEDITOR_HPP
