/*
* ____ DAPHNE COPYRIGHT NOTICE ____
*
* Copyright (C) 2006 Scott C. Duensing, 2025 DirtBagXon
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

/*
* This is SINGE - the Somewhat Interactive Nostalgic Game Engine!
*/

#include <time.h>
#include <cmath>
#include <string>
#include <plog/Log.h>

#include "config.h"

#include "singe.h"
#include "singe/singe_interface.h"

namespace video {
	extern bool get_video_resized();
	extern void set_video_width(Uint16);
	extern void set_video_height(Uint16);
	extern void draw_srt(const char*, uint8_t, int, bool);
}

// Win32 doesn't use strcasecmp, it uses stricmp (lame)
#ifdef WIN32
#define strcasecmp stricmp
#endif

////////////////////////////////////////////////////////////////////////////////

// For intercepting the VLDP MPEG data

extern struct vldp_in_info g_local_info;
extern const struct vldp_out_info *g_vldp_info;

// For mult-game selection

static bool g_selectActive = false;
static uint8_t g_selectAction = 0;

////////////////////////////////////////////////////////////////////////////////

typedef const struct singe_out_info *(*singeinitproc)(const struct singe_in_info *in_info);

// pointer to all info singeproxy gives to us
const struct singe_out_info *g_pSingeOut = NULL;

// info that we provide to the singeproxy
struct singe_in_info g_SingeIn;

// Called by the singeproxy when a script changes its noldp dimensions.
void singe_noldp_size(int width, int height)
{
    singe *instance = static_cast<singe *>(g_SingeIn.pSingeInstance);
    if (instance) instance->set_noldp_size(width, height);
}

// Provide a no laserdisc mode via 'noldp'
bool g_singe_noldp = false;

////////////////////////////////////////////////////////////////////////////////

// by RDG2010
const int singe::i_full_keybd_defs[] =
{
    SDLK_BACKSPACE,    SDLK_TAB,
    SDLK_RETURN,       SDLK_PAUSE,
    SDLK_SPACE,        SDLK_APOSTROPHE,
    SDLK_COMMA,        SDLK_SEMICOLON,
    SDLK_EQUALS,       SDLK_LEFTBRACKET,
    SDLK_RIGHTBRACKET, SDLK_BACKSLASH,
    SDLK_SLASH,        SDLK_DELETE,
    SDLK_PERIOD
};

#define KEYBD_ARRAY_SIZE 15

singe::singe() : m_pScoreboard(NULL)
{
    m_strGameScript           = "";
    m_strDataPaths            = "";
    m_zipAltName              = "";
    m_shortgamename           = "singe";
    m_strName                 = "[Undefined scripted game]";
    m_video_overlay_width     = SINGE_OVERLAY_STANDARD_W; // sensible default
    m_video_overlay_height    = SINGE_OVERLAY_STANDARD_H; // " " "
    m_palette_color_count     = 256;
    m_overlay_size_is_dynamic = true; // this 'game' does reallocate the size of
                                      // its overlay
    m_bMouseEnabled           = true;
    m_dll_instance            = NULL;
    m_bezel_scoreboard        = false;

    m_upgrade_overlay         = GAME_OVERLAY_DEFAULT;
    m_overlay_size            = 0;
    m_crosshair               = true;
    m_running                 = false;
    m_zlua                    = false;

    singe_xratio              = 0.0;
    singe_yratio              = 0.0;
    singe_fvalue              = 0.0;
    singe_trace               = false;

    // by RDG2010
    m_game_type               = GAME_SINGE;
    i_keyboard_mode           = KEYBD_NORMAL;

    i_keyboard_escape         = SDLK_ESCAPE;
    i_keyboard_quit           = SWITCH_QUIT;

}

bool singe_set_noldp()
{
    if (g_singe_noldp) return true;

    if (g_ldp) {
        delete g_ldp;
        g_ldp = NULL;
    }

    g_ldp = new fast_noldp();
    if (!g_ldp || !g_ldp->pre_init()) {
        delete g_ldp;
        g_ldp = NULL;
        LOGE << "Could not initialize LUA no-LDP backend!";
        return false;
    }

    g_singe_noldp = true;
    return true;
}

