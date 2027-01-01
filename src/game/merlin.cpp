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
*
* Huge thanks goes to Shaun Wood for permission to use the Merlin firmware V6.1.
*
* Original firmware remains unmodified. The menu/board-selection phase is
* replaced by an explicit RAM handoff.
*
* NOTES:
*
* Merlin SDQ is always in the same order:
*
* - Bats
* - Skeletons
* - Zombie Hands
* - Rock Fall & Earthquake
* - Mousers & Blue Lizard Man
* - Geyser
* - Hydra/Snakes & Platforms
* - Mummy
* - Totem
* - Fire Goddess
* - River
* - Dragon
* - Jellyfish
* - Snake
* - Castle - Finale
*
*/

#include "config.h"
#include "merlin.h"
#include "../hypseus.h"
#include "../cpu/generic_z80.h"
#include "../ldp-in/ldv1000.h"
#include "../ldp-out/ldp.h"
#include "../video/yuv.h"
#include "../io/conout.h"
#include <plog/Log.h>

namespace video
{
    extern void set_yuv_scale(int, uint8_t);
    extern void set_yuv_blank(int, uint8_t);
}

merlin::merlin()
{
    m_prefer_samples = false;
    m_game_uses_video_overlay = true;
    m_video_no_overlay = false;
    m_soundchip_address_latch = 0;
    m_switchA = 0xf3;
    m_switchB = 0xf7;
    m_num_sounds = 0;

    std::memset(m_cpumem, 0xff, sizeof(m_cpumem));
    std::memset(m_service_image, 0xff, sizeof(m_service_image));

    cpu::change_irq(0, 0, MERLIN_IRQ_PERIOD);

    cpu::change_timing_mode(0, cpu::interupt_timer::CPU_TIMING_CYCLE_EXACT);

    cpu::change_interleave(16);
}

superdon::superdon()
{
    m_shortgamename = "superdon";
    m_game_type = GAME_SUPERD;
    m_disc_fps = 29.97;
    m_service_pos = 0x20;
    m_tiles = 0x0e;

    static const rom_def roms[] =
    {
        {"sdq-mln-bank.bin", nullptr, &m_cpumem[0], 0xa000, 0xd2bcc463},
        {"mln-services.bin", nullptr, m_service_image, 0x300, 0xdaa6200e},
        {nullptr, nullptr, nullptr, 0, 0}
    };

    m_rom_list = roms;
}

lair2e::lair2e()
{
    m_shortgamename = "lair2e";
    m_game_type = GAME_DL2E;
    m_disc_fps = 29.97;
    m_service_pos = 0x08;
    m_tiles = 0x28;

    video::set_yuv_scale(3, YUV_H);

    static const rom_def roms[] =
    {
        {"dl2e-mln-bank.bin", nullptr, &m_cpumem[0], 0xa000, 0x79093015},
        {"mln-services.bin", nullptr, m_service_image, 0x300, 0xdaa6200e},
        {nullptr, nullptr, nullptr, 0, 0}
    };

    m_rom_list = roms;
}

void merlin::prepare_handoff()
{
    std::memset(m_cpumem + 0xa000, 0, 0x800);
    std::memcpy(m_cpumem + 0xa400, m_service_image, sizeof(m_service_image));

    // Handoff assumptions: application enabled (bit 2), normal bus wiring
    // (bit 7 clear), standard Lair IRQ timer (bits 0 and 3 clear).
    m_cpumem[0xa001] = 0x04;
    m_cpumem[0xa420] = 0x00;
    m_cpumem[0xa421] = 0xa4; // command buffer initially at $A400
    m_cpumem[0xa503] = 1;    // disable attract-time game rotation
    m_cpumem[0xa7f0] = m_service_pos;
    m_failed = false;
    m_delays = merlin_delay();
    m_seek_fields = 0;
    m_delays.seek_enabled = false; // starts without a delay until 1 + $95
}

void merlin::patch_roms()
{
    prepare_handoff();
}

void merlin::reset()
{
    prepare_handoff();
    ldv1000::reset();
    game::reset();
}

void merlin::do_nmi()
{
    lair::do_nmi();
}

void merlin::OnVblank()
{
    lair::OnVblank();
    if (m_seek_fields) --m_seek_fields;
    const Uint8 command = m_delays.on_field();
    if (command && !m_failed) {
        ldv1000::write(0xff);
        ldv1000::write(command);
    }
}

void merlin::unsupported(const char *reason, Uint8 value)
{
    if (!m_failed) {
        LOGE << m_shortgamename << ": " << reason << " value=0x" << std::hex
             << unsigned(value) << " PC=0x" << Z80_GET_PC
             << "; stopping rather than returning fabricated success";
        m_failed = true;
        set_quitflag();
    }
}

