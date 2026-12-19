#pragma once
struct CRepeater {
    bool idle = true;
    int restarts = 0;
    bool IsIdle() const { return idle; }
    bool RequestRestart(unsigned) { restarts++; return true; }
    static CRepeater* Create() { static CRepeater r; return &r; }
};