bool singe::init()
{
    bool bSuccess = false;
    singeinitproc pSingeInit; // pointer to the init proc ...

    pSingeInit = singeproxy_init;
    bSuccess   = true;

    // if pSingeInit is valid ...
    if (bSuccess)
    {
        g_SingeIn.set_quitflag        = set_quitflag;
        g_SingeIn.disable_audio1      = disable_audio1;
        g_SingeIn.disable_audio2      = disable_audio2;
        g_SingeIn.enable_audio1       = enable_audio1;
        g_SingeIn.enable_audio2       = enable_audio2;
        g_SingeIn.switch_altaudio     = switch_altaudio;
        g_SingeIn.framenum_to_frame   = framenum_to_frame;
        g_SingeIn.get_current_frame   = get_current_frame;
        g_SingeIn.pre_change_speed    = pre_change_speed;
        g_SingeIn.pre_pause           = pre_pause;
        g_SingeIn.pre_play            = pre_play;
        g_SingeIn.pre_search          = pre_search;
        g_SingeIn.pre_skip_backward   = pre_skip_backward;
        g_SingeIn.pre_skip_forward    = pre_skip_forward;
        g_SingeIn.pre_step_backward   = pre_step_backward;
        g_SingeIn.pre_step_forward    = pre_step_forward;
        g_SingeIn.pre_stop            = pre_stop;
        g_SingeIn.set_search_blanking = set_search_blanking;
        g_SingeIn.set_skip_blanking   = set_skip_blanking;
        g_SingeIn.framefile_restart   = framefile_restart;
        g_SingeIn.get_framefile       = get_framefile;
        g_SingeIn.g_local_info        = &g_local_info;
        g_SingeIn.g_vldp_info         = g_vldp_info;
        g_SingeIn.get_video_height    = video::get_video_height;
        g_SingeIn.get_video_width     = video::get_video_width;
        g_SingeIn.draw_string         = video::draw_string;
        g_SingeIn.samples_play_sample = samples::play;
        g_SingeIn.set_last_error      = set_last_error;
        g_SingeIn.get_es_path         = get_es_path;
        g_SingeIn.request_screenshot  = request_screenshot;

        // by RDG2010
        g_SingeIn.get_status          = get_status;
        g_SingeIn.get_singe_version   = get_singe_version;
        g_SingeIn.set_ldp_verbose     = set_ldp_verbose;

        g_SingeIn.samples_set_state   = samples::set_state;
        g_SingeIn.samples_is_playing  = samples::is_playing;
        g_SingeIn.samples_end_early   = samples::end_early;
        g_SingeIn.samples_flush_queue = samples::flush_queue;

        // These functions allow the DLL side of SINGE
        // call the functions set_keyboard_mode and get_keyboard_mode inside
        // this very class.

        // Writing this down to hopefully remind myself in the future.
        // The function on the left side is called from the DLL side.
        // The DLL refers to this function from within. In this case
        // singeproxy.cpp
        // Have a look at the "singe_in_info" struct in singe_interface.h for
        // declaration examples.
        //
        // The function on the right side is the wrapper function.
        // It's the function that does something on the Hypseus side.
        //
        // Have a look at the class declaration in singe.h for details.
        // The two lines below basically link these functions together
        // So when the DLL needs something from Hypseus
        // then the DLL knows which function to call.
        g_SingeIn.cfm_set_keyboard_mode = gfm_set_keyboard_mode;
        g_SingeIn.cfm_get_keyboard_mode = gfm_get_keyboard_mode;

	// Number of attached mice
        g_SingeIn.cfm_get_number_of_mice = gfm_number_of_mice;

        // Extended args
        g_SingeIn.cfm_get_xratio         = gfm_get_xratio;
        g_SingeIn.cfm_get_yratio         = gfm_get_yratio;
        g_SingeIn.cfm_get_fvalue         = gfm_get_fvalue;
        g_SingeIn.cfm_get_overlaysize    = gfm_get_overlaysize;
        g_SingeIn.cfm_set_overlaysize    = gfm_set_overlaysize;
        g_SingeIn.cfm_set_custom_overlay = gfm_set_custom_overlay;
        g_SingeIn.cfm_overlay_unmask     = gfm_overlay_unmask;
        g_SingeIn.cfm_set_gamepad_rumble = gfm_set_gamepad_rumble;
        g_SingeIn.cfm_block_quit         = gfm_block_quit;

        // Active bezel
        g_SingeIn.cfm_bezel_enable       = gfm_bezel_enable;
        g_SingeIn.cfm_bezel_type         = gfm_bezel_type;
        g_SingeIn.cfm_second_score       = gfm_second_score;
        g_SingeIn.cfm_bezel_credits      = gfm_bezel_credits;
        g_SingeIn.cfm_player1_score      = gfm_player1_score;
        g_SingeIn.cfm_player2_score      = gfm_player2_score;
        g_SingeIn.cfm_player1_lives      = gfm_player1_lives;
        g_SingeIn.cfm_player2_lives      = gfm_player2_lives;
        g_SingeIn.cfm_bezel_clear        = gfm_bezel_clear;
        g_SingeIn.cfm_bezel_is_enabled   = gfm_bezel_is_enabled;

        /*
        Why a wrapper?

        We can't hook up the function on the Hypseus side (CFMs)
        directly to the functions inside the singe class
        because their pointer types don't match.

        To do function callbacks you need to provide a static function.
        The wrapper function (GFMs) solve this problem.
        */

        g_SingeIn.pSingeInstance = this;
        g_SingeIn.select_altgame = singe::select_altgame;

        g_pSingeOut = pSingeInit(&g_SingeIn);
    }

    return bSuccess;
}

