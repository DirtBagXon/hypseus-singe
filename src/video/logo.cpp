/*
 * ____ HYPSEUS COPYRIGHT NOTICE ____
 *
 * Copyright (C) 2026 DirtBagXon
 *
 * This file is part of HYPSEUS SINGE, a laserdisc arcade game emulator
 *
 * HYPSEUS SINGE is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * HYPSEUS SINGE is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#include "logo.h"
#include "splash.h"
#include <algorithm>
#include <cmath>
#include <SDL3_image/SDL_image.h>

namespace {
    SDL_Renderer *cached_renderer = nullptr;
    SDL_Texture *logo_texture = nullptr;
    Uint64 fade_start_ticks = 0;
    constexpr Uint64 fade_duration_ms = 900;

    constexpr SDL_FRect logo_source = {
        0x011, 0x00, EMBW, 0x54
    };
    constexpr SDL_FRect laserdisc_source = {
        0x154, 0x05, 0x4A, 0x50
    };

    bool createLogoTexture(SDL_Renderer *renderer)
    {
        if (!renderer)
            return false;

        if (logo_texture && cached_renderer == renderer)
            return true;

        if (logo_texture) {
            SDL_DestroyTexture(logo_texture);
            logo_texture = nullptr;
            cached_renderer = nullptr;
        }

        SDL_IOStream *io = SDL_IOFromConstMem(ghc, sizeof(ghc));
        if (!io)
            return false;

        SDL_Surface *surface = IMG_Load_IO(io, true);
        if (!surface)
            return false;

        const SDL_PixelFormatDetails *fmt = SDL_GetPixelFormatDetails(surface->format);
        if (fmt) {
            const Uint32 key = SDL_MapRGB(fmt, nullptr, 0x00, 0x00, 0x00);
            SDL_SetSurfaceColorKey(surface, true, key);
        }

        logo_texture = SDL_CreateTextureFromSurface(renderer, surface);
        SDL_DestroySurface(surface);

        if (!logo_texture)
            return false;

        SDL_SetTextureBlendMode(logo_texture, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(logo_texture, SDL_SCALEMODE_LINEAR);
        cached_renderer = renderer;
        fade_start_ticks = SDL_GetTicks();
        return true;
    }
}

bool printLogo(SDL_Renderer *renderer, const SDL_FRect *destination)
{
    if (!createLogoTexture(renderer))
        return false;

    float logo_w = 200.0f;
    float y = 80.0f;

    SDL_FRect default_destination{};
    const SDL_FRect *dst = destination;

    if (!dst) {
        int output_w = 0;
        int output_h = 0;

        if (!SDL_GetCurrentRenderOutputSize(renderer, &output_w, &output_h))
            return false;

        float scale = 1.0f - std::exp(-2.0f * std::max(0.0f, output_w - 720.0f) / (3840.0f - 720.0f));
        scale /= (1.0f - std::exp(-2.0f));

        logo_w = 200.0f + 200.0f * std::min(scale, 1.0f);
        y = 80.0f + 70.0f * std::min(scale, 1.0f);

        const float logo_h = logo_w * 0x48 / EMBW;

        default_destination = {
            (output_w - logo_w) * 0.49f,
            y, logo_w, logo_h
        };

        dst = &default_destination;
    }

    const float scale = dst->w / static_cast<float>(EMBW);
    SDL_FRect laserdisc_destination = {
        dst->x + (EMBW - (DSC / 2.0f) + 4.0f) * scale,
        dst->y, DSC * scale, DSC * scale
    };

    const Uint64 elapsed = SDL_GetTicks() - fade_start_ticks;
    const float fade = (elapsed >= fade_duration_ms)
        ? 1.0f
        : static_cast<float>(elapsed) / static_cast<float>(fade_duration_ms);
    const Uint8 alpha = static_cast<Uint8>(fade * 255.0f);
    SDL_SetTextureAlphaMod(logo_texture, alpha);

    const bool laserdisc_drawn = SDL_RenderTexture(
        renderer, logo_texture, &laserdisc_source, &laserdisc_destination);
    const bool logo_drawn = SDL_RenderTexture(renderer, logo_texture, &logo_source, dst);

    SDL_SetTextureAlphaMod(logo_texture, 255);
    return laserdisc_drawn && logo_drawn;
}

void destroyLogo()
{
    if (logo_texture)
        SDL_DestroyTexture(logo_texture);

    logo_texture = nullptr;
    cached_renderer = nullptr;
    fade_start_ticks = 0;
}
