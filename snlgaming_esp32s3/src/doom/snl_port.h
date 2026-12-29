// Граница между движком Doom (C) и прошивкой (C++, doom_sd.h).
#ifndef SNL_PORT_H
#define SNL_PORT_H
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif

// действия кнопок; в клавиши Doom их переводит snl_port.c
enum { SNL_A_UP, SNL_A_DOWN, SNL_A_LEFT, SNL_A_RIGHT, SNL_A_FIRE, SNL_A_USE,
       SNL_A_MENU, SNL_A_STRAFE_L, SNL_A_STRAFE_R, SNL_A_WEAPON, SNL_A_MAP,
       SNL_A_ENTER, SNL_A_BACK, SNL_A_YES, SNL_A_NO, SNL_A_EXIT };
// что сейчас на экране
enum { SNL_UI_GAME, SNL_UI_MENU, SNL_UI_QUESTION, SNL_UI_MESSAGE };

// движок -> прошивка
void        snl_doom_main(int argc, char **argv);   // не возвращается
int         snl_ui_mode(void);

// прошивка -> движку
void       *snl_ps_alloc(size_t n);                 // PSRAM, заполнена нулями
uint32_t    snl_ticks_ms(void);
void        snl_sleep_ms(uint32_t ms);
void        snl_present(const uint8_t *screen320x200, const uint16_t *pal565be);
int         snl_poll_action(int *pressed, int *action);
void        snl_fatal(const char *msg);             // не возвращается
void        snl_exit(void);                         // пауза; возвращается при следующем запуске
int         snl_wad_suspend(void);                  // закрыть doom.wad на время паузы
int         snl_wad_resume(void);                   // открыть снова; 0 - не вышло
void        snl_snd_start(int ch, const uint8_t *pcm8, uint32_t len, uint32_t rate, int vol, int sep);
void        snl_snd_params(int ch, int vol, int sep);
void        snl_snd_stop(int ch);
int         snl_snd_playing(int ch);

#ifdef __cplusplus
}
#endif
#endif