int singe::select_altgame(void *instance, const char **titles, int count)
{
    if (!instance || !titles || count <= 1) return 0;

    singe *self = static_cast<singe *>(instance);
    int selected = 0;

    g_selectAction = 0;
    g_selectActive = true;

    while (!get_quitflag() && (g_singe_noldp || !g_vldp_info ||
                                 g_vldp_info->status != STAT_PAUSED))
    {
        std::string banner = (titles[selected] && *titles[selected]) ?
                              titles[selected] : "(untitled)";
        video::draw_srt(banner.c_str(), 1, 48, false);
        banner = "[START 1: Select]  -  [COIN 1: Next]";
        video::draw_srt(banner.c_str(), 1, 95, true);
        self->blit();
        SDL_check_input();
        g_ldp->think_delay(10);

        if (g_selectAction == 1)
            break;
        if (g_selectAction == 2)
        {
            selected = (selected + 1) % count;
            g_selectAction = 0;
        }
    }

    g_selectActive = false;
    video::draw_srt("-", 2, -1, false);
    self->blit();

    return get_quitflag() ? -1 : selected;
}

void singe::start()
{
    int intReturn = 0;
    LOGI << "Starting Singe version: " <<  show_version().c_str();

    m_vid_w = g_SingeIn.get_video_width();
    m_vid_h = g_SingeIn.get_video_height();

    if (g_game->get_manymouse()) set_axis_mode(false);
    if (g_vldp_info) m_uDiscFPKS = g_vldp_info->uFpks;

    g_pSingeOut->sep_set_surface(m_video_overlay_width, m_video_overlay_height);
    g_pSingeOut->sep_set_static_pointers(&m_disc_fps, &m_uDiscFPKS);
    g_pSingeOut->sep_datapaths(m_strDataPaths.c_str());

    if (m_zlua) g_pSingeOut->sep_rom_compressed();
    g_pSingeOut->sep_altgame(m_zipAltName.c_str());

    if (!g_singe_noldp)
    {
        g_pSingeOut->sep_minseek(g_ldp->get_min_seek_delay() >> 4);
        g_ldp->set_seek_frames_per_ms(0);
        g_ldp->set_min_seek_delay(0);
    }

    switch (m_upgrade_overlay)
    {
    case (1 << 0):
        g_pSingeOut->sep_upgrade_overlay();
        break;
    case (1 << 1):
        g_pSingeOut->sep_fullalpha_overlay();
        break;
    }

    if (!m_crosshair) g_pSingeOut->sep_no_crosshair();
    if (singe_trace) g_pSingeOut->sep_enable_trace();

    g_pSingeOut->sep_startup(m_strGameScript.c_str());

    if (!g_vldp_info && !g_singe_noldp && !get_quitflag()) {
        LOGE << "You must use vldp mode with a framefile or call hypseusSetNoLDP(true) "
             << "at the beginning of your LUA startup script.";
        set_quitflag();
    }

    // if singe didn't get an error during startup...
    if (!get_quitflag())
    {
        m_running = true;
        while (!get_quitflag())
        {
            g_pSingeOut->sep_call_lua("onOverlayUpdate", ">i", &intReturn);
            if (intReturn == 1)
            {
                m_video_overlay_needs_update = true;
            }

            blit();
            SDL_check_input();
            samples::do_queued_callbacks(); // hack to ensure sound callbacks are
                                            // called at a time when lua can
                                            // accept them without crashing
            g_ldp->think_delay(10);         // don't hog cpu, and advance timer
        }

        m_running = false;
        g_pSingeOut->sep_call_lua("onShutdown", "");
    } // end if there was no startup error

    // always call sep_shutdown just to make sure everything gets cleaned up
    g_pSingeOut->sep_shutdown();
}

void singe::shutdown()
{
    if (g_bezelboard.type == SINGE_SB_USB)
    {
        struct timespec delta = {0, 300000};
        nanosleep(&delta, &delta); // Let serial flush
    }

    if (m_pScoreboard)
    {
        m_pScoreboard->PreDeleteInstance();
    }
}

