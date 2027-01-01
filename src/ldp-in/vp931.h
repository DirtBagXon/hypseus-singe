/*
 * Philips 22VP931 high-level command adapter for Hypseus.
 *
 * Firefox-specific implementation.
 *
 * The important distinction here is between a real 22VP931 frame-follow
 * operation and a destructive VLDP search. Firefox may issue Fxxxxx commands
 * while the player is already running. We therefore:
 *
 *   1. let normal playback absorb small frame-follow differences;
 *   2. use VLDP's skip path for modest corrections while staying in PLAYING;
 *   3. use pre_search() only for genuine discontinuities;
 *   4. keep only the newest discontinuity while a search is in flight.
 *
 * This keeps the existing firefox.cpp transport interface unchanged.
 *
 * Copyright (C) 2001-2005 Mark Broadhead 2026 DirtBagXon
 * Distributed under the GNU GPL, version 3 or later.
 */
#ifndef VP931_H
#define VP931_H

namespace vp931
{
void set_data_ready_callback(void (*callback)(bool));

unsigned char read();
void write(unsigned char u8Value);

bool is_dav_active();
bool is_dak_active();
bool is_oprt_active();

void change_write_line(bool bActive);
void change_read_line(bool bActive);
void change_reset_line(bool bActive);

/*
 * Called once per laserdisc field/status IRQ phase.
 *
 * This is both the VP931 status/VBI update point and the place where
 * completion of a nonblocking VLDP search is consumed.
 */
void report_vsync();

void reset();

} // namespace vp931

#endif
