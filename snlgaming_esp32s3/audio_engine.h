#ifndef _snl_audio_engine_h
#define _snl_audio_engine_h
// ============================================================================
//  audio_engine.h — весь звук прошивки идёт через MAX98357A по I2S (ESP-IDF I2S STD driver).
//
//  Одна аудио-задача (ядро 0) смешивает:
//    1) музыку: PCM из кольцевого буфера в PSRAM, который наполняет MP3-декодер (mp3_player.h);
//    2) звуковые эффекты: прямоугольный генератор — замена tone()/noTone() из прежней прошивки
//       (игры, Doom, CHIP-8, Pac-Man, Sound Pad, мелодия загрузки).
//  Когда звука нет, усилитель выключается пином SD (GPIO42), I2S-тактирование остаётся.
//
//  Требуется arduino-esp32 3.x (ESP-IDF 5.x): драйвер driver/i2s_std.h.
// ============================================================================

#include <Arduino.h>
#include "hardware_config.h"
#include "driver/i2s_std.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include <esp_heap_caps.h>

#define AUDIO_VOL_MAX   50        // одна общая громкость 0..50
#define AUDIO_RING_FRAMES 16384   // кольцо PCM: 16384 стерео-кадров = 64 КБ (в PSRAM)

enum AudioMusicState : uint8_t { AM_STOPPED = 0, AM_PLAYING = 1, AM_PAUSED = 2 };

// Декодер подключается через эту функцию. Она вызывается из аудио-задачи, когда в кольце мало данных.
// Возвращает false, когда файл дочитан и декодер больше ничего не добавит.
typedef bool (*AudioPumpFn)(void);

static i2s_chan_handle_t audioTx = nullptr;
static TaskHandle_t      audioTaskH = nullptr;
static SemaphoreHandle_t audioMusicMtx = nullptr;

static int16_t* audioRing = nullptr;
static volatile uint32_t audioRingRd = 0, audioRingWr = 0;      // индексы в кадрах (монотонные счётчики)
static AudioPumpFn audioPump = nullptr;

static volatile AudioMusicState audioMState = AM_STOPPED;
static volatile bool     audioMEof = false;         // декодер сообщил «данных больше не будет»
static volatile bool     audioMFinished = false;    // трек доигран до конца (сбрасывает mp3Service)
static volatile bool     audioSoloClip = false;     // играет одиночный клип (мяуканье питомца), а не трек плеера: автопереход выключен
static volatile uint32_t audioRate = AUDIO_SAMPLE_RATE;
static volatile uint32_t audioRatePending = 0;
static volatile uint32_t audioFramesPlayed = 0;     // сколько кадров музыки уже ушло в усилитель

static volatile uint8_t  audioMusicVol = 18;        // 0..30
static volatile uint8_t  audioSfxVol   = 20;        // 0..30

static volatile uint16_t audioBands[8];             // огибающая последнего блока (для анимации эквалайзера)
static volatile uint16_t audioPeak = 0;

// ---- генератор эффектов ----
static volatile uint32_t sfxFreq = 0;
static volatile uint32_t sfxEndMs = 0;              // 0 = бесконечно
static volatile bool     sfxOn = false;
static volatile uint32_t sfxSwLo = 0, sfxSwHi = 0, sfxSwMs = 0;   // сирена: период 0 — выключена
static uint32_t          sfxPhase = 0;

static bool audioAmpOn = false;
static bool audioReady = false;

static inline uint32_t audioGainQ15(uint8_t v) {    // квадратичная кривая: на малых значениях тише, на больших ближе к 1.0
  if (v > AUDIO_VOL_MAX) v = AUDIO_VOL_MAX;
  return ((uint32_t)v * v * 32768UL) / ((uint32_t)AUDIO_VOL_MAX * AUDIO_VOL_MAX);
}

static inline void audioAmp(bool on) {
  if (on == audioAmpOn) return;
  digitalWrite(PIN_AMP_SD, on ? HIGH : LOW);
  audioAmpOn = on;
}