void singe::input_enable(Uint8 input, Sint8 mouseID)
{
    if (g_selectActive)
    {
        if (input == SWITCH_START1)
            g_selectAction = 1;
        else if (input == SWITCH_COIN1)
            g_selectAction = 2;
        else if (input == SWITCH_QUIT)
            set_quitflag();
        return;
    }

    if (g_pSingeOut) // by RDG2010
        g_pSingeOut->sep_call_lua("onInputPressed", "ii", input, mouseID);
}

void singe::input_disable(Uint8 input, Sint8 mouseID)
{
    if (g_selectActive) return;

    if (g_pSingeOut) // by RDG2010
        g_pSingeOut->sep_call_lua("onInputReleased", "ii", input, mouseID);
}

void singe::OnMouseMotion(Uint16 x, Uint16 y, Sint16 xrel, Sint16 yrel, Sint8 mouseID)
{
    if (g_pSingeOut)
        g_pSingeOut->sep_do_mouse_move(x, y, xrel, yrel, mouseID);
}

// game-specific command line arguments handled here
bool singe::handle_cmdline_arg(const char *arg)
{
    const int len            = 256;
    bool bResult             = false;
    static bool bInit        = false;
    static bool scriptLoaded = false;
    char s[len]              = {0};
    int i;

    if (!bInit)
    {
        g_game->set_overlay_upgrade(GAME_OVERLAY_UPGRADE, true);
        g_game->set_dynamic_overlay(true);
        m_upgrade_overlay |= (1 << 0);
        set_axis_mode(true);
        bInit = true;
    }

    if (strcasecmp(arg, "-script") == 0 || strcasecmp(arg, "-zlua") == 0)
    {
        if (strcasecmp(arg, "-zlua") == 0)
            m_zlua = true;

        get_next_word(s, sizeof(s));

        if (mpo_file_exists(s))
        {
            if (!scriptLoaded)
            {
                bResult = scriptLoaded = true;
                m_strGameScript = s;
            }
            else
            {
                printerror("Only one game script or zip may be loaded at a time!");
                bResult = false;
            }
        }
        else
        {
            string strErrMsg = "Game Data file: ";
            strErrMsg += s;
            strErrMsg += " does not exist.";
            printerror(strErrMsg.c_str());
        }
    }
    else if (strcasecmp(arg, "-usealt") == 0 || strcasecmp(arg, "-altscript") == 0)
    {
        get_next_word(s, sizeof(s));
        bResult = true;

        if (s[0] == 0)
        {
            printerror("altscript switch used but no name specified!");
            bResult = false;
        }

        for (int i = 0; i < len && s[i] != '\0'; ++i)
        {
            if (!isalnum(s[i]) && s[i] != int('_')
                    && s[i] != int('-') && s[i] != int('.'))
            {
                bResult = false;
            }
        }

        if (bResult) m_zipAltName = s;
    }
    else if (strcasecmp(arg, "-espath") == 0 || strcasecmp(arg, "-retropath") == 0)
    {
        g_game->set_es_flag(true);
        bResult = true;
    }
    else if (strcasecmp(arg, "-singedir") == 0)
    {
        get_next_word(s, sizeof(s));
        bResult = true;

        if (s[0] == 0)
        {
            printerror("singedir switch used but no singedir specified!");
            bResult = false;
        }
        else if (!safe_dir(s, len))
        {
            printerror("SINGE: Invalid path characters specified");
            bResult = false;
        }

        if (bResult)
        {
            m_strDataPaths = s;
            if (m_strDataPaths.back() != '/')
                m_strDataPaths += '/';
            g_game->set_es_flag(true);
        }
    }
    else if (strcasecmp(arg, "-fullalpha") == 0)
    {
            enableFullAlpha();
            bResult = true;
    }
    else if (strcasecmp(arg, "-8bit_overlay") == 0)
    {
        g_game->set_overlay_upgrade(GAME_OVERLAY_DEFAULT, false);
        m_upgrade_overlay = 0;
        bResult = true;
    }
    else if (strcasecmp(arg, "-nocrosshair") == 0)
    {
        m_crosshair = false;
        bResult = true;
    }
    else if (strcasecmp(arg, "-border") == 0 || strcasecmp(arg, "-sinden") == 0)
    {
        get_next_word(s, sizeof(s));
        i = atoi(s);

        if ((i > 0) && (i < 11))
        {
           g_game->set_outline_border(i<<2);
           g_game->set_manymouse(true);
           bResult = true;
        }
        else
        {
           printerror("SINGE: border out of scope: <1-10>");
        }

        get_next_word(s, sizeof(s));
        int j = *((int*)(&s));

        if (j != 0x62 && j != 0x67 && j != 0x72 && j != 0x77 && j != 0x78)
        {
           printerror("SINGE: invalid border color: w, r, g, b or x");
           bResult = false;
        }
        else
        {
           g_game->set_outline_border_color(j);
        }
    }
    else if (strcasecmp(arg, "-xratio") == 0)
    {
        get_next_word(s, sizeof(s));
        float f = (float)numstr::ToDouble(s);

        if (f > 0 && f < 100)
        {
            singe_xratio = (double)floorf(f * 100) / 100;
            bResult = true;
        }
        else
            printerror("SINGE: ratio should be a float");
    }
    else if (strcasecmp(arg, "-yratio") == 0)
    {
        get_next_word(s, sizeof(s));
        float f = (float)numstr::ToDouble(s);

        if (f > 0 && f < 100)
        {
            singe_yratio = (double)floorf(f * 100) / 100;
            bResult = true;
        }
        else
            printerror("SINGE: ratio should be a float");
    }
    else if (strcasecmp(arg, "-fvalue") == 0)
    {
        get_next_word(s, sizeof(s));
        float f = (float)numstr::ToDouble(s);

        if (f > 0 && f < 100000)
        {
            singe_fvalue = (double)floorf(f * 1000) / 1000;
            bResult = true;
        }
        else
            printerror("SINGE: -fvalue <value> out of range");
    }
    else if (strcasecmp(arg, "-enable_trace") == 0)
    {
        singe_trace = bResult = true;
    }
    return bResult;
}