void merlin::player_write(Uint8 value)
{
    if (m_failed) return;

    // The firmware uses 0x93 followed by a raw disc ID; upstream's player
    // has one framefile. Do not silently turn this into a successful search.
    if (value == 0x93) {
        unsupported("disc-switch requested (single-game adapter only)", value);
        return;
    }
    // $A570/$A590 queue digit + 0x95; $A6C0 queues digit + 0x94.
    // Decoder consumes last buffered digit bit 0, then clears the buffer.
    if (value == 0x94 || value == 0x95) {
        const unsigned argument = ldv1000::get_buffered_frame() % 10;
        m_delays.configure(value, argument);
        ldv1000::clear(); // do not leak extension digits into the next seek
        return;
    }
    if (value == 0xf7)
    {
        const unsigned requested = ldv1000::get_buffered_frame();
        const unsigned to = requested > 0 ? requested - 1 : 0;
        const bool step = ((unsigned)requested < m_tiles) ? false : true;

        if (step && to != requested)
        {
            char digits[6];
            std::snprintf(digits, sizeof(digits), "%05u", to);

            ldv1000::clear();

            for (int i = 0; i < 5; ++i)
                ldv1000::add_digit(digits[i]);
        }

        // NTSC field counts. Measure in the same coordinates as the backend.
        m_seek_fields = 0;

        if (m_delays.seek_enabled && m_delays.running)
        {
            const unsigned from = g_ldp->get_current_frame();
            if (from <= 65535)
            {
                const unsigned tracks = from > to ? from - to : to - from;
                m_seek_fields = tracks < 200 ? (tracks * 6 + 650) / 167
                                             : (tracks + 8817) / 576;
            }
        }

        // a seek from stopped also establishes position
        m_delays.cancel_spinup(true);
    }
    if ((value == 0xfd || (value >= 0xa1 && value <= 0xa7)) &&
        m_delays.defer_play(value)) return;
    if (value == 0xf9) m_delays.cancel_spinup(false);
    if (value == 0xf9 || value == 0xfb || value == 0xfe || value == 0xa0 ||
        value == 0xfd || value == 0xf3 || (value >= 0xa1 && value <= 0xa7))
        m_seek_fields = 0;
    if (value == 0xfb || value == 0xa0 || value == 0xfe)
        m_delays.cancel_spinup(m_delays.running);
    // Reject unknown opcodes explicitly, rather than let ldv1000 silently
    // discard them. These are the commands implemented in upstream master.
    switch (value) {
    case 0xbf: case 0x0f: case 0x8f: case 0x4f: case 0x2f:
    case 0xaf: case 0x6f: case 0x1f: case 0x9f: case 0x5f:
    case 0xf4: case 0xfc: case 0xa0: case 0xa1: case 0xa2:
    case 0xa3: case 0xa4: case 0xa5: case 0xa6: case 0xa7:
    case 0xf9: case 0xf3: case 0xfd: case 0xfe: case 0xf7:
    case 0xc2: case 0xb1: case 0xb2: case 0xb3: case 0xb4:
    case 0xb5: case 0xb6: case 0xb7: case 0xb8: case 0xb9:
    case 0xba: case 0xcd: case 0xce: case 0xfb: case 0xff:

        // Transport approximation: Dexter's command buffer need not insert
        // LD-V1000 NO ENTRY bytes. Re-arm upstream's ready latch per byte.
        ldv1000::write(0xff);
        ldv1000::write(value);
        break;
    case 0x3f: // inspect dl2e here
        if (m_game_type == GAME_DL2E)
            if (g_ldp->get_current_frame() == 0x5ABu)
                video::set_yuv_blank(YUV_SHUTTER, 4);

        ldv1000::write(0xff);
        ldv1000::write(value);
        break;
    default:
        unsupported("unknown player command", value);
    }
}

void merlin::input_enable(Uint8 move, Sint8 mouseID)
{
    switch (move) {
    case SWITCH_UP:
        m_joyskill_val &= (unsigned char)~1; // clear bit 0
        break;
    case SWITCH_DOWN:
        m_joyskill_val &= (unsigned char)~2; // clear bit 1
        break;
    case SWITCH_LEFT:
        m_joyskill_val &= (unsigned char)~4; // clear bit 2
        break;
    case SWITCH_RIGHT:
        m_joyskill_val &= (unsigned char)~8; // clear bit 3
        break;
    case SWITCH_START1:
        m_misc_val &= ~1; // clear bit 0 ...
        break;
    case SWITCH_START2:
        m_misc_val &= ~2; // clear bit 1
        break;
    case SWITCH_BUTTON1:  // SWORD
        m_joyskill_val &= (unsigned char)~0x10; // clear bit 4
        break;
    case SWITCH_COIN1:
        m_misc_val &= (unsigned char)~0x04;
        break;
    case SWITCH_COIN2:
        m_misc_val &= (unsigned char)~0x08;
        break;
    case SWITCH_TILT:
        if (m_pScoreboard) {
            m_bScoreboardVisibility = !m_bScoreboardVisibility;
            m_pScoreboard->ChangeVisibility(m_bScoreboardVisibility);
            m_video_overlay_needs_update |= m_pScoreboard->is_repaint_needed();
        }
        break;
    default:
        break;
    }
}

