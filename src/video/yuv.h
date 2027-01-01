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

// Part of the HYPSEUS emulator

#ifndef YUVMAP_H
#define YUVMAP_H

#define TITLE_LENGTH 42

#define YUV_H 0x00
#define YUV_V 0x01
#define YUV_FLAG_BLEND     0x01
#define YUV_FLAG_GRAYSCALE 0x02
#define YUV_FLAG_LUMA      0x04

enum
{
    YUV_BLANK = 0,
    YUV_VISIBLE,
    YUV_SHUTTER,
    YUV_FLASH
};

#endif