void singe::palette_calculate()
{
    // This is only used for -8bit overlay
    if (m_upgrade_overlay != 0) return;

    SDL_Color temp_color;

    temp_color.a = 0;

    // go through all colors and compute the palette
    // (start at 2 because 0 and 1 are a special case)
    for (unsigned int i = 2; i < 256; i++)
    {
        temp_color.r = i & 0xE0;        // Top 3 bits for red
        temp_color.g = (i << 3) & 0xC0; // Middle 2 bits for green
        temp_color.b = (i << 5) & 0xE0; // Bottom 3 bits for blue
        palette::set_color(i, temp_color);
    }

    // special case: 00 is reserved for transparency, so 01 becomes fully black
    temp_color.r = temp_color.g = temp_color.b = 0;
    palette::set_color(1, temp_color);

    // safety : 00 should never be visible so we'll make it a bright color to
    // help us
    //  catch errors
    temp_color.r = temp_color.g = temp_color.b = 0xFF;
    palette::set_color(0, temp_color);
}

bool singe::set_noldp_size(int width, int height)
{
    if (video::get_video_resized()) return false;

    if (!g_singe_noldp || std::min(SINGE_WINDOW_MAX, std::max(SINGE_WINDOW_MIN, width)) != width ||
            std::min(SINGE_WINDOW_MAX, std::max(SINGE_WINDOW_MIN, height)) != height)
        return false;

    if (static_cast<Uint32>(width) == m_video_overlay_width &&
        static_cast<Uint32>(height) == m_video_overlay_height)
        return true;

    video::set_video_width(static_cast<Uint16>(width));
    video::set_video_height(static_cast<Uint16>(height));

    m_video_overlay_width = static_cast<Uint32>(width);
    m_video_overlay_height = static_cast<Uint32>(height);

    shutdown_video();
    if (!init_video())
    {
        LOGE << "noldpSetSize: failed to recreate video overlay";
        set_quitflag();
        return false;
    }

    if (g_pSingeOut && g_pSingeOut->sep_set_surface)
        g_pSingeOut->sep_set_surface(width, height);

    return true;
}