// ---- PCM-кольцо ----
static inline uint32_t audioRingFill() { return audioRingWr - audioRingRd; }
static inline uint32_t audioRingFree() { return AUDIO_RING_FRAMES - (audioRingWr - audioRingRd); }

// Добавляет в кольцо interleaved-PCM. channels = 1 (моно дублируется) или 2. count — число ОТСЧЁТОВ (не кадров).
// Вызывается декодером из аудио-задачи. Возвращает число принятых кадров.
static size_t audioPcmPush(const int16_t* pcm, size_t count, int channels) {
  if (!audioRing || !pcm || channels < 1) return 0;
  size_t frames = count / (size_t)channels;
  size_t freeF = audioRingFree();
  if (frames > freeF) frames = freeF;
  uint32_t wr = audioRingWr;
  for (size_t i = 0; i < frames; i++) {
    int16_t l = pcm[i * channels];
    int16_t r = (channels >= 2) ? pcm[i * channels + 1] : l;
    uint32_t idx = (wr++ % AUDIO_RING_FRAMES) * 2;
    audioRing[idx] = l;
    audioRing[idx + 1] = r;
  }
  __sync_synchronize();                 // данные должны быть в памяти до публикации индекса (писать может и loop-задача)
  audioRingWr = wr;
  return frames;
}

static void audioRingFlush() { audioRingRd = audioRingWr = 0; }

// Смена частоты дискретизации (применится в аудио-задаче перед следующим блоком)
static void audioSetRate(uint32_t hz) {
  if (hz < 8000 || hz > 48000) hz = AUDIO_SAMPLE_RATE;
  audioRatePending = (hz != audioRate) ? hz : 0;     // возврат к текущей частоте отменяет ещё не применённую смену
}

static void audioApplyRate(uint32_t hz) {
  i2s_std_clk_config_t clk = I2S_STD_CLK_DEFAULT_CONFIG(hz);
  i2s_channel_disable(audioTx);
  i2s_channel_reconfig_std_clock(audioTx, &clk);
  i2s_channel_enable(audioTx);
  audioRate = hz;
}

// ---- Аудио-задача ----
// ---- звуковые фрагменты (PCM 16 бит моно в памяти): 3 голоса поверх музыки ----
#define SFX_VOICES 3
struct SfxVoice { const int16_t* d; uint32_t n, rate, pos, frac, endMs; bool loop; };
static SfxVoice sfxV[SFX_VOICES];
static portMUX_TYPE sfxMux = portMUX_INITIALIZER_UNLOCKED;

// loop = true: играет по кругу, пока вызовы повторяются (смолкает через 150 мс после последнего)
static void sfxClipPlay(int v, const int16_t* d, uint32_t n, uint32_t rate, bool loop) {
  portENTER_CRITICAL(&sfxMux);
  SfxVoice& s = sfxV[v];
  if (!(loop && s.d == d && s.loop)) { s.d = d; s.n = n; s.rate = rate; s.pos = 0; s.frac = 0; s.loop = loop; }
  s.endMs = millis() + 150;
  portEXIT_CRITICAL(&sfxMux);
}
static bool sfxClipsActive() { return sfxV[0].d || sfxV[1].d || sfxV[2].d; }

