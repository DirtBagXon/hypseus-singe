/*
* ____ HYPSEUS COPYRIGHT NOTICE ____
*
* Copyright (C) 2026 DirtBagXon
*
* This file is part of HYPSEUS, a laserdisc arcade game emulator
*
* HYPSEUS is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; either version 2 of the License, or
* (at your option) any later version.
*
* HYPSEUS is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
* GNU General Public License for more details.
*
* You should have received a copy of the GNU General Public License
* along with this program; if not, write to the Free Software
* Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
*/

// Dexter delay controls, isolated for native unit testing.

#ifndef MERLIN_DELAY_H
#define MERLIN_DELAY_H
#include <cstdint>

struct merlin_delay {
    bool spinup_enabled = true;
    bool seek_enabled = true;
    bool running = false;
    unsigned spinup_fields = 0;
    uint8_t pending_play = 0;

    void configure(uint8_t command, unsigned last_digit) {
        if (command == 0x94) spinup_enabled = (last_digit & 1) != 0;
        if (command == 0x95) seek_enabled = (last_digit & 1) != 0;
    }

    bool defer_play(uint8_t command) {
        if (spinup_fields) return true; // do not restart an active countdown
        if (!running && spinup_enabled) {
            pending_play = command;
            spinup_fields = 600; // Dexter: 10 * 60 vblanks
            return true;
        }
        running = true;
        return false;
    }

    uint8_t on_field() {
        if (!spinup_fields || --spinup_fields) return 0;
        const uint8_t command = pending_play;
        pending_play = 0;
        running = true;
        return command;
    }

    void cancel_spinup(bool spindle_running) {
        spinup_fields = 0;
        pending_play = 0;
        running = spindle_running;
    }
};
#endif