void singe::repaint()
{

    Uint32 cur_w;
    Uint32 cur_h;

    switch(m_overlay_size)
    {
    case SINGE_OVERLAY_FULL:
       cur_w = g_singe_noldp ? m_video_overlay_width : g_ldp->get_discvideo_width();
       cur_h = g_singe_noldp ? m_video_overlay_height : g_ldp->get_discvideo_height();
       break;
    case SINGE_OVERLAY_NONSQUARE:
       cur_w = SINGE_OVERLAY_NONSQUARE_W;
       cur_h = SINGE_OVERLAY_STANDARD_H;
       break;
    case SINGE_OVERLAY_CUSTOM:
       cur_w = m_custom_overlay_w;
       cur_h = m_custom_overlay_h;
       break;
    default:
       cur_w = g_singe_noldp ? m_video_overlay_width : (g_ldp->get_discvideo_width()  >> 1);
       cur_h = g_singe_noldp ? m_video_overlay_height : (g_ldp->get_discvideo_height() >> 1);
       break;
    }

    // if the width or height of the mpeg video has changed since we last were
    // here (ie, opening a new mpeg)
    // then reallocate the video overlay buffer
    if ((cur_w != m_video_overlay_width) || (cur_h != m_video_overlay_height))
    {
        if (g_singe_noldp)
        {
            // No laserdisc overlay exists to lock in noldp mode.
            m_video_overlay_width  = cur_w;
            m_video_overlay_height = cur_h;
            shutdown_video();
            if (!init_video())
            {
                LOGE << "Fatal Error, trying to re-create the surface failed!";
                set_quitflag();
                return;
            }
            g_pSingeOut->sep_set_surface(m_video_overlay_width, m_video_overlay_height);
        }
        else if (g_ldp->lock_overlay(1000))
        {
            m_video_overlay_width  = cur_w;
            m_video_overlay_height = cur_h;

            shutdown_video();
            if (!init_video())
            {
                LOGE << "Fatal Error, trying to re-create the surface failed!";
                set_quitflag();
            }
            g_pSingeOut->sep_set_surface(m_video_overlay_width, m_video_overlay_height);
            g_ldp->unlock_overlay(1000); // unblock game video overlay
        }
        else
        {
            LOGE << "Timed out trying to get a lock on the yuv overlay";
            return;
        }
    } // end if dimensions are incorrect

    if (m_bezel_scoreboard)
    {
        if (!m_pScoreboard)
        {
            IScoreboard *pScoreboard = ScoreboardCollection::GetInstance(
			                   NULL, false, false, 0);
            if (pScoreboard)
            {
                switch (g_bezelboard.type)
                {
                case SINGE_SB_BEZEL:
                   ScoreboardCollection::AddType(pScoreboard, ScoreboardFactory::BEZEL);
                   break;
                case SINGE_SB_USB:
                   ScoreboardCollection::AddType(pScoreboard, ScoreboardFactory::USB);
                   break;
                default:
                   ScoreboardCollection::AddType(pScoreboard, ScoreboardFactory::IMAGE);
                   if (g_bezelboard.type == SINGE_SB_PANEL)
                   {
                       m_video_overlay_width = m_video_overlay_width >> 1;
                       video::set_scoreboard_bezel(false);
                   }
                   break;
                }
            } else m_bezel_scoreboard = false;

            m_pScoreboard = pScoreboard;
            goto exit;
        }

        if (g_bezelboard.clear)
        {
            m_pScoreboard->Clear();
            g_bezelboard.clear = false;
            goto repaint;
        }

        if (g_bezelboard.repaint)
        {
            scoreboard_score(g_bezelboard.player1_score, S_B_PLAYER1);
            scoreboard_lives(g_bezelboard.player1_lives, S_B_PLAYER1);

	    if (g_bezelboard.altscore)
            {
                scoreboard_score(g_bezelboard.player2_score, S_B_PLAYER2);
                scoreboard_lives(g_bezelboard.player2_lives, S_B_PLAYER2);
            }

            scoreboard_credits(g_bezelboard.credits);
repaint:
            m_pScoreboard->RepaintIfNeeded();
            g_bezelboard.repaint = false;
        }
    }

exit:
    g_pSingeOut->sep_do_blit(m_video_overlay[m_active_video_overlay]);
}

void singe::set_last_error(const char *message)
{
    LOGE << (message ? message : "(null)");
}

// by RDG2010
void singe::set_keyboard_mode(int thisVal)
{
    if (thisVal != KEYBD_NORMAL && thisVal != KEYBD_FULL)
        i_keyboard_mode = KEYBD_NORMAL;
    else
        i_keyboard_mode = thisVal;
}

double singe::get_xratio() { return singe_xratio; }
double singe::get_yratio() { return singe_yratio; }
double singe::get_fvalue() { return singe_fvalue; }

uint8_t singe::get_overlaysize() { return m_overlay_size; }
void singe::set_overlaysize(uint8_t thisVal) { m_overlay_size = thisVal; }

void singe::bezel_clear(bool bEnable) { g_bezelboard.clear = bEnable; }
void singe::bezel_type(uint8_t thisVal) { g_bezelboard.type = thisVal; }
bool singe::bezel_is_enabled() { return m_bezel_scoreboard; }

void singe::bezel_credits(uint8_t thisVal)
{
    g_bezelboard.credits = thisVal;
    g_bezelboard.repaint = true;
}

void singe::player1_lives(uint8_t thisVal)
{
     g_bezelboard.player1_lives = thisVal;
     g_bezelboard.repaint = true;
}

void singe::player1_score(int thisVal)
{
    g_bezelboard.player1_score = thisVal;
    g_bezelboard.repaint = true;
}

void singe::second_score(bool bEnable)
{
    if (!bEnable) g_bezelboard.clear = true;
    g_bezelboard.altscore = bEnable;
    g_bezelboard.repaint = true;
}

void singe::player2_score(int thisVal)
{
    if (g_bezelboard.altscore)
    {
        g_bezelboard.player2_score = thisVal;
        g_bezelboard.repaint = true;
    }
}

