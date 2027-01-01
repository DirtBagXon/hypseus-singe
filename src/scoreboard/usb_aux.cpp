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
 */

#include "usb_aux.h"

#include "../io/serialib.h"
#include <plog/Log.h>
#include <cstdio>
#include <cstddef>

namespace
{
    serialib g_aux_serial;
    bool g_aux_enabled = false;
    bool g_aux_connected = false;
    bool g_aux_rts = false;
    usb_aux::DeviceType g_aux_type = usb_aux::DeviceType::USB;
    unsigned int g_aux_port = 0;
    unsigned int g_aux_baud = 0;
}

namespace usb_aux
{
    bool Configure(DeviceType type, unsigned int port, unsigned int baud)
    {
        if (g_aux_connected)
        {
            LOGE << "USB aux: cannot reconfigure while the port is open";
            return false;
        }

        if (baud == 0 || port > 255)
            return false;

#ifdef _WIN32
        if (type != DeviceType::COM || port == 0)
            return false;
#elif defined(__linux__)
        if (type == DeviceType::COM)
            return false;
#else
        (void)type;
        return false;
#endif

        g_aux_type = type;
        g_aux_port = port;
        g_aux_baud = baud;
        g_aux_enabled = true;
        return true;
    }

    void SetRTS(bool enabled)
    {
        g_aux_rts = enabled;
        if (g_aux_connected)
            g_aux_serial.RTS(enabled);
    }

    bool IsEnabled()
    {
        return g_aux_enabled;
    }

    bool IsConnected()
    {
        return g_aux_connected;
    }

    bool Init()
    {
        if (g_aux_connected)
            return true;
        if (!g_aux_enabled)
        {
            LOGW << "USB aux: not configured; use -usbaux";
            return false;
        }

        char device[64] = {0};
        if (!g_aux_serial.SupportedBaud(g_aux_baud))
        {
            LOGE << "USB aux: unsupported baud rate: " << g_aux_baud;
            return false;
        }

#ifdef _WIN32
        std::snprintf(device, sizeof(device), "\\\\.\\COM%u", g_aux_port);
#elif defined(__linux__)
        switch (g_aux_type)
        {
            case DeviceType::USB:
                std::snprintf(device, sizeof(device), "/dev/ttyUSB%u", g_aux_port);
                break;
            case DeviceType::ACM:
                std::snprintf(device, sizeof(device), "/dev/ttyACM%u", g_aux_port);
                break;
            default:
                LOGE << "USB aux: invalid Linux device type";
                return false;
        }
#else
        return false;
#endif

        int usb = g_aux_serial.openDevice(device, g_aux_baud);

        struct timespec delta = {0, 10000000};
        nanosleep(&delta, &delta);

        if (usb != 1)
        {
            LOGE << "USB aux: failed to open serial device: " << device;
            return false;
        }

        g_aux_serial.flushReceiver();
        g_aux_serial.DTR(false);
        g_aux_serial.RTS(g_aux_rts);

        nanosleep(&delta, &delta);
        g_aux_serial.flushReceiver();
        g_aux_connected = true;
        LOGI << "USB aux: opened " << device << " at " << g_aux_baud << " baud";
        g_aux_serial.writeString("AUX,HELLO,1\n");
        return true;
    }

    void Shutdown()
    {
        if (!g_aux_connected)
            return;
        g_aux_serial.flushReceiver();

        struct timespec delta = {0, 300000};
        nanosleep(&delta, &delta);

        g_aux_serial.closeDevice();
        g_aux_connected = false;
    }

    bool SendEvent(uint16_t event, int32_t value)
    {
        if (!g_aux_connected)
            return false;

        char packet[48];
        const int length = std::snprintf(packet, sizeof(packet), "AUX,%u,%ld\n",
                                         static_cast<unsigned int>(event),
                                         static_cast<long>(value));
        if (length <= 0 || static_cast<std::size_t>(length) >= sizeof(packet))
            return false;

        return g_aux_serial.writeString(packet) == 1;
    }

    static bool valid_field(const char *value, std::size_t max_length, bool name_field)
    {
        if (!value || !*value)
            return false;
        std::size_t length = 0;
        for (const unsigned char *p = reinterpret_cast<const unsigned char *>(value); *p; ++p)
        {
            if (++length > max_length || *p < 0x20 || *p > 0x7e || *p == ',')
                return false;
            if (name_field && !( (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
                                 (*p >= '0' && *p <= '9') || *p == '_' || *p == '-' ||
                                 *p == '.' || *p == ':' ))
                return false;
        }
        return true;
    }

    bool SendCommand(const char *kind, const char *name, const char *value)
    {
        if (!g_aux_connected || !valid_field(kind, 12, true) ||
            !valid_field(name, 32, true) || !valid_field(value, 64, false))
            return false;

        char packet[128];
        const int length = std::snprintf(packet, sizeof(packet), "AUX,%s,%s,%s\n",
                                         kind, name, value);
        if (length <= 0 || static_cast<std::size_t>(length) >= sizeof(packet))
            return false;

        return g_aux_serial.writeString(packet) == 1;
    }

}
