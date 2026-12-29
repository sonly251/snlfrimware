// Платформенный слой Doom для SNL Gaming: видео, ввод, время, запуск.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "doomtype.h"
#include "doomkeys.h"
#include "d_event.h"
#include "d_loop.h"
#include "d_main.h"
#include "i_system.h"
#include "i_video.h"
#include "info.h"
#include "m_argv.h"
#include "m_controls.h"
#include "r_local.h"
#include "tables.h"
#include "z_zone.h"
#include "snl_port.h"

// ---------------------------------------------------------------- буферы, вынесенные в PSRAM
extern visplane_t *visplanes;
extern short *openings;
extern void *snl_ticdata;
extern void *snl_captured_stats;
extern int messageToPrint;
extern boolean messageNeedsInput;
extern boolean menuactive;
extern int joybspeed;
void D_DoomMain(void);
void doomgeneric_Tick(void);

// ---------------------------------------------------------------- видео
byte *I_VideoBuffer = NULL;
boolean screensaver_mode = false;
boolean screenvisible = true;
int usegamma = 0;
int usemouse = 0;
float mouse_acceleration = 2.0f;
int mouse_threshold = 10;
int vanilla_keyboard_mapping = 1;
int screen_width = SCREENWIDTH, screen_height = SCREENHEIGHT, screen_bpp = 8;
int fullscreen = 0, aspect_ratio_correct = 1, show_diskicon = 0, diskicon_readbytes = 0;
char *video_driver = "";

static __typeof__(uint16_t[256]) *snl_pal565;
#define pal565 (*snl_pal565)
static __typeof__(byte[768]) *snl_palRaw;
#define palRaw (*snl_palRaw)