void singe::player2_lives(uint8_t thisVal)
{
    if (g_bezelboard.altscore)
    {
        g_bezelboard.player2_lives = thisVal;
        g_bezelboard.repaint = true;
    }
}

void singe::bezel_enable(bool bEnable)
{
    g_game->m_software_scoreboard = m_bezel_scoreboard =
               g_bezelboard.repaint = bEnable;
    video::set_scoreboard_bezel(bEnable);
}

void singe::set_custom_overlay(uint16_t w, uint16_t h)
{
    m_custom_overlay_w = w;
    m_custom_overlay_h = h;
}

bool singe::overlay_unmask()
{
    if (g_game->get_overlay_depth() == GAME_OVERLAY_FULL)
    {
        g_game->set_overlay_upgrade(GAME_OVERLAY_ALPHA, true);
        return true;
    }

    return false;
}

void singe::set_gamepad_rumble(uint8_t s, uint8_t l, uint8_t id)
{
    do_gamepad_rumble(s, l, id);
}

int singe::get_keyboard_mode() { return i_keyboard_mode; }

void singe::block_quit(bool bEnable)
{
    i_keyboard_escape = bEnable ? SDLK_END : SDLK_ESCAPE;
    i_keyboard_quit   = bEnable ? SWITCH_CONSOLE : SWITCH_QUIT;
}

double singe::get_singe_version()
{
    double thisVersion = SINGE_VERSION;
    return thisVersion;
}

string singe::show_version()
{
    int major = static_cast<int>(SINGE_VERSION);
    double sub = SINGE_VERSION - major;

    int scale = static_cast<int>(round(sub * 10000));
    int minor = scale / 100;
    int patch = scale % 100;

    string breakpoints = to_string(major) + "." + to_string(minor)
         + "." + to_string(patch);

    return breakpoints;
}

void singe::enableFullAlpha()
{
    if (m_upgrade_overlay & (1 << 0))
    {
        LOGI << "Enabling a full alpha range in the overlay.";
        m_upgrade_overlay = (m_upgrade_overlay & ~(1 << 0)) | (1 << 1);
        g_game->set_overlay_upgrade(GAME_OVERLAY_ALPHA, true);
    }
}

void singe::ControllerAxisProxy(Uint8 axis, Sint16 value, Uint8 id)
{
    if (m_running) g_pSingeOut->sep_controller_set_axis(axis, value, id);
}

// Have SINGE deal directly with SDL input
// This handles when a key is pressed down
void singe::process_keydown(SDL_Keycode key, int keydefs[][2])
{
    /* Normal Hypseus use has the program look for a set of default keys.
     * These are read from daphne.ini (or if daphne.ini is absent, then set
     * a default configuration). The rest of the keyboard is ignored.
     * This is the default mode that works for most gamees.
     *
     * The alternate mode is to scan for all keys.
     * In this mode daphne.ini settings are ignored.
     * The ESCAPE key is hardwired to quit.
     *
     * i_keyboard_mode stores the scanning mode.
     * It is set by default to KEYBD_NORMAL.
     * A singe script can change this to KEYBD_FULL
     * typing "keyboardSetMode" command in the lua
     * scripting side.
     *
     * RDG2010
     *
     * */

    if (m_running) g_pSingeOut->sep_keyboard_set_state(key, true);

    if (i_keyboard_mode == KEYBD_NORMAL) // Using normal keyboard mappings
    { // traverse the keydef array for mapped keys.
        for (Uint8 move = 0; move < SWITCH_COUNT; move++)
        {
            if (((int)key == keydefs[move][0]) || ((int)key == keydefs[move][1]))
            {
                if (move != SWITCH_PAUSE) input_enable(move, NOMOUSE);
            }
        }

    }
    else // Using full keyboard access....
    {

        if (key >= SDLK_A && key <= SDLK_Z) input_enable(key, NOMOUSE);
        // check to see if key is a number on the top row of the keyboard (not keypad)
        else if (key >= SDLK_MINUS && key <= SDLK_9)
            input_enable(key, NOMOUSE);
        // numeric keypad keys
        else if (key >= SDLK_KP_0 && key <= SDLK_KP_EQUALS)
            input_enable(key, NOMOUSE);
        // arrow keys and insert, delete, home, end, pgup, pgdown
        else if (key >= SDLK_INSERT && key <= SDLK_UP)
            input_enable(key, NOMOUSE);
        // function keys
        else if (key >= SDLK_F1 && key <= SDLK_F15)
            input_enable(key, NOMOUSE);
        // Key state modifier keys (left and right ctrls, alts)
        else if (key >= SDLK_LCTRL && key <= SDLK_MODE)
            input_enable(key, NOMOUSE);
        else
        {
            /*
            * SDLK_BACKSPACE, SDLK_TAB, SDLK_RETURN, SDLK_PAUSE,
            * SDLK_SPACE, SDLK_QUOTE, SDLK_COMMA, SDLK_SEMICOLON,
            * SDLK_EQUALS, SDLK_LEFTBRACKET, SDLK_RIGHTBRACKET,
            * SDLK_BACKSLASH, SDLK_SLASH, SDLK_DELETE, SDLK_PERIOD };
            */

            for (int k = 0; k < KEYBD_ARRAY_SIZE; k++)
            {
                if ((int)key == i_full_keybd_defs[k])
                {
                    input_enable(key, NOMOUSE);
                    break;
                } // end if

            } // end for

        } // endif

    } // endif

    if (alt_commands)
    {
        input_toolbox(key, alt_lastkey, false);
        alt_lastkey = key;
    }
    // end ALT-COMMAND checks

    // check for ALT-COMMANDS but not this pass
    if ((key == SDLK_LALT) || (key == SDLK_RALT))
    {
        alt_commands = true;
    }
}

