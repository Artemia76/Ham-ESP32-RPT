// Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
struct CRepeater {
    bool idle = true;
    int restarts = 0;
    bool IsIdle() const { return idle; }
    bool RequestRestart(unsigned) { restarts++; return true; }
    static CRepeater* Create() { static CRepeater r; return &r; }
};