static void sfxClipsMix(int16_t* blk, uint32_t gain) {
  const uint32_t out = audioRate ? audioRate : AUDIO_SAMPLE_RATE;
  portENTER_CRITICAL(&sfxMux);
  for (int v = 0; v < SFX_VOICES; v++) {
    SfxVoice& s = sfxV[v];
    if (!s.d) continue;
    if (s.loop && (int32_t)(millis() - s.endMs) >= 0) { s.d = nullptr; continue; }
    const uint32_t step = (uint32_t)(((uint64_t)s.rate << 16) / out);      // пересчёт частоты, 16.16
    for (uint32_t i = 0; i < AUDIO_BLOCK_FRAMES; i++) {
      if (s.pos >= s.n) { if (!s.loop) { s.d = nullptr; break; } s.pos %= s.n; }
      const int32_t x = ((int32_t)s.d[s.pos] * (int32_t)gain) >> 16;
      for (int c = 0; c < 2; c++) {
        int32_t m = blk[i * 2 + c] + x;
        blk[i * 2 + c] = (int16_t)(m > 32767 ? 32767 : m < -32768 ? -32768 : m);
      }
      s.frac += step; s.pos += s.frac >> 16; s.frac &= 0xFFFF;
    }
  }
  portEXIT_CRITICAL(&sfxMux);
}

static void (*volatile audioExtraMix)(int16_t*, uint32_t) = nullptr;   // свой микшер (Doom)

static void audioTask(void*) {
  static int16_t blk[AUDIO_BLOCK_FRAMES * 2];
  uint32_t idleSince = millis();

  for (;;) {
    if (audioRatePending) {
      uint32_t r = audioRatePending; audioRatePending = 0;
      audioApplyRate(r);
    }

    bool sfxActive = sfxOn && sfxFreq > 0;
    if (sfxActive && sfxEndMs && (int32_t)(millis() - sfxEndMs) >= 0) { sfxOn = false; sfxActive = false; }
    bool musicActive = (audioMState == AM_PLAYING);

    if (!sfxActive && !musicActive && !sfxClipsActive() && !audioExtraMix) {
      if (audioAmpOn && millis() - idleSince > 400) audioAmp(false);
      { TickType_t d = pdMS_TO_TICKS(4); vTaskDelay(d ? d : 1); }   // при низкой частоте тиков 4 мс = 0 -> не спим
      continue;
    }
    idleSince = millis();
    audioAmp(true);

    // ---- музыка (под мьютексом: loop-задача меняет файл/декодер/кольцо только держа его) ----
    bool gotMusic = false;
    uint32_t gainM = audioGainQ15(audioMusicVol);
    uint32_t gainS = audioGainQ15(audioSfxVol);
    int32_t sfxAmp = (int32_t)((9000UL * gainS) >> 15);
    const uint32_t swMs = sfxSwMs;   // копия: другое ядро может обнулить период между проверкой и делением
    if (sfxActive && swMs) sfxFreq = sfxSwLo + (sfxSwHi - sfxSwLo) * (millis() % swMs) / swMs;   // плавный свип в аудиозадаче
    uint32_t inc = (uint32_t)(((uint64_t)sfxFreq << 32) / (audioRate ? audioRate : AUDIO_SAMPLE_RATE));

    uint32_t bandAcc[8] = {0}; uint32_t peak = 0;

    if (musicActive && xSemaphoreTake(audioMusicMtx, 0) == pdTRUE) {
      if (audioMState == AM_PLAYING) {
        if (!audioMEof && audioPump) {
          // Подкачиваем, пока кольцо заполнено меньше чем наполовину. Один вызов декодера добавляет не более
          // ~6000 кадров (срез 256 байт самого низкого битрейта), поэтому переполнения кольца быть не может.
          for (int k = 0; k < 8 && audioRingFill() < AUDIO_RING_FRAMES / 2; k++) {
            if (!audioPump()) { audioMEof = true; break; }
          }
        }
        uint32_t fill = audioRingFill();
        if (fill == 0 && audioMEof) {          // всё доиграно
          audioMState = AM_STOPPED;
          audioMFinished = true;
        } else {
          gotMusic = fill > 0;
          uint32_t n = fill < AUDIO_BLOCK_FRAMES ? fill : AUDIO_BLOCK_FRAMES;
          uint32_t rd = audioRingRd;
          for (uint32_t i = 0; i < AUDIO_BLOCK_FRAMES; i++) {
            int32_t l = 0, r = 0;
            uint32_t rawAbs = 0;
            if (i < n) {
              uint32_t idx = (rd++ % AUDIO_RING_FRAMES) * 2;
              int32_t l0 = audioRing[idx], r0 = audioRing[idx + 1];
              l = (l0 * (int32_t)gainM) >> 15;
              r = (r0 * (int32_t)gainM) >> 15;
              rawAbs = (uint32_t)(((l0 < 0 ? -l0 : l0) + (r0 < 0 ? -r0 : r0)) >> 1);   // уровень до регулятора громкости
            }
            blk[i * 2] = (int16_t)l; blk[i * 2 + 1] = (int16_t)r;
            uint32_t a = rawAbs;
            bandAcc[i >> 5] += a;
            if (a > peak) peak = a;
          }
          audioRingRd = rd;
          audioFramesPlayed += n;
        }
      }
      xSemaphoreGive(audioMusicMtx);
    }
    if (!gotMusic) memset(blk, 0, sizeof(blk));
    if (gotMusic) {
      for (int b = 0; b < 8; b++) audioBands[b] = (uint16_t)(bandAcc[b] >> 5);
      audioPeak = (uint16_t)peak;
    } else {
      for (int b = 0; b < 8; b++) audioBands[b] = 0;
      audioPeak = 0;
    }

    // ---- эффекты поверх музыки ----
    if (sfxActive) {
      uint32_t ph = sfxPhase;
      for (uint32_t i = 0; i < AUDIO_BLOCK_FRAMES; i++) {
        int32_t s = (ph & 0x80000000UL) ? sfxAmp : -sfxAmp;
        ph += inc;
        int32_t l = blk[i * 2] + s, r = blk[i * 2 + 1] + s;
        if (l > 32767) l = 32767; else if (l < -32768) l = -32768;
        if (r > 32767) r = 32767; else if (r < -32768) r = -32768;
        blk[i * 2] = (int16_t)l; blk[i * 2 + 1] = (int16_t)r;
      }
      sfxPhase = ph;
    } else {
      sfxPhase = 0;
    }

    sfxClipsMix(blk, gainS);
    if (audioExtraMix) audioExtraMix(blk, gainS);

    size_t written = 0;
    i2s_channel_write(audioTx, blk, sizeof(blk), &written, pdMS_TO_TICKS(200));
  }
}

