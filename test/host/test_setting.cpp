// Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
// SPDX-License-Identifier: GPL-3.0-or-later
#include "setting.hpp"
#include "check.hpp"

int main() {
    Setting s;
    CHECK(ParseSetting("TOT", "0", s) && s.id == Setting::TOT && s.value == 30);
    CHECK(ParseSetting("TOT", "9999", s) && s.value == 600);
    CHECK(ParseSetting("TOT", "180", s) && s.value == 180);
    CHECK(ParseSetting("Sql", "-4", s) && s.value == 1);
    CHECK(ParseSetting("RBVol", "101", s) && s.id == Setting::RB_VOL && s.value == 100);
    CHECK(!ParseSetting("TOT", "", s));
    CHECK(!ParseSetting("TOT", "12abc", s));
    CHECK(!ParseSetting("TOT", "99999999999999999999999", s));
    CHECK(ParseSetting("Rep", "true", s) && s.value == 1);
    CHECK(ParseSetting("Rep", "false", s) && s.value == 0);
    CHECK(!ParseSetting("Rep", "maybe", s));
    CHECK(!ParseSetting("Unknown", "1", s));
    DONE();
}
