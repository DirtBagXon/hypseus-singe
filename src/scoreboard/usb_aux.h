/*
 * ____ HYPSEUS COPYRIGHT NOTICE ____
 *
 * Copyright (C) 2026 DirtBagXon
 *
 * This file is part of HYPSEUS, a laserdisc arcade game emulator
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
 *
 * Portable serial auxiliary-output interface for external game hardware.
 * The wire protocol is ASCII, avoiding compiler-dependent struct packing.
 */

#ifndef USB_AUX_H
#define USB_AUX_H

#include <cstdint>

namespace usb_aux
{
    enum class DeviceType
    {
        USB,
        ACM,
        COM
    };

    bool Configure(DeviceType type, unsigned int port, unsigned int baud);
    void SetRTS(bool enabled);
    bool IsEnabled();
    bool IsConnected();

    bool Init();
    void Shutdown();

    // Wire format: AUX,<event>,<value> followed by newline.
    bool SendEvent(uint16_t event, int32_t value);

    // Send a named, Lua-extensible event. Fields are validated and cannot
    // contain commas, CR, LF, or other control characters.
    bool SendCommand(const char *kind, const char *name, const char *value);
}

// Common event IDs. Games may define additional IDs in their own headers.
enum USBAuxEvent : uint16_t
{
    BADLANDS_SHOOT_LAMP = 1,
    GPWORLD_SHIFT_STATE
};

#endif // USB_AUX_H
