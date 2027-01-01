/*
 * ____ DAPHNE COPYRIGHT NOTICE ____
 *
 * Copyright (C) 2001 Matt Ownby
 *
 * This file is part of DAPHNE, a laserdisc arcade game emulator
 *
 * DAPHNE is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * DAPHNE is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

// lair.h

#ifndef LAIR_H
#define LAIR_H

#include "game.h"
#include "../scoreboard/scoreboard_collection.h"

#define LAIR_IRQ_PERIOD 32.768 // # of ms of IRQ period
#define LAIR_CPU_HZ 4000000    // speed of cpu

#define ACE_BOOTFRAME "145"
#define ACE_SPLASHFRAME "162"
#define LAIR_BOOTFRAME "173"
#define LAIR_SPLASHFRAME "355"

enum { S_DL_CREDIT, S_DL_ACCEPT, S_DL_BUZZ };

class lair : public game
{
  public:
    lair();
    bool init() override;
    void shutdown() override;
    void do_irq(unsigned int) override;
    void do_nmi() override;
    Uint8 cpu_mem_read(Uint16 addr) override;
    void cpu_mem_write(Uint16 addr, Uint8 value) override;
    void input_enable(Uint8, Sint8) override;
    void input_disable(Uint8, Sint8) override;
    void OnVblank() override;
    void OnLDV1000LineChange(bool bIsStatus, bool bIsEnabled) override;
    void repaint() override;
    void init_overlay_scoreboard();
    void palette_calculate() override;
    void set_preset(int) override;
    bool set_bank(unsigned char, unsigned char) override;
    void set_version(int) override;
    bool handle_cmdline_arg(const char *arg) override;

    // what follows are functions specific to this class
    Uint8 read_C010();
    void patch_roms() override;

  protected:
    Uint8 m_soundchip_id;
    Uint8 m_soundchip_address_latch;
    Uint64 m_status_strobe_timer; // indicates when the last status strobe
                                  // occurred
    unsigned char m_switchA;      // dip switch bank A (enabled low)
    unsigned char m_switchB;      // dip switch bank B (enabled low)
    unsigned char m_joyskill_val; // joystick and space ace skill (enabled low)
    unsigned char m_misc_val;     // player1/2 buttons, coin insertion, LD-V1000
                                  // strobe (enabled low)

    bool m_uses_pr7820;  // enables emulation of an older PR-7820 player instead
                         // of an LD-V1000
    bool m_leds_cleared; // minor hack for real SA annunciator boards

    // whether scoreboard is currently visible or not
    bool m_bScoreboardVisibility;

    // whether we're using the annunciator board for Space Ace
    bool m_bUseAnnunciator;

    // the scoreboard instance that we interract with
    IScoreboard *m_pScoreboard;
};

// dragon's lair enhanced roms v1.1
class dle11 : public lair
{
  public:
    dle11();
    void patch_roms() override;
};

// dragon's lair enhanced roms v2.0
class dle2 : public lair
{
  public:
    dle2();
    void patch_roms() override;
    void set_version(int) override;
};

// Space Ace rev A3
class ace : public lair
{
  public:
    ace();
    void set_version(int) override;
    void patch_roms() override;
    bool handle_cmdline_arg(const char *arg) override;
};

// Space Ace enhanced
// (I inherit from the ace class so we can use the annunciator)
class sae : public ace
{
  public:
    sae();
    void patch_roms() override;
};

// old DL revisions w/PR-7820 player
class lairalt : public lair
{
  public:
    lairalt();
    void set_preset(int) override;
    void set_version(int) override;
};

#endif
