/*
 * ____ HYPSEUS COPYRIGHT NOTICE ____
 *
 * Copyright (C) 2001 Mark Broadhead 2026 DirtBagXon
 *
 * This file is part of HYPSEUS, a laserdisc arcade game emulator
 *
 * HYPSEUS is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifndef FIREFOX_H
#define FIREFOX_H

#include "game.h"

#define FIREFOX_OVERLAY_W 480
#define FIREFOX_OVERLAY_H 496

/*
 * Firefox has:
 *
 *   256 tile/alpha palette entries
 *   256 sprite palette entries
 *
 */
#define FIREFOX_TILE_COLORS   256
#define FIREFOX_SPRITE_COLORS 256
#define FIREFOX_COLORS        256

/*
 * MAME documents a 0x30000-byte sprite ROM region:
 *
 *   6 x 16-bit planes
 *   16 x 16 pixels
 *   192 bytes per decoded sprite
 *
 * 0x30000 / 192 = 1024 sprites.
 */
#define FIREFOX_SPRITE_ROM_SIZE 0x30000

class firefox : public game
{
public:
    firefox();

    typedef enum {
	FF_FIR1,
	FF_FIR2,
	FF_EXP1,
	FF_EXP2,
	FF_EXP3,
	FF_LEND,
	FF_MACH,
	FF_CNDO,
	FF_STRT,
	FF_LKON,
	FF_SPME,
	FF_SELT
    } FireFoxSound;

    bool init() override;
    void shutdown() override;

    void do_nmi() override;
    void do_irq(unsigned int) override;
    void do_firq();

    Uint8 cpu_mem_read(Uint16 addr) override;
    void cpu_mem_write(Uint16 addr, Uint8 value) override;

    void input_enable(Uint8, Sint8) override;
    void input_disable(Uint8, Sint8) override;

    void OnVblank() override;

    void set_preset(int) override;
    bool set_bank(unsigned char, unsigned char) override;
    void set_version(int) override;

    void palette_calculate() override;
    void repaint() override;

protected:
    void render_tile_pixel(SDL_Surface *surface, int x, int y, Uint8 colour);
    void render_sprite_pixel(SDL_Surface *surface, int x, int y, Uint8 colour, bool transparent);
    void draw_sprites(SDL_Surface *surface);
    void get_tile_rgb(Uint8 index, Uint8 &r, Uint8 &g, Uint8 &b) const;
    void get_sprite_rgb(Uint8 index, Uint8 &r, Uint8 &g, Uint8 &b) const;

    int ad_converter_channel;
    bool palette_modified;

    int current_bank;

    Uint8 sprite_palette[0x300];
    Uint8 tile_palette[0x300];

    unsigned int m_sprite_bank;

    void OnMouseMotion(Uint16, Uint16, Sint16, Sint16, Sint8) override;

    void get_palette_rgb(bool sprite, int index, Uint8 &r, Uint8 &g,
                          Uint8 &b, bool &transparent) const;

    int find_or_add_compositor_color(Uint8 r, Uint8 g, Uint8 b, bool transparent,
                                     SDL_Color *colors, int &color_count);

    Uint8 character[0x2000];

    /*
     * Banked table ROM.
     *
     * The current Hypseus Firefox driver uses 0x10000 bytes here because
     * the 3000-3fff window is selected from four 0x4000-byte regions.
     */
    Uint8 rombank[0x10000];

    /*
     * MAME's Firefox sprite ROM region.
     */
    Uint8 sprite_rom[FIREFOX_SPRITE_ROM_SIZE];

    /*
     * Firefox input banks:
     *
     * 0 = RDIN0
     * 1 = RDIN1
     * 2 = DIP 0
     * 3 = DIP 1
     * 4 = ADC channel 0 / pitch
     * 5 = ADC channel 1 / yaw
     */
    Uint8 banks[6];

    /*
     * 0x42a0 DSKLATCH.
     */
    Uint8 m_u8DskLatch;
    Uint8 m_u8DskReadLatch;

    /*
     * Hardware state.
     */
    bool m_bFIRQLatch;
    bool m_bIRQLatch;

    /*
     * Separate MAME-style tile and sprite palettes.
     *
     * Each contains R, G and B planes of 256 bytes.
     */
    Uint8 m_tile_palette[0x300];
    Uint8 m_sprite_palette[0x300];
};

class firefoxa : public firefox
{
public:
    firefoxa();
};

#endif
