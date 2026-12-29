// Звуковые эффекты Doom из WAD (лампы ds*). Микшер находится в doom_sd.h. Музыка пока не играется.
#include <stdio.h>
#include <string.h>

#include "doomtype.h"
#include "i_sound.h"
#include "m_misc.h"
#include "w_wad.h"
#include "z_zone.h"
#include "snl_port.h"

int use_libsamplerate = 0;
float libsamplerate_scale = 0.65f;

typedef struct { uint8_t *pcm; uint32_t len, rate; } snlSfx;
static boolean sfxPrefix;
static snlSfx sfxMissing;

static boolean SndInit(boolean use_sfx_prefix) { sfxPrefix = use_sfx_prefix; return true; }
static void SndShutdown(void) {}

static int SndLumpNum(sfxinfo_t *sfx)
{
    char name[16];
    if (sfx->link) sfx = sfx->link;
    M_snprintf(name, sizeof(name), sfxPrefix ? "ds%s" : "%s", sfx->name);
    return W_CheckNumForName(name);
}

static snlSfx *SndLoad(sfxinfo_t *sfx)
{
    int lump, size;
    uint32_t len, rate;
    byte *d;
    snlSfx *s;

    if (sfx->driver_data) return (snlSfx *)sfx->driver_data;
    lump = sfx->lumpnum;
    if (lump < 0) return &sfxMissing;
    size = W_LumpLength(lump);
    d = W_CacheLumpNum(lump, PU_STATIC);
    s = NULL;
    if (size > 40 && d[0] == 3 && d[1] == 0)
    {
        rate = d[2] | (d[3] << 8);
        len = d[4] | (d[5] << 8) | ((uint32_t)d[6] << 16) | ((uint32_t)d[7] << 24);
        if (len > 32 && len <= (uint32_t)size - 8)
        {
            len -= 32;                      // по 16 байт заполнения в начале и конце
            s = snl_ps_alloc(sizeof(*s) + len);
            s->pcm = (uint8_t *)(s + 1);
            s->len = len;
            s->rate = rate;
            memcpy(s->pcm, d + 8 + 16, len);
        }
    }
    W_ReleaseLumpNum(lump);
    if (!s) s = &sfxMissing;
    sfx->driver_data = s;
    return s;
}

static void SndUpdate(void) {}
static void SndParams(int ch, int vol, int sep) { snl_snd_params(ch, vol, sep); }
static int SndStart(sfxinfo_t *sfx, int ch, int vol, int sep)
{
    snlSfx *s = SndLoad(sfx);
    if (!s->pcm) return -1;
    snl_snd_start(ch, s->pcm, s->len, s->rate, vol, sep);
    return ch;
}
static void SndStop(int ch) { snl_snd_stop(ch); }
static boolean SndPlaying(int ch) { return snl_snd_playing(ch) != 0; }
static void SndPrecache(sfxinfo_t *sounds, int n) { (void)sounds; (void)n; }

static snddevice_t sndDevices[] = { SNDDEVICE_SB, SNDDEVICE_PAS, SNDDEVICE_GUS, SNDDEVICE_WAVEBLASTER,
                                    SNDDEVICE_SOUNDCANVAS, SNDDEVICE_AWE32 };

sound_module_t DG_sound_module = {
    sndDevices, sizeof(sndDevices) / sizeof(sndDevices[0]),
    SndInit, SndShutdown, SndLumpNum, SndUpdate, SndParams, SndStart, SndStop, SndPlaying, SndPrecache
};

static boolean MusInit(void) { return true; }
static void MusNop(void) {}
static void MusVolume(int v) { (void)v; }
static void *MusRegister(void *data, int len) { (void)data; (void)len; return NULL; }
static void MusHandle(void *h) { (void)h; }
static void MusPlay(void *h, boolean loop) { (void)h; (void)loop; }
static boolean MusPlaying(void) { return false; }

music_module_t DG_music_module = {
    sndDevices, sizeof(sndDevices) / sizeof(sndDevices[0]),
    MusInit, MusNop, MusVolume, MusNop, MusNop, MusRegister, MusHandle, MusPlay, MusNop, MusPlaying, NULL
};