// ---- Инициализация ----
static uint32_t audioTaskStack = AUDIO_TASK_STACK;   // Doom уменьшает: MP3 там не декодируется

static bool audioBegin() {
  if (audioReady) return true;
  pinMode(PIN_AMP_SD, OUTPUT);
  digitalWrite(PIN_AMP_SD, LOW);
  audioAmpOn = false;

  audioRing = (int16_t*)heap_caps_malloc((size_t)AUDIO_RING_FRAMES * 2 * sizeof(int16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!audioRing) audioRing = (int16_t*)malloc((size_t)AUDIO_RING_FRAMES * 2 * sizeof(int16_t));
  if (!audioRing) return false;

  audioMusicMtx = xSemaphoreCreateMutex();
  if (!audioMusicMtx) return false;

  i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(AUDIO_I2S_PORT, I2S_ROLE_MASTER);
  chan.dma_desc_num = 6;
  chan.dma_frame_num = AUDIO_BLOCK_FRAMES;
  chan.auto_clear = true;                       // при пустых буферах на выход идёт тишина, а не повтор
  if (i2s_new_channel(&chan, &audioTx, NULL) != ESP_OK) return false;

  i2s_std_clk_config_t clk = I2S_STD_CLK_DEFAULT_CONFIG(AUDIO_SAMPLE_RATE);
  i2s_std_slot_config_t slot = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  i2s_std_config_t cfg = {};
  cfg.clk_cfg = clk;
  cfg.slot_cfg = slot;
  cfg.gpio_cfg.mclk = I2S_GPIO_UNUSED;
  cfg.gpio_cfg.bclk = (gpio_num_t)PIN_I2S_BCLK;
  cfg.gpio_cfg.ws   = (gpio_num_t)PIN_I2S_LRC;
  cfg.gpio_cfg.dout = (gpio_num_t)PIN_I2S_DIN;
  cfg.gpio_cfg.din  = I2S_GPIO_UNUSED;
  cfg.gpio_cfg.invert_flags.mclk_inv = false;
  cfg.gpio_cfg.invert_flags.bclk_inv = false;
  cfg.gpio_cfg.invert_flags.ws_inv   = false;
  if (i2s_channel_init_std_mode(audioTx, &cfg) != ESP_OK) return false;
  if (i2s_channel_enable(audioTx) != ESP_OK) return false;
  audioRate = AUDIO_SAMPLE_RATE;

  xTaskCreatePinnedToCore(audioTask, "audio", audioTaskStack, NULL, AUDIO_TASK_PRIO, &audioTaskH, AUDIO_TASK_CORE);
  audioReady = (audioTaskH != nullptr);
  return audioReady;
}

// ---- Управление громкостью ----
static void audioSetMusicVolume(int v) { if (v < 0) v = 0; if (v > AUDIO_VOL_MAX) v = AUDIO_VOL_MAX; audioMusicVol = audioSfxVol = (uint8_t)v; }
static int  audioGetMusicVolume() { return audioMusicVol; }
static void audioSetSfxVolume(int v)   { audioSetMusicVolume(v); }
static int  audioGetSfxVolume() { return audioSfxVol; }

// ---- Эффекты: замена tone()/noTone() ----
// sfxTone(f)      — звучит до sfxNoTone();   sfxTone(f, ms) — звучит ms миллисекунд и сам замолкает.
static void sfxTone(uint32_t freq, uint32_t ms = 0) {
  sfxSwMs = 0;
  if (freq == 0) { sfxOn = false; return; }
  sfxFreq = freq;
  sfxEndMs = ms ? (uint32_t)(millis() + ms) : 0;
  sfxOn = true;
}
static void sfxNoTone() { sfxOn = false; }

// ---- Управление музыкой (вызывается из mp3_player.h) ----
static void audioMusicSetPump(AudioPumpFn fn) { audioPump = fn; }
static AudioMusicState audioMusicState() { return audioSoloClip ? AM_STOPPED : audioMState; }   // во время клипа (мяу) значка музыки нет

// Захват/освобождение мьютекса на время смены файла/декодера/кольца
static bool audioMusicLock(uint32_t ms = 300) { return audioMusicMtx && xSemaphoreTake(audioMusicMtx, pdMS_TO_TICKS(ms)) == pdTRUE; }
static void audioMusicUnlock() { if (audioMusicMtx) xSemaphoreGive(audioMusicMtx); }

static void audioMusicBegin() {       // вызывать под мьютексом, после того как декодер/файл готовы
  audioSoloClip = false;
  audioRingFlush();
  audioMEof = false;
  audioMFinished = false;
  audioFramesPlayed = 0;
  audioMState = AM_PLAYING;
}
// Потоковый режим (видео со звуком): вызывать под мьютексом. Чистит кольцо и ставит PAUSED — вызывающий сам кладёт PCM
// через audioPcmPush(), а затем audioMusicPause(false) запускает воспроизведение. audioFramesPlayed считает с нуля
// и служит часами для видео. Декодер (pump) при этом должен быть отключён: audioMusicSetPump(nullptr).
static void audioMusicPrepare() {
  audioSoloClip = false;
  audioRingFlush();
  audioMEof = false;
  audioMFinished = false;
  audioFramesPlayed = 0;
  audioMState = AM_PAUSED;
}
static void audioMusicPause(bool pause) {
  if (audioMState == AM_STOPPED) return;
  audioMState = pause ? AM_PAUSED : AM_PLAYING;
}
static void audioMusicHalt() {        // вызывать под мьютексом
  audioMState = AM_STOPPED;
  audioRingFlush();
  audioMEof = false;
}

#endif
