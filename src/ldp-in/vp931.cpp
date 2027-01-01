/*
 * ____ HYPSEUS COPYRIGHT NOTICE ____
 *
 * Copyright (C) 2005-2007 Mark Broadhead 2026 DirtBagXon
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
 *
 * Philips 22VP931 high-level command adapter for Hypseus.
 *
 * Firefox-specific implementation.
 *
 * Design goal:
 *
 * A real 22VP931 is a stateful real-time player. Firefox can therefore send
 * frame-follow commands while video is already running without those commands
 * necessarily meaning "tear down the current playback timeline and start a new
 * seek". Hypseus's VLDP backend has a destructive/nonblocking search path and
 * a separate skip path, so this adapter keeps those semantics distinct.
 *
 *   Fxxxxx  running frame follow:
 *            - small error: leave playback alone
 *            - modest error: use VLDP skip, preserving PLAYING state
 *            - large discontinuity: one nonblocking search
 *
 *   Dxxxxx  search and halt:
 *            - always a genuine search, then remain paused
 *
 *   PLAY     idempotent while already playing
 *
 *   PAUSE    does not launch another search
 *
 * While a search is in flight, only the newest requested discontinuity is
 * retained. Repeated Firefox traffic cannot build a stale seek queue.
 *
 * The transport/DAV behavior remains compatible with firefox.cpp.
 *
 */

#include "vp931.h"
#include "../ldp-out/ldp.h"

#include <plog/Log.h>

#include <algorithm>
#include <cstring>