void I_SetPalette(byte *palette)
{
    int i;
    memcpy(palRaw, palette, sizeof(palRaw));
    for (i = 0; i < 256; i++)
    {
        unsigned r = gammatable[usegamma][palette[i * 3]];
        unsigned g = gammatable[usegamma][palette[i * 3 + 1]];
        unsigned b = gammatable[usegamma][palette[i * 3 + 2]];
        uint16_t c = (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
        pal565[i] = (uint16_t)((c << 8) | (c >> 8));
    }
}

int I_GetPaletteIndex(int r, int g, int b)
{
    int i, best = 0, bestd = 0x7fffffff;
    for (i = 0; i < 256; i++)
    {
        int dr = r - palRaw[i * 3], dg = g - palRaw[i * 3 + 1], db = b - palRaw[i * 3 + 2];
        int d = dr * dr + dg * dg + db * db;
        if (d < bestd) { bestd = d; best = i; }
    }
    return best;
}

void I_InitGraphics(void)
{
    I_VideoBuffer = (byte *)Z_Malloc(SCREENWIDTH * SCREENHEIGHT, PU_STATIC, NULL);
    memset(I_VideoBuffer, 0, SCREENWIDTH * SCREENHEIGHT);
}
void I_ShutdownGraphics(void) {}
void I_StartFrame(void) {}
void I_UpdateNoBlit(void) {}
void I_FinishUpdate(void) { snl_present(I_VideoBuffer, pal565); }
void I_ReadScreen(byte *scr) { memcpy(scr, I_VideoBuffer, SCREENWIDTH * SCREENHEIGHT); }
void I_BeginRead(void) {}
void I_EndRead(void) {}
void I_SetWindowTitle(char *title) { (void)title; }
void I_GraphicsCheckCommandLine(void) {}
void I_CheckIsScreensaver(void) {}
void I_SetGrabMouseCallback(grabmouse_callback_t func) { (void)func; }
void I_EnableLoadingDisk(void) {}
void I_DisplayFPSDots(boolean dots_on) { (void)dots_on; }
void I_BindVideoVariables(void) {}
void I_InitWindowTitle(void) {}
void I_InitWindowIcon(void) {}

// ---------------------------------------------------------------- ввод
void I_InitInput(void) {}

int snl_ui_mode(void)
{
    if (messageToPrint) return messageNeedsInput ? SNL_UI_QUESTION : SNL_UI_MESSAGE;
    return menuactive ? SNL_UI_MENU : SNL_UI_GAME;
}

static int actionKey(int a)
{
    switch (a)
    {
    case SNL_A_UP:       return key_up;
    case SNL_A_DOWN:     return key_down;
    case SNL_A_LEFT:     return key_left;
    case SNL_A_RIGHT:    return key_right;
    case SNL_A_FIRE:     return key_fire;
    case SNL_A_USE:      return key_use;
    case SNL_A_MENU:     return key_menu_activate;
    case SNL_A_STRAFE_L: return key_strafeleft;
    case SNL_A_STRAFE_R: return key_straferight;
    case SNL_A_WEAPON:   return key_nextweapon;
    case SNL_A_MAP:      return key_map_toggle;
    case SNL_A_ENTER:    return key_menu_forward;
    case SNL_A_BACK:     return key_menu_back;
    case SNL_A_YES:      return key_menu_confirm;
    case SNL_A_NO:       return key_menu_abort;
    }
    return 0;
}

void I_GetEvent(void)
{
    int pressed, action;
    while (snl_poll_action(&pressed, &action))
    {
        event_t ev;
        if (action == SNL_A_EXIT) I_Quit();
        memset(&ev, 0, sizeof(ev));
        ev.type = pressed ? ev_keydown : ev_keyup;
        ev.data1 = actionKey(action);
        ev.data2 = ev.data1;
        if (ev.data1) D_PostEvent(&ev);
    }
}

void I_StartTic(void) { I_GetEvent(); }

// ---------------------------------------------------------------- время
void DG_SleepMs(uint32_t ms) { snl_sleep_ms(ms); }
uint32_t DG_GetTicksMs(void) { return snl_ticks_ms(); }

// ---------------------------------------------------------------- запуск
void snl_alloc_am_map(void);
void snl_alloc_d_event(void);
void snl_alloc_d_items(void);
void snl_alloc_d_iwad(void);
void snl_alloc_d_main(void);
void snl_alloc_f_finale(void);
void snl_alloc_g_game(void);
void snl_alloc_hu_stuff(void);
void snl_alloc_p_ceilng(void);
void snl_alloc_p_enemy(void);
void snl_alloc_p_maputl(void);
void snl_alloc_p_mobj(void);
void snl_alloc_p_plats(void);
void snl_alloc_p_spec(void);
void snl_alloc_p_switch(void);
void snl_alloc_r_bsp(void);
void snl_alloc_r_draw(void);
void snl_alloc_r_main(void);
void snl_alloc_r_plane(void);
void snl_alloc_r_things(void);
void snl_alloc_snl_port(void);
void snl_alloc_sounds(void);
void snl_alloc_st_stuff(void);

void snl_doom_main(int argc, char **argv)
{
    myargc = argc;
    myargv = argv;

    visplanes    = snl_ps_alloc(MAXVISPLANES * sizeof(visplane_t));
    openings     = snl_ps_alloc(SCREENWIDTH * 64 * sizeof(short));
    drawsegs     = snl_ps_alloc(MAXDRAWSEGS * sizeof(drawseg_t));
    vissprites   = snl_ps_alloc(MAXVISSPRITES * sizeof(vissprite_t));
    viewangletox = snl_ps_alloc(FINEANGLES / 2 * sizeof(int));
    zlight       = snl_ps_alloc(LIGHTLEVELS * sizeof(*zlight));
    snl_ticdata  = snl_ps_alloc(BACKUPTICS * sizeof(ticcmd_set_t));
    snl_captured_stats = snl_ps_alloc(32 * 1024);
    states       = snl_ps_alloc(NUMSTATES * sizeof(state_t));
    mobjinfo     = snl_ps_alloc(NUMMOBJTYPES * sizeof(mobjinfo_t));
    memcpy(states, snl_states_rom, NUMSTATES * sizeof(state_t));
    memcpy(mobjinfo, snl_mobjinfo_rom, NUMMOBJTYPES * sizeof(mobjinfo_t));

    snl_alloc_am_map();
    snl_alloc_d_event();
    snl_alloc_d_items();
    snl_alloc_d_iwad();
    snl_alloc_d_main();
    snl_alloc_f_finale();
    snl_alloc_g_game();
    snl_alloc_hu_stuff();
    snl_alloc_p_ceilng();
    snl_alloc_p_enemy();
    snl_alloc_p_maputl();
    snl_alloc_p_mobj();
    snl_alloc_p_plats();
    snl_alloc_p_spec();
    snl_alloc_p_switch();
    snl_alloc_r_bsp();
    snl_alloc_r_draw();
    snl_alloc_r_main();
    snl_alloc_r_plane();
    snl_alloc_r_things();
    snl_alloc_snl_port();
    snl_alloc_sounds();
    snl_alloc_st_stuff();

    D_DoomMain();

    // после чтения настроек: всегда бег и кнопка «следующее оружие»
    joybspeed = 29;
    key_nextweapon = ']';

    for (;;) doomgeneric_Tick();
}

#include <string.h>
#include "snl_port.h"
void snl_alloc_snl_port(void)
{
    snl_pal565 = snl_ps_alloc(sizeof(*snl_pal565));
    snl_palRaw = snl_ps_alloc(sizeof(*snl_palRaw));
}
