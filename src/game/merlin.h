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

#ifndef SDQMERLIN_H
#define SDQMERLIN_H

#define MERLIN_IRQ_PERIOD 33.232

#include "lair.h"
#include "merlin_delay.h"

class merlin : public lair
{
public:
    merlin();
    void patch_roms() override;
    void reset() override;
    void do_nmi() override;
    void OnVblank() override;
    void input_enable(Uint8, Sint8) override;
    void input_disable(Uint8, Sint8) override;
    bool set_bank(unsigned char, unsigned char) override;
    Uint8 cpu_mem_read(Uint16 addr) override;
    void cpu_mem_write(Uint16 addr, Uint8 value) override;
    bool handle_cmdline_arg(const char *arg) override;
    bool is_merlin() const override { return true; }

protected:
    Uint8 m_service_image[0x300];
    Uint8 m_service_pos;
    unsigned m_tiles = 0;

private:
    void prepare_handoff();
    void player_write(Uint8 value);
    void unsupported(const char *reason, Uint8 value);
    merlin_delay m_delays;
    unsigned m_seek_fields = 0;
    bool m_failed = false;
};

class superdon : public merlin
{
  public:
    superdon();
};

class lair2e : public merlin
{
  public:
    lair2e();
};
#endif