void merlin::input_disable(Uint8 move, Sint8 mouseID)
{
    switch (move) {
    case SWITCH_UP:
        m_joyskill_val |= 1; // set bit 0
        break;
    case SWITCH_DOWN:
        m_joyskill_val |= 2; // set bit 1
        break;
    case SWITCH_LEFT:
        m_joyskill_val |= 4; // set bit 2
        break;
    case SWITCH_RIGHT:
        m_joyskill_val |= 8; // set bit 3
        break;
    case SWITCH_START1:
        m_misc_val |= 1; // PLAYER 1
        break;
    case SWITCH_START2:
        m_misc_val |= 2; // set bit 1
        break;
    case SWITCH_BUTTON1: // SWORD
        m_joyskill_val |= 0x10; // set bit 4
        break;
    case SWITCH_BUTTON2:
    case SWITCH_BUTTON3:
        break;
    case SWITCH_COIN1:
        m_misc_val |= 0x04;
        break;
    case SWITCH_COIN2:
        m_misc_val |= 0x08;
        break;
    default:
        break;
    }
}

Uint8 merlin::cpu_mem_read(Uint16 addr)
{
    if (addr == 0xc020) {
        if (m_delays.spinup_fields) return 0x64; // Dexter SPINNING_UP status
        // Re-arm status without changing numeric response-stack bytes.
        ldv1000::write(0xff);
        // Poll the real player throughout. Only hold back search success.
        // Errors, busy status and stacked frame digits pass through.
        const Uint8 reply = ldv1000::read();
        if (reply == 0x90) m_seek_fields = 0;
        if (m_seek_fields && reply == 0xd0) return 0x50;
        return reply;
    }
    return lair::cpu_mem_read(addr);
}

void merlin::cpu_mem_write(Uint16 addr, Uint8 value)
{
    if (addr >= 0xa000 && addr < 0xa800) {
        // Includes executable service RAM. M80 fetches from m_cpumem directly.
        // Avoid lair's A01C sample substitution for this different program.
        m_cpumem[addr] = value;
        return;
    }
    if (addr == 0xE010) {
        switch (value) {
        case 0x0E:
            m_cpumem[0xC000] = m_switchA;
            break;
        case 0x0F:
            m_cpumem[0xC000] = m_switchB;
            break;
        default:
            break;
        }
    }
    if (addr == 0xe020) {
        player_write(value);
        return;
    }
    if (addr == 0xe000 || addr == 0xe008 || addr == 0xe010 ||
        (addr >= 0xe030 && addr <= 0xe03f)) {
        lair::cpu_mem_write(addr, value);
        return;
    }
    if (addr >= 0xa000) {
        if (!m_failed) {
            LOGE << m_shortgamename << ": unmapped write address=0x" << std::hex << addr;
        }
        unsupported("unmapped memory write", value);
    }
    // Writes to ROM are ignored, as on the board.
}

bool merlin::handle_cmdline_arg(const char *arg)
{
    bool bRes = false;

    if (strcasecmp(arg, "-noscoreboard") == 0) {
        m_video_no_overlay = true;
        bRes = true;
    }

    return bRes;
}

/*
 *    Number of Coins Required for one Credit:
 *     1 ······························ A0=OFF, A1=OFF
 *     2 ······························ A0=ON, A1=OFF
 *     Free play ······················ A1=ON
 *
 *    Attract Mode Sound:
 *     Always on ······················ A2=ON, A3=ON
 *     Plays every 8th time ··········· A2=ON, A3=OFF
 *     Always off ····················· A2=OFF
 *
 *    Number of Lives Per Credit:
 *     3 ······························· A4=OFF, A5=ON
 *     5 ······························· A4=OFF, A5=OFF
 *     Unlimited lives ................. A4=ON
 *
 *    Bonus Lives Awarded:
 *     If set for 3 Lives (A5=ON):
 *       Up to 6 bonus lives may be awarded throughout the game
 *     If set for 5 Lives (A5=OFF):
 *       Up to 4 bonus lives may be awarded throughout the game
 *
 *     Bonus Lives ON··················· B3=ON
 *     Bonus Lives OFF ················· B3=OFF
 *
*/

bool merlin::set_bank(unsigned char which_bank, unsigned char value)
{
    bool result = true;

    switch (which_bank) {
    case 0:
        m_switchA = (unsigned char)(value ^ 0xFF);
        break;
    case 1:
        m_switchB = (unsigned char)(value ^ 0xFF);
        break;
    default:
        printline("ERROR: Bank specified is out of range!");
        result = false;
        break;
    }

    return result;
}
