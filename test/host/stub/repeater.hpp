#pragma once
struct CRepeater { bool idle = true; bool IsIdle() const { return idle; } static CRepeater* Create() { static CRepeater r; return &r; } };