namespace vp931
{
namespace
{
unsigned char command[3] = {};
unsigned char response[6] = {};
unsigned char input = 0;

unsigned int command_size = 0;
unsigned int response_index = 6;

bool dav = false;

/*
 * Model the two independent VP931 controller handshakes used by MAME:
 *
 *   fromcontroller_pending = a byte is waiting for the 8049 to consume
 *   tocontroller_pending   = a byte is waiting for the 6809 to read
 *
 * These are deliberately separate from the Firefox-facing six-byte DAV
 * packet. DAV remains buffered for the existing FIRQ handler, while the
 * output-pending state is cleared by the actual data read.
 */
bool fromcontroller_pending = false;
bool tocontroller_pending = false;

bool reset_line = false;
bool read_line = false;
bool write_line = false;

void (*data_ready)(bool) = nullptr;

/*
 * A real search is an exceptional operation in the Fxxxxx path.
 *
 * search_* describes the one operation currently in flight.
 * queued_* contains only the newest discontinuity received during that
 * operation.
 */
bool searching = false;
bool search_play = false;
bool search_jump = false;
unsigned int search_target = 0;
unsigned int search_last_frame = 0;

bool queued_search = false;
bool queued_play = false;
bool queued_jump = false;
unsigned int queued_target = 0;

bool have_follow_target = false;
unsigned int follow_target = 0;

// Usual skips are around 90 - we are tolerant here....
static const unsigned int FOLLOW_TOLERANCE = 4;
static const unsigned int FOLLOW_SKIP_MAX = 200;

static inline unsigned int abs_distance(unsigned int a, unsigned int b)
{
    return a > b ? a - b : b - a;
}

static inline void set_dav(bool active)
{
    if (dav == active)
        return;

    dav = active;

    if (data_ready)
        data_ready(active);
}

static inline bool decode_number(unsigned int first, unsigned int &result)
{
    /*
     * For absolute picture commands, bit 3 of the first byte is not a BCD
     * digit. The remaining bytes contain packed decimal digits.
     */
    result = command[first] & (first == 0 ? 7 : 15);

    if (result > 9)
        return false;

    for (unsigned int i = first + 1; i < 3; ++i)
    {
        const unsigned int hi = command[i] >> 4;
        const unsigned int lo = command[i] & 15;

        if (hi > 9 || lo > 9)
            return false;

        result = result * 100 + hi * 10 + lo;
    }

    return true;
}

void begin_search(unsigned int frame, bool play, bool is_jump)
{
    search_target = frame;
    search_play = play;
    search_jump = is_jump;
    search_last_frame = g_ldp->get_current_frame();

    char digits[FRAME_ARRAY_SIZE] = {};
    g_ldp->framenum_to_frame(frame, digits);

    searching = g_ldp->pre_search(digits, false);

    if (!searching)
    {
        LOGW << "VP931: could not start search to frame";
    }
}

void queue_search(unsigned int frame, bool play, bool is_jump)
{
    queued_search = true;
    queued_target = frame;
    queued_play = play;
    queued_jump = is_jump;
}

void request_search(unsigned int frame, bool play, bool is_jump)
{
    const int status = g_ldp->get_status();

    if (searching || status == LDP_SEARCHING)
    {
        /*
         * Do not stack searches. Firefox may continue talking to the player
         * while a real search is completing; the newest destination is the
         * only one that remains useful.
         */
        queue_search(frame, play, is_jump);
        return;
    }

    begin_search(frame, play, is_jump);
}

/*
 * Apply a small Fxxxxx correction without entering LDP_SEARCHING.
 *
 * The ldp-vldp implementation of skip() uses VLDP's native skip operation and
 * repositions the audio stream without going through pre_search(). That is
 * materially closer to a running 22VP931 player than repeatedly issuing
 * searches for every frame-follow command.
 */
bool apply_follow_correction(unsigned int target)
{
    const unsigned int current = g_ldp->get_current_frame();
    const unsigned int distance = abs_distance(target, current);

    if (distance <= FOLLOW_TOLERANCE)
        return true;

    if (distance > FOLLOW_SKIP_MAX)
        return false;

    bool ok = false;

    if (target > current)
    {
        ok = g_ldp->pre_skip_forward(distance);
    }
    else
    {
        ok = g_ldp->pre_skip_backward(distance);
    }

    if (g_ldp->get_external_vblank())
        g_ldp->external_vblank();

    return ok;
}

/*
 * Firefox Fxxxxx semantics.
 *
 * Crucially, the decision is based on the backend's current frame, not merely
 * the difference between two consecutive F commands. The latter can hide a
 * persistent VLDP timing error because the ROM may continue issuing targets
 * four frames apart while VLDP itself is ten frames behind.
 */
void follow_frame(unsigned int frame)
{
    const int status = g_ldp->get_status();

    have_follow_target = true;
    follow_target = frame;

    if (searching || status == LDP_SEARCHING)
    {
        /*
         * Do not launch another search. Retain only the newest destination.
         */
        queue_search(frame, true, true);
        return;
    }

    if (status == LDP_PLAYING)
    {
        if (apply_follow_correction(frame))
            return;

        // Fall back to a search
        request_search(frame, true, true);
        return;
    }

    /*
     * If playback is not running, an initial F command establishes the
     * requested playback position. A near-current target needs no search.
     */
    const unsigned int current = g_ldp->get_current_frame();

    if (abs_distance(frame, current) <= FOLLOW_TOLERANCE)
    {
        g_ldp->pre_play();
        return;
    }

    request_search(frame, true, true);
}

void update_motion()
{
    const int status = g_ldp->get_status();

    if (status == LDP_SEARCHING)
        return;

    if (searching)
    {
        searching = false;

        if (search_play && !reset_line)
            g_ldp->pre_play();
    }

    if (queued_search && !reset_line)
    {
        const unsigned int frame = queued_target;
        const bool play = queued_play;
        const bool jump = queued_jump;

        queued_search = false;

        /*
         * A queued F target can become ordinary playback by the time the
         * previous search completes. Re-evaluate it instead of blindly
         * turning every queued target into another search.
         */
        if (play && jump)
        {
            follow_frame(frame);
        }
        else
        {
            begin_search(frame, play, jump);
        }
    }
}

void execute_command()
{
    /*
     * Firefox can send PLAY every field. Keep the trace useful without
     * flooding the log with identical traffic.
     */

    unsigned int number = 0;

    /*
     * Dxxxxx = search and halt.
     * Fxxxxx = running frame follow.
     */
    if ((command[0] & 0xf0) == 0xd0 || (command[0] & 0xf0) == 0xf0)
    {
        if (!decode_number(0, number))
        {
            LOGW << "VP931: invalid picture BCD";
            return;
        }

        const bool play = (command[0] & 0xf0) == 0xf0;

        if (play)
        {
            follow_frame(number);
        }
        else
        {
            have_follow_target = false;
            request_search(number, false, true);
        }

        return;
    }

    if (command[0] == 0)
    {
        const unsigned int op = command[1] & 0xf0;
        const int status = g_ldp->get_status();

        switch (op)
        {
        case 0x00:
            /*
             * PLAY is idempotent. Never restart a search and never call
             * pre_play() repeatedly while VLDP is already playing.
             */
            if (!searching && !queued_search && status != LDP_SEARCHING && status != LDP_PLAYING)
                g_ldp->pre_play();

            return;

        case 0x20:
            /*
             * PAUSE is a state transition, not a new search.
             */
            if (searching || status == LDP_SEARCHING)
            {
                search_play = false;
                queued_play = false;
            }
            else if (status != LDP_PAUSED)
                g_ldp->pre_pause();

            return;

        case 0xe0:
        case 0xf0:
        {
            /*
             * Relative skip while the player is running.
             *
             * This is the critical distinction exposed by the Firefox trace:
             * 00 f0 01 occurs repeatedly while Fxxxxx playback is running.
             * It is not a request to tear down the playback timeline and
             * search back one frame. It is a one-frame reverse/forward skip.
             *
             * Hypseus has exactly this distinction in ldp: pre_skip_*() goes
             * through the player's skip path, while pre_search() enters the
             * asynchronous search state.
             */
            if (!decode_number(1, number))
            {
                LOGW << "VP931: invalid relative skip BCD";
                return;
            }

            if (!number)
                return;

            /*
             * If a real search is in flight, do not start another one. A
             * relative skip belongs to the running timeline, so defer it
             * rather than converting it into a destructive seek.
             */
            if (searching || status == LDP_SEARCHING)
                return;

            if (status != LDP_PLAYING)
                return;

            if (op == 0xe0)
                g_ldp->pre_skip_forward(number);
            else
                g_ldp->pre_skip_backward(number);

            return;
        }

        default:
            break;
        }
    }

}

} // namespace

void set_data_ready_callback(void (*callback)(bool))
{
    data_ready = callback;
}

unsigned char read()
{
    /*
     * MAME's philips_22vp931_device::data_r() clears the
     * to-controller pending flag as soon as the 6809 reads the byte.
     * Keep that handshake independent from the existing six-byte DAV
     * buffering used by Firefox.
     */
    tocontroller_pending = false;

    return response_index < 6 ? response[response_index] : 0;
}

void write(unsigned char value)
{
    /*
     * Equivalent to MAME's data_w(): the byte is now pending for the
     * VP931 controller. The actual command-byte consumption is completed
     * by change_write_line(), which is the existing high-level 6809->VP931
     * strobe in this adapter.
     */
    input = value;
    fromcontroller_pending = true;
}

bool is_dav_active()
{
    return dav;
}

bool is_dak_active()
{
    /*
     * MAME ready_r() is asserted only when no controller byte is pending.
     * RSTDSK still dominates the interface while reset is active.
     */
    return !reset_line && !fromcontroller_pending;
}

bool is_oprt_active()
{
    return !reset_line;
}

void change_write_line(bool active)
{
    if (active != write_line &&
        active &&
        !reset_line)
    {
        command[command_size++] = input;

        /*
         * The 8049 has consumed this byte. Do not delay the command or
         * alter Firefox's existing three-byte command cadence. This is the
         * handshake boundary corresponding to i8049_from_controller_r().
         */
        fromcontroller_pending = false;

        if (command_size == 3)
        {
            command_size = 0;
            execute_command();
        }
    }

    write_line = active;
}

void change_read_line(bool active)
{
    if (read_line && !active && dav)
    {
        ++response_index;

        /*
         * Keep the existing six-byte buffered DAV packet behavior.
         *
         * Firefox's E4A2 FIRQ routine polls the packet as a bounded sequence.
         * Generating a fresh interrupt for every byte causes the ROM to restart
         * its handler and can overwrite the packet in RAM. DAV therefore stays
         * asserted until the sixth byte has been consumed.
         */
        if (response_index == 6)
            set_dav(false);
    }

    read_line = active;
}

void reset()
{
    set_dav(false);

    reset_line = false;
    fromcontroller_pending = false;
    tocontroller_pending = false;
    read_line = false;
    write_line = false;

    command_size = 0;
    response_index = 6;

    searching = false;
    search_play = false;
    search_jump = false;
    search_target = 0;
    search_last_frame = 0;

    queued_search = false;
    queued_play = false;
    queued_jump = false;
    queued_target = 0;

    have_follow_target = false;
    follow_target = 0;

    input = 0;

    std::memset(command, 0, sizeof(command));
    std::memset(response, 0, sizeof(response));
}

void change_reset_line(bool active)
{
    if (active == reset_line)
        return;

    if (active)
    {
        reset();

        /*
         * Do not manufacture a second seek. If the emulated board resets
         * while VLDP is already searching, update_motion() will continue to
         * observe the backend state on subsequent fields.
         */
        if (g_ldp->get_status() == LDP_PLAYING)
            g_ldp->pre_pause();
    }

    reset_line = active;
}

void report_vsync()
{
    update_motion();

    if (reset_line || dav)
        return;

    std::memset(response, 0, sizeof(response));

    const int status = g_ldp->get_status();
    unsigned int frame = g_ldp->get_current_frame();

    if (status == LDP_SEARCHING)
    {
        /*
         * Never report the destination before VLDP has completed the search.
         * During a running F search, hold the last known frame.
         */
        if (searching && search_jump)
        {
            frame = search_last_frame;
            response[3] = search_play ? 4 : 5;
        }
        else
        {
            response[3] = 8;
        }
    }
    else if (status == LDP_PLAYING)
    {
        response[3] = 4;
    }
    else if (status == LDP_PAUSED)
    {
        response[3] = 5;
    }

    if (response[3] == 4 || response[3] == 5)
    {
        frame = std::min(frame, 79999u);

        /*
         * Firefox-specific VBI approximation. VLDP does not expose the
         * original player line-18 field code, so preserve the established
         * F/A-style packet used by the Firefox adapter.
         */
        response[0] = (g_ldp->get_vblank_mini_count() & 1) ? 0xa0 : 0xf0;
        response[0] |= frame / 10000;
        response[1] = ((frame / 1000 % 10) << 4) | (frame / 100 % 10);
        response[2] = ((frame / 10 % 10) << 4) | (frame % 10);
    }

    response_index = 0;

    /* A fresh response byte is now pending for the 6809. */
    tocontroller_pending = true;
    set_dav(true);
}

} // namespace vp931