// this is called when the user releases a key
void singe::process_keyup(SDL_Keycode key, int keydefs[][2])
{
    /* Process_keyup is handled differently in SINGE.
     *
     * Array key_defs has the key mappings set in daphne.ini (or defaults).
     *
     * RDG2010
     *
     * */

    if (m_running) g_pSingeOut->sep_keyboard_set_state(key, false);

    if (i_keyboard_mode == KEYBD_NORMAL) // Using normal keyboard mappings
    { // traverse the keydef array for mapped keys.

        // Handle pause and quit keypresses first.
        if ((int)key == keydefs[SWITCH_PAUSE][0] || (int)key == keydefs[SWITCH_PAUSE][1])
        {
            toggle_game_pause();
            input_disable(SWITCH_PAUSE, NOMOUSE);

        }
        else if ((int)key == keydefs[i_keyboard_quit][0] ||
                       (int)key == keydefs[i_keyboard_quit][1])
        {

            if (m_running) set_quitflag();

        }
        else if ((int)key == keydefs[SWITCH_SCREENSHOT][0])
	{
            LOGI << "Screenshot requested!";
            video::set_queue_screenshot(true);

        }
        else
        {
            for (Uint8 move = 0; move < SWITCH_COUNT; move++)
            {
                if (((int)key == keydefs[move][0]) || ((int)key == keydefs[move][1]))
                {
                    if (move != SWITCH_PAUSE) input_disable(move, NOMOUSE);
                }

            } // end for

        } // endif

    } else { // Using full keyboard access....

        // Hardwire ESCAPE (or END) key to quit
        if ((int)key == i_keyboard_escape)
        {
            if (m_running) set_quitflag();
        }
        // letter keys
        else if (key >= SDLK_A && key <= SDLK_Z)
            input_disable(key, NOMOUSE);
        // check to see if key is a number on the top row of the keyboard
        // (not keypad)
        else if (key >= SDLK_MINUS && key <= SDLK_9)
            input_disable(key, NOMOUSE);
        // numeric keypad keys
        else if (key >= SDLK_KP_0 && key <= SDLK_KP_EQUALS)
            input_disable(key, NOMOUSE);
        // arrow keys and insert, delete, home, end, pgup, pgdown
        else if (key >= SDLK_INSERT && key <= SDLK_UP)
            input_disable(key, NOMOUSE);
        // function keys
        else if (key >= SDLK_F1 && key <= SDLK_F15)
            input_disable(key, NOMOUSE);
        // Key state modifier keys (left and right ctrls, alts)
        else if (key >= SDLK_LCTRL && key <= SDLK_MODE)
            input_disable(key, NOMOUSE);
        else {
            /*
            * SDLK_BACKSPACE, SDLK_TAB, SDLK_RETURN, SDLK_PAUSE,
            * SDLK_SPACE, SDLK_QUOTE, SDLK_COMMA, SDLK_SEMICOLON,
            * SDLK_EQUALS, SDLK_LEFTBRACKET, SDLK_RIGHTBRACKET,
            * SDLK_BACKSLASH, SDLK_SLASH, SDLK_DELETE, SDLK_PERIOD };
            */

            for (int k = 0; k < KEYBD_ARRAY_SIZE; k++)
            {
                if ((int)key == i_full_keybd_defs[k])
                {
                    input_disable(key, NOMOUSE);
                    break;
                } // end if

            } // end for

        } // endif
    }

    // if they are releasing an ALT key
    if ((key == SDLK_LALT) || (key == SDLK_RALT))
    {
        alt_commands = false;
    }

    if (alt_commands) alt_lastkey = SDLK_UNKNOWN;
}
