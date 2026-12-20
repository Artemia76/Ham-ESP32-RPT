/**
 * @file console.cpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief Setup commands on the native USB port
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

#include <WiFi.h>

#include "console.hpp"
#include "netconfig.hpp"

static const char HELP[] =
    "Configuration du relais :\r\n"
    "  show          afficher les réglages\r\n"
    "  ssid <nom>    réseau WiFi (2,4 GHz)\r\n"
    "  pass <mot>    mot de passe du WiFi, vide pour un réseau ouvert\r\n"
    "  host <nom>    nom du relais sur le réseau\r\n"
    "  save          enregistrer et redémarrer\r\n"
    "  reset         effacer les réglages réseau et redémarrer\r\n";

/*****************************************************************************/

CConsole::CConsole ()
{
    _draft = CNetConfig::Create()->Current();
    _draft.password = ""; // Kept for the same network, see PrepareNetSetting()
    _usb.setTxBufferSize(2048);
    _usb.begin();
    // Never wait for the PC: the audio runs in the same loop
    _usb.setTxTimeoutMs(0);
}

/*****************************************************************************/

CConsole::~CConsole ()
{
}

/*****************************************************************************/

void CConsole::OnUpdate ()
{
    // A few characters per loop are enough for a keyboard
    for (int i = 0; i < 32 && _usb.available() > 0; i++)
    {
        String echo;
        bool complete = _editor.Push(_usb.read(), echo);
        if (!echo.isEmpty()) _usb.print(echo);
        if (complete)
        {
            Execute(_editor.Command(), _editor.Argument());
            _usb.print("> ");
            return;
        }
    }
}

/*****************************************************************************/

void CConsole::Execute (const String& pCommand, const String& pArgument)
{
    if (pCommand.isEmpty()) return;
    if (pCommand == "show") return Show();

    bool valid = true;
    if (pCommand == "ssid")
    {
        valid = IsValidSsid(pArgument);
        if (valid) _draft.ssid = pArgument;
    }
    else if (pCommand == "pass")
    {
        valid = IsValidWifiPassword(pArgument);
        if (valid) _draft.password = pArgument;
    }
    else if (pCommand == "host")
    {
        valid = IsValidHostname(pArgument);
        if (valid) _draft.hostname = pArgument;
    }
    else if (pCommand == "save")
    {
        valid = CNetConfig::Create()->Save(_draft);
        if (valid) _usb.print("Redémarrage dès que le relais est au repos\r\n");
        else _usb.print("Réglages incomplets : ssid obligatoire\r\n");
        return;
    }
    else if (pCommand == "reset")
    {
        CNetConfig::Create()->Reset();
        _usb.print("Réglages effacés, redémarrage dès que le relais est au repos\r\n");
        return;
    }
    else
    {
        _usb.print(HELP);
        return;
    }
    _usb.print(valid ? "OK, à enregistrer avec save\r\n" :
        "Refusé. ssid : 1 à 32 octets ; pass : 8 à 63 caractères sans accent ; host : lettres, chiffres, tirets\r\n");
}

/*****************************************************************************/

void CConsole::Show ()
{
    CNetConfig* network = CNetConfig::Create();
    const NetSetting& current = network->Current();
    String text = "Réseau WiFi  : " + (current.ssid.isEmpty() ? String("non configuré") : current.ssid) +
        "\r\nMot de passe : " + (current.password.isEmpty() ? "aucun" : "enregistré") +
        "\r\nNom          : " + current.hostname +
        "\r\nÉtat         : ";
    if (network->IsPortal()) text += "portail de configuration ouvert, WiFi " + WiFi.softAPSSID();
    else if (WiFi.isConnected()) text += "connecté, http://" + WiFi.localIP().toString();
    else text += "non connecté";
    if (!network->FailedSsid().isEmpty()) text += "\r\nDernier échec : " + network->FailedSsid();
    if (_draft.ssid != current.ssid || _draft.hostname != current.hostname || !_draft.password.isEmpty())
    {
        text += "\r\nÀ enregistrer avec save : ssid " + _draft.ssid + ", host " + _draft.hostname +
            (_draft.password.isEmpty() ? "" : ", mot de passe modifié");
    }
    _usb.print(text + "\r\n");
}
