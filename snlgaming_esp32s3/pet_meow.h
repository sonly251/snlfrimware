// ============================================================================
//  pet_meow.h — мяуканье питомца вашим звуком. Кладите на SD-карту в корень файл  meow.wav :
//  WAV, PCM 16 бит, моно или стерео, 8000..48000 Гц (длиннее ~5 с не нужно). Звук идёт через тот же усилитель, что и музыка
//  (громкость — «MUSIC» в шторке), на время клипа плеер/радио останавливаются.
//  Подключать ПОСЛЕ mp3_player.h и radio.h.
// ============================================================================
#pragma once

#define PET_MEOW_FILE SNL_SYS_DIR "/meow.wav"

static File     petWavFile;
static bool     petWavOpen = false;
static uint32_t petWavLeft = 0;
static uint8_t  petWavCh = 1;
static int16_t  petWavBuf[1024];

// Вызывается из аудио-задачи под мьютексом (как mp3Pump).
static bool petWavPump() {
  if (!petWavOpen) return false;
  size_t frameBytes = (size_t)petWavCh * 2;
  size_t want = sizeof(petWavBuf) / frameBytes * frameBytes;
  if (want > petWavLeft) want = petWavLeft - (petWavLeft % frameBytes);
  int n = want ? petWavFile.read((uint8_t*)petWavBuf, want) : 0;
  if (n <= 0) { petWavFile.close(); petWavOpen = false; return false; }
  petWavLeft -= (uint32_t)n;
  audioPcmPush(petWavBuf, (size_t)n / 2, petWavCh);
  if (petWavLeft < frameBytes) { petWavFile.close(); petWavOpen = false; }
  return true;
}

static bool petWavParse(File& f, uint32_t& rate, uint8_t& ch, uint32_t& dataLen) {
  uint8_t h[12];
  if (f.read(h, 12) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) return false;
  bool gotFmt = false;
  for (int guard = 0; guard < 24; guard++) {
    uint8_t ck[8];
    if (f.read(ck, 8) != 8) return false;
    uint32_t len = ck[4] | (ck[5] << 8) | (ck[6] << 16) | ((uint32_t)ck[7] << 24);
    if (!memcmp(ck, "fmt ", 4)) {
      uint8_t fm[16];
      if (len < 16 || f.read(fm, 16) != 16) return false;
      uint16_t tag = fm[0] | (fm[1] << 8), bits = fm[14] | (fm[15] << 8);
      ch = fm[2];
      rate = fm[4] | (fm[5] << 8) | (fm[6] << 16) | ((uint32_t)fm[7] << 24);
      if (tag != 1 || bits != 16 || ch < 1 || ch > 2 || rate < 8000 || rate > 48000) return false;
      gotFmt = true;
      if (len > 16) f.seek(f.position() + len - 16 + (len & 1));
    } else if (!memcmp(ck, "data", 4)) {
      if (!gotFmt) return false;
      uint32_t avail = (uint32_t)(f.size() - f.position());
      dataLen = (len == 0 || len > avail) ? avail : len;
      return dataLen > 0;
    } else {
      f.seek(f.position() + len + (len & 1));
    }
  }
  return false;
}

// Запускает клип. false — не вышло (нет SD, файла или формат не тот): подсказка покажется на экране.
static bool petMeow() {
  if (petIsMeowing()) return true;
  petMeowFailAt = 0;
  if (radioActive) radioStopNet();
  if (!snlSdMount()) { petMeowFailAt = millis(); return false; }
  File f = SD.open(PET_MEOW_FILE, FILE_READ);
  uint32_t rate = 0, len = 0; uint8_t ch = 1;
  if (!f || !petWavParse(f, rate, ch, len)) { if (f) f.close(); petMeowFailAt = millis(); return false; }
  if (!audioMusicLock(800)) { f.close(); return false; }
  audioMusicHalt();
  mp3CloseLocked();
  if (petWavOpen) { petWavFile.close(); petWavOpen = false; }
  petWavFile = f; petWavOpen = true; petWavLeft = len; petWavCh = ch;
  audioSetRate(rate);
  audioMusicSetPump(petWavPump);
  audioMusicBegin();
  audioSoloClip = true;                                    // после audioMusicBegin(): он флаг сбрасывает
  audioMusicUnlock();
  return true;
}
