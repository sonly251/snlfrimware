// ============================================================================
//  pet_care.h — уход за питомцем: новое меню с панелью действий, мытьё, клубок, гардероб.
//  Подключается в .ino перед игрой кормления. Данные: NVS (namespace "pet"), EEPROM не меняется.
// ============================================================================
#pragma once

static int petFun = 70, petEnergy = 90, petCoins = 10;
static uint32_t petOwned[4];                  // купленные вещи по категориям: бит = номер
static bool petCareLoaded = false;
static int petSeenLevel = 1, petRec[4];       // уровень, за который уже выдана награда; рекорды игр

static void petDropRemoved();

static void petCareLoad() {
  if (petCareLoaded) return;
  petCareLoaded = true;
  Preferences p;
  if (!p.begin("pet", false)) return;
  petClean  = p.getInt("clean", petClean);
  petFun    = p.getInt("fun", petFun);
  petEnergy = p.getInt("energy", petEnergy);
  petCoins  = p.getInt("coins", petCoins);
  const uint32_t old = p.getUInt("owned", 0);          // прошлая версия: всё в одном числе
  for (int r = 0; r < 4; r++) { char k[6]; snprintf(k, sizeof(k), "own%d", r); petOwned[r] = p.getUInt(k, r < 3 ? (old >> (r * 8)) & 0xFF : 0); }
  for (int g = 0; g < 4; g++) { char k[6]; snprintf(k, sizeof(k), "rec%d", g == 3 ? 4 : g); petRec[g] = p.getInt(k, 0); }   // rec3 был у «Крыш»
  petSeenLevel = p.getInt("lvl", petLevel);
  petFur    = constrain(p.getInt("fur", 0), 0, 4);
  petHat    = p.getInt("hat", 0);
  petGlass  = p.getInt("glass", 0);
  petNeck   = p.getInt("neck", 0);
  p.end();
  petDropRemoved();
}

static void petCareSave() {
  Preferences p;
  if (!p.begin("pet", false)) return;
  p.putInt("clean", petClean);  p.putInt("fun", petFun);
  p.putInt("energy", petEnergy); p.putInt("coins", petCoins);
  for (int r = 0; r < 4; r++) { char k[6]; snprintf(k, sizeof(k), "own%d", r); p.putUInt(k, petOwned[r]); }
  for (int g = 0; g < 4; g++) { char k[6]; snprintf(k, sizeof(k), "rec%d", g == 3 ? 4 : g); p.putInt(k, petRec[g]); }
  p.putInt("lvl", petSeenLevel); p.putInt("fur", petFur);
  p.putInt("hat", petHat); p.putInt("glass", petGlass); p.putInt("neck", petNeck);
  p.end();
}

static void petRecalcMood() {
  petCareLoad();
  const int low = min(min(petHunger, petClean), min(petFun, petEnergy));
  const int avg = (petHunger + petClean + petFun + petEnergy) / 4;
  petEmotion = (low < 20) ? 2 : ((avg > 70) ? 1 : 0);
}

// раз в минуту из updatePet()
static void petCareTick() {
  petCareLoad();
  petClean  = max(0, petClean - 1);
  petFun    = max(0, petFun - (petSleeping ? 0 : 2));
  petEnergy = constrain(petEnergy + (petSleeping ? 5 : -1), 0, 100);
  petRecalcMood();
  petCareSave();
}

static void petCareReward(int coins) {
  petCareLoad();
  petCoins = min(999, petCoins + coins);
  petCareSave();
}

// ---------------------------------------------------------------- кнопки (по фронту нажатия)
enum { PB_UP = 1, PB_DN = 2, PB_LF = 4, PB_RT = 8, PB_OK = 16, PB_BK = 32 };
static uint8_t petKeys() {
  uint8_t k = 0;
  if (digitalRead(PIN_BTN_UP) == LOW)    k |= PB_UP;
  if (digitalRead(PIN_BTN_DOWN) == LOW)  k |= PB_DN;
  if (digitalRead(PIN_BTN_LEFT) == LOW)  k |= PB_LF;
  if (digitalRead(PIN_BTN_RIGHT) == LOW) k |= PB_RT;
  if (digitalRead(PIN_BTN_OK) == LOW)    k |= PB_OK;
  if (digitalRead(PIN_BTN_BACK) == LOW)  k |= PB_BK;
  return k;
}

enum { PM_HOME, PM_WASH, PM_PLAY, PM_WARD, PM_NAME, PM_PICK, PM_RESULT };
static int petMode = PM_HOME, petSel = 0;
static char petToast[48] = "";
static unsigned long petToastEnd = 0;
static void petSay(const char* s) { strncpy(petToast, s, sizeof(petToast) - 1); petToastEnd = millis() + 1800; }

// ---------------------------------------------------------------- гардероб: данные
struct PetItem { const char* ru; const char* en; int price; int lvl; };
static const PetItem petItems[4][11] = {
  { {"Без шапки","No hat",0,1}, {"Кепка","Cap",10,1}, {"Бантик","Ribbon",8,1}, {"Колпак Санты","Santa hat",15,1}, {"Цилиндр","Top hat",25,4},
    {"Корона","Crown",0,3}, {"Праздничный","Party hat",12,2}, {"Ковбой","Cowboy",30,6}, {"Повар","Chef",30,8} },
  { {"Без очков","No glasses",0,1}, {"Круглые","Round",10,1}, {"Тёмные","Shades",20,2}, {"","",0,1}, {"Монокль","Monocle",35,7} },
  { {"Ничего","Nothing",0,1}, {"Бабочка","Bow tie",10,1}, {"Шарф","Scarf",15,1}, {"","",0,1}, {"Жемчуг","Pearls",35,8}, {"Накидка героя","Hero cape",60,12} },
  { {"Серый","Grey",0,1}, {"Рыжий","Ginger",30,2}, {"Чёрный","Black",40,4}, {"Белый","White",40,6}, {"Кремовый","Cream",50,10} },
};
// какие номера показывать в гардеробе
static const int8_t petShow[4][9] = { {0,1,2,3,4,5,6,7,8}, {0,1,2,4}, {0,1,2,4,5}, {0,1,2,3,4} };
static const int petItemCount[4] = { 9, 4, 5, 5 };
static int petWardRow = 0, petWardSel[4];          // выбранная позиция в списке

// убранные вещи: снять и вернуть монеты
static void petDropRemoved() {
  static const int8_t gone[5][3] = { {0,9,40}, {0,10,10}, {1,3,25}, {1,5,40}, {2,3,30} };   // категория, номер, цена
  for (auto& g : gone) if (petOwned[g[0]] & (1UL << g[1])) { petOwned[g[0]] &= ~(1UL << g[1]); petCoins = min(999, petCoins + g[2]); }
  if (petHat > 8) petHat = 0;
  if (petGlass == 3 || petGlass == 5) petGlass = 0;
  if (petNeck == 3) petNeck = 0;
}

static int* petSlot(int row) { return row == 0 ? &petHat : (row == 1 ? &petGlass : (row == 2 ? &petNeck : &petFur)); }
static bool petHas(int row, int i) {
  if (i == 0) return true;
  if (row == 0 && i == 5) return petLevel >= 3;
  return petOwned[row] & (1UL << i);
}

// ---------------------------------------------------------------- пиксельные картинки
// K контур, Y золото, L блик, D тёмное золото, G серый, g тёмно-серый, P розовый, W белый, T рыже-коричневый, B коричневый, C бежевый, U синий
static uint16_t petPx(char ch) {
  switch (ch) {
    case 'K': return uiRGB(36, 24, 30);    case 'Y': return uiRGB(255, 204, 48);  case 'L': return uiRGB(255, 244, 170);
    case 'D': return uiRGB(206, 138, 20);  case 'G': return uiRGB(178, 180, 194); case 'g': return uiRGB(124, 126, 142);
    case 'P': return uiRGB(255, 138, 160); case 'W': return uiRGB(250, 250, 250); case 'T': return uiRGB(214, 148, 78);
    case 'B': return uiRGB(132, 78, 42);   case 'C': return uiRGB(246, 220, 178); default:  return uiRGB(70, 130, 230);
  }
}
static void petSprite(int x, int y, const char* const* rows, int n, int sc) {
  for (int j = 0; j < n; j++)
    for (int i = 0; rows[j][i]; i++)
      if (rows[j][i] != '.') display.fillRect(x + i * sc, y + j * sc, sc, sc, petPx(rows[j][i]));
}
static const char* const sprCoin[13] = {
  "....KKKKK....", "..KKYYYYYKK..", ".KYLLYYYYYDK.", ".KLYYDDDYYDK.", "KYLYDYYYDYYDK", "KYYYDYLYDYYDK", "KYYYDYLYDYYDK",
  "KYYYDYLYDYYDK", "KYYYDYYYDYYDK", ".KYYYDDDYYDK.", ".KDYYYYYYDDK.", "..KKDDDDDKK..", "....KKKKK...." };
static const char* const sprMouse[14] = {
  "..KKK......KKK..", ".KGGGK....KGGGK.", "KGPPPGK..KGPPPGK", "KGPPPGKKKKGPPPGK", "KGPPGGGGGGGGPPGK", ".KGGGGGGGGGGGGK.", "..KGGKWGGKWGGK..",
  "..KGGKKGGKKGGK..", ".KGGGGGGGGGGGGK.", "WWWGGGWPPWGGGWWW", "..KGGWWPPWWGGK..", "WW.KGWWKKWWGK.WW", "....KGWWWWGK....", ".....KKKKKK....." };
static const char* const sprDog[15] = {
  "....KKKKKKKK....", "..KKTTTWWTTTKK..", ".KBKTTTWWTTTKBK.", "KBBBKTTWWTTKBBBK", "KBBBKTTWWTTKBBBK", "KBBBKKWTTWKKBBBK", "KBBBKKKTTKKKBBBK",
  "KBBKTTTTTTTTKBBK", "KBBKTCCCCCCTKBBK", ".KKKCCCKKCCCKKK.", "...KCCCKKCCCK...", "...KCKCCCCKCK...", "...KCCKPPKCCK...", "....KCKPPKCK....", ".....KKKKKK....." };
static const char* const sprShirt[18] = {
  "......KKKKKK......", "...KKKUK..KUKKK...", "..KUUUUKKKKUUUUK..", ".KUUUUUUUUUUUUUUK.", "KUUUUUUUUUUUUUUUUK", "KUUUUUUUUUUUUUUUUK", "KWWUKUUUUUUUUKUWWK",
  ".KKKKUUUUUUUUKKKK.", "....KUUUYYUUUK....", "....KUUYYYYUUK....", "....KUUUYYUUUK....", "....KUUUUUUUUK....", "....KUUUUUUUUK....", "....KUUUUUUUUK....",
  "....KWWWWWWWWK....", "....KUUUUUUUUK....", "....KKKKKKKKKK....", ".................." };
static const char* const sprTag[18] = {
  ".......KKKK.......", "......KY..YK......", "......KY..YK......", ".......KYYK.......", ".KKKKKKKKKKKKKKKK.", "KYYYYYYYYYYYYYYYYK", "KYLLLLLLLLLLLLLLYK",
  "KYLLLKLLLLLLLLLLYK", "KYLLKLKLLLLLLLLLYK", "KYLKLLLKLLKKKLLLYK", "KYLKKKKKLLLLLKLLYK", "KYLKLLLKLLKKKKLLYK", "KYLKLLLKLKLLLKLLYK", "KYLKLLLKLLKKKKLLYK",
  "KYLLLLLLLLLLLLLLYK", "KYYYYYYYYYYYYYYYYK", ".KKKKKKKKKKKKKKKK.", ".................." };
static void petCoin(int x, int y) { petSprite(x - 6, y - 6, sprCoin, 13, 1); }

// ---------------------------------------------------------------- мытьё
#define PET_WASH_S  80
#define PET_WASH_BY 150
#define PET_SPOTS   8
static const int8_t petSpotPos[PET_SPOTS][2] = { {-22,-20}, {18,-14}, {-6,-66}, {24,-42}, {-28,-44}, {6,-28}, {20,-60}, {-24,-60} };
static int petSpotHp[PET_SPOTS], petSpotN, petSpongeX, petSpongeY, petWashPhase;
static bool petWashScrub = false;
static unsigned long petWashT;

static void petWashStart() {
  const int n = petSpotN = constrain(3 + (100 - petClean) / 18, 3, PET_SPOTS);
  for (int i = 0; i < PET_SPOTS; i++) petSpotHp[i] = i < n ? 24 : 0;
  petSpongeX = 60; petSpongeY = 80; petWashPhase = 0; petWashT = millis();
  petMode = PM_WASH;
}

// ---------------------------------------------------------------- игры: общее
static const char* petGameName(int g) {
  static const char* ru[4] = { "Клубок", "Мышки", "Память", "Рыбалка" };
  static const char* en[4] = { "Yarn ball", "Mice", "Memory", "Fishing" };
  return trL(ru[g], en[g]);
}
static int petGameId = 0, petGameScore, petGameLives, petGameStep, petGameAux, petGamePhase, petGameDir, petGameCoins;
static unsigned long petGameT, petGameMark, petPlayT;
static float petBallX, petBallV;
static int petZoneX, petZoneW;
static bool petGameGood, petGameBest;
static uint8_t petSimon[16];

static void petMouseNext(unsigned long now) {
  petGameDir = random(0, 4); petGameAux = random(0, 5) == 0;      // 1 из 5 - собака: не трогать
  petGamePhase = 0; petGameMark = now;
  if (!petGameAux) psPlay(PS_SQUEAK);                          // мышь пищит, собака - нет
}
static void petYarnNext() {
  petZoneW = 62 - petGameStep * 6; petZoneX = random(50, UI_W - 50 - petZoneW);
  petBallX = 26; petBallV = 160 + petGameStep * 28;
}
static void petFishReset();
static void petGameStart(int g) {
  if (petEnergy < 15) { petSay(trL("Устал... пусть поспит", "Too tired... let me sleep")); petMode = PM_HOME; return; }
  const unsigned long now = millis();
  petGameId = g; petGameScore = 0; petGameLives = 3; petGameStep = 0; petGamePhase = 0; petGameMark = petPlayT = petGameT = now;
  if (g == 0) petYarnNext();
  if (g == 1) petMouseNext(now + 600);
  if (g == 2) { for (int k = 0; k < 16; k++) petSimon[k] = random(0, 4); petGameStep = 1; petGameAux = 0; }
  if (g == 3) petFishReset();
  petMode = PM_PLAY;
}
static void petGameEnd() {
  petGameCoins = min(20, petGameScore);
  petGameBest = petGameScore > petRec[petGameId];
  if (petGameBest) petRec[petGameId] = petGameScore;
  petFun    = min(100, petFun + 10 + petGameScore * 4);
  petEnergy = max(0, petEnergy - 15);
  petHunger = max(0, petHunger - 4);
  petClean  = max(0, petClean - 6);
  petScore  = min(9999, petScore + petGameScore * 3);
  updatePetLevel(); petCareReward(petGameCoins); petRecalcMood(); savePetData();
  petMode = PM_RESULT;
}

// ---------------------------------------------------------------- значки панели действий (цветные, pet_icons.h)
static void petIcon(int i, int cx, int cy) {
  const PetImg* m[6] = { &petImgFeed, &petImgWash, &petImgPlay, petSleeping ? &petImgWake : &petImgSleep, &petImgDress, &petImgName };
  petImage(cx, cy, *m[i]);
}

static void petPill(int x, int y, int w, const char* s, uint16_t col) {
  display.fillRoundRect(x, y, w, 13, 6, uiRGB(34, 28, 42));
  uiTextC(x + w / 2, y + 3, s, col);
}

// Комната: обои, пол, окно со шторами, картина, полка, когтеточка, коврик. Во сне меняется только небо за окном.
static void petRoomScene(int floorY, bool night) {
  const int x = 6, y = 45, w = UI_W - 12, h = 88;
  display.fillRect(x, y, w, floorY - y, uiRGB(244, 214, 176));
  for (int k = x + 8; k < x + w - 8; k += 22) display.fillRect(k, y, 9, floorY - y, uiRGB(236, 196, 160));
  display.fillRect(x, floorY, w, y + h - floorY, uiRGB(176, 112, 62));
  display.drawFastHLine(x, floorY + 9, w, uiRGB(136, 82, 44));
  for (int k = x + 30; k < x + w - 32; k += 62) { display.drawFastVLine(k, floorY, 9, uiRGB(136, 82, 44)); display.drawFastVLine(k + 30, floorY + 9, y + h - floorY - 9, uiRGB(136, 82, 44)); }
  display.fillRect(x, floorY - 3, w, 4, uiRGB(255, 244, 228));                 // плинтус
  // окно
  const int wx = 28, wy = y + 10;
  const uint16_t frame = uiRGB(255, 250, 240), sky = night ? uiRGB(28, 36, 86) : uiRGB(124, 196, 255);
  display.fillRect(wx - 3, wy - 3, 50, 40, frame);
  display.fillRect(wx, wy, 44, 34, sky);
  if (night) {
    display.fillCircle(wx + 33, wy + 9, 5, uiRGB(255, 232, 140)); display.fillCircle(wx + 36, wy + 7, 5, sky);
    display.fillRect(wx + 7, wy + 6, 2, 2, frame); display.fillRect(wx + 13, wy + 25, 2, 2, frame); display.fillRect(wx + 33, wy + 27, 2, 2, frame);
  } else {
    display.fillCircle(wx + 33, wy + 8, 5, uiRGB(255, 214, 60));
    display.fillRoundRect(wx + 3, wy + 24, 17, 6, 3, frame); display.fillCircle(wx + 11, wy + 24, 4, frame);
  }
  display.fillRect(wx + 21, wy, 2, 34, frame); display.fillRect(wx, wy + 16, 44, 2, frame);
  display.fillRect(wx - 6, wy + 37, 56, 4, uiRGB(150, 96, 48));                // ровный подоконник
  display.fillRect(wx - 13, wy - 7, 70, 3, uiRGB(120, 74, 40));                // карниз и прямые шторы
  for (int side = 0; side < 2; side++) {
    const int cx0 = side ? wx + 45 : wx - 11;
    display.fillRect(cx0, wy - 4, 10, 45, uiRGB(206, 70, 90));
    display.drawFastVLine(cx0 + 3, wy - 4, 45, uiRGB(166, 48, 70)); display.drawFastVLine(cx0 + 7, wy - 4, 45, uiRGB(166, 48, 70));
  }
  // лампа под потолком (чуть правее кота, чтобы не упиралась в шапки)
  display.drawFastVLine(UI_W / 2 + 28, y, 5, uiRGB(70, 50, 40));
  display.fillCircle(UI_W / 2 + 28, y + 12, 4, night ? uiRGB(120, 116, 130) : uiRGB(255, 236, 120));
  display.fillTriangle(UI_W / 2 + 28 - 6, y + 4, UI_W / 2 + 28 + 6, y + 4, UI_W / 2 + 28 - 13, y + 12, uiRGB(70, 130, 180));
  display.fillTriangle(UI_W / 2 + 28 + 6, y + 4, UI_W / 2 + 28 - 13, y + 12, UI_W / 2 + 28 + 13, y + 12, uiRGB(70, 130, 180));
  // картина с рыбкой
  display.fillRect(98, y + 10, 30, 24, uiRGB(150, 96, 48)); display.fillRect(101, y + 13, 24, 18, uiRGB(178, 224, 236));
  display.fillRoundRect(105, y + 18, 12, 8, 4, uiRGB(240, 130, 50)); display.fillTriangle(115, y + 22, 122, y + 17, 122, y + 27, uiRGB(240, 130, 50));
  // полка с книгами
  const int sy = y + 36;
  display.fillRect(202, sy, 50, 3, uiRGB(120, 74, 40));
  static const uint8_t bk[5][4] = { {220,80,70,16}, {70,130,220,20}, {90,170,90,14}, {240,190,60,18}, {150,90,190,15} };
  for (int k = 0; k < 5; k++) display.fillRect(208 + k * 8, sy - bk[k][3], 7, bk[k][3], uiRGB(bk[k][0], bk[k][1], bk[k][2]));
  // когтеточка (под полкой, чтобы не налезать на монеты и подпись)
  display.fillRect(233, floorY - 24, 10, 24, uiRGB(214, 176, 120));
  for (int k = floorY - 21; k < floorY - 2; k += 4) display.drawFastHLine(233, k, 10, uiRGB(160, 122, 76));
  display.fillRoundRect(223, floorY - 29, 30, 6, 2, uiRGB(96, 110, 160));
  display.fillRoundRect(222, floorY - 2, 32, 6, 2, uiRGB(96, 110, 160));
  // коврик
  display.fillRoundRect(UI_W / 2 - 52, floorY - 1, 104, 13, 6, uiRGB(190, 60, 86));
  display.drawRoundRect(UI_W / 2 - 46, floorY + 1, 92, 9, 4, uiRGB(255, 196, 120));
}

static void petHeaderDraw(const char* title) {
  uiClear();
  uiHeader(title, uiP.ok);
}

// ---------------------------------------------------------------- главный экран
static void petDrawHome(unsigned long now) {
  petHeaderDraw(petName[0] ? "" : "Minigotchi");
  if (petName[0]) petKbText(UI_PAD, 3, petName, uiWin95() ? 0xFFDF : (whiteTheme ? BLACK : WHITE));

  const char* sl[4] = { trL("СЫТОСТЬ", "FOOD"), trL("ЧИСТОТА", "CLEAN"), trL("РАДОСТЬ", "FUN"), trL("СИЛЫ", "ENERGY") };
  const int sv[4] = { petHunger, petClean, petFun, petEnergy };
  const PetImg* si[4] = { &petImgStFood, &petImgStClean, &petImgStFun, &petImgStEnergy };
  for (int i = 0; i < 4; i++) {
    const int x = 6 + i * 78;
    const bool low = sv[i] < 20;
    petImage(x + 7, 33, *si[i]);
    uiText(x + 17, 26, sl[i], low ? uiP.bad : uiP.fg);
    uiBar(x + 17, 36, 56, 6, sv[i] / 100.0f, low ? uiP.bad : (sv[i] < 50 ? uiP.warn : uiP.ok), uiP.panelHi);
  }

  const int floorY = 114;
  petRoomScene(floorY, petSleeping);
  static unsigned long offAt = 0;
  if (!petSleeping) offAt = 0; else if (!offAt) offAt = now;
  petZzzOff = true;
  petDrawCat(UI_W / 2, floorY + 7, 64, petEmotion, -2, -1.0f, petSleeping);
  petZzzOff = false;
  if (petSleeping) {                                          // свет выключен: темно, светит только окно
    petDim(6, 45, UI_W - 12, 88, min(1.0f, (now - offAt) / 600.0f));
    const uint16_t moon = uiRGB(255, 236, 150), sky = uiRGB(28, 36, 86);
    const int wx = 28, wy = 55;
    display.fillRect(wx, wy, 21, 16, sky); display.fillRect(wx + 23, wy, 21, 16, sky);
    display.fillRect(wx, wy + 18, 21, 16, sky); display.fillRect(wx + 23, wy + 18, 21, 16, sky);
    display.fillCircle(wx + 33, wy + 9, 5, moon); display.fillCircle(wx + 36, wy + 7, 5, sky);
    display.fillRect(wx + 7, wy + 6, 2, 2, moon); display.fillRect(wx + 13, wy + 25, 2, 2, moon); display.fillRect(wx + 33, wy + 27, 2, 2, moon);
    petDrawSleepZ(UI_W / 2, floorY - 38, 64, uiRGB(220, 232, 255), uiRGB(60, 60, 90));
  }

  char b[24];
  // монеты и уровень
  snprintf(b, sizeof(b), "%d", petCoins);
  const int cw = uiTextW(b) + 25;
  display.fillRoundRect(UI_W - 10 - cw, 48, cw, 17, 8, uiRGB(34, 28, 42));
  petCoin(UI_W - 10 - cw + 10, 56);
  uiText(UI_W - 10 - cw + 19, 53, b, uiRGB(255, 214, 72));
  snprintf(b, sizeof(b), "%s %d", trL("УР.", "LV"), petLevel);
  const int lw = uiTextW(b) + 14;
  petPill(UI_W - 10 - lw, 67, lw, b, 0xFFDF);
  display.fillRect(UI_W - 10 - lw + 6, 81, lw - 12, 2, uiRGB(120, 100, 90));
  display.fillRect(UI_W - 10 - lw + 6, 81, petLevel >= 20 ? lw - 12 : (petScore % 100) * (lw - 12) / 100, 2, uiRGB(50, 130, 220));

  const char* names[6] = { trL("Кормить", "Feed"), trL("Мыть", "Wash"), trL("Играть", "Play"),
                           petSleeping ? trL("Будить", "Wake") : trL("Спать", "Sleep"), trL("Одежда", "Dress"), trL("Имя", "Name") };
  const char* say = names[petSel];
  if ((long)(petToastEnd - now) > 0) say = petToast;
  else if (petMeowFailAt && now - petMeowFailAt < 2500) say = "NO meow.wav";
  const int tw = uiTextW(say) + 12;
  petPill(UI_W - 10 - tw, 118, tw, say, 0xFFDF);

  for (int i = 0; i < 6; i++) {
    const int x = 6 + i * 52, y = 136;
    const bool s = i == petSel;
    const uint16_t back = s ? uiMix(uiP.panel, uiP.accent, 0.40f) : uiP.panel;
    display.fillRoundRect(x, y, 48, 32, 7, back);
    display.drawRoundRect(x, y, 48, 32, 7, s ? uiP.accent : uiP.line);
    if (s) display.drawRoundRect(x + 1, y + 1, 46, 30, 6, uiP.accent);
    petIcon(i, x + 24, y + 16);
    const bool need = (i == 0 && petHunger < 30) || (i == 1 && petClean < 30) || (i == 2 && petFun < 30) || (i == 3 && petEnergy < 30);
    if (need) display.fillCircle(x + 42, y + 6, 3, uiP.bad);
  }
}

// ---------------------------------------------------------------- экран мытья
static void petRunWash(unsigned long now, uint8_t held, uint8_t hit) {
  if (hit & PB_BK) { petMode = PM_HOME; petCareSave(); return; }
  int left = 0;
  if (petWashPhase == 0) {
    if (now - petWashT >= 20) {
      petWashT = now;
      bool moved = false;
      if (held & PB_LF) { petSpongeX -= 4; moved = true; }
      if (held & PB_RT) { petSpongeX += 4; moved = true; }
      if (held & PB_UP) { petSpongeY -= 4; moved = true; }
      if (held & PB_DN) { petSpongeY += 4; moved = true; }
      petSpongeX = constrain(petSpongeX, 24, UI_W - 24);
      petSpongeY = constrain(petSpongeY, 48, 142);
      petWashScrub = false;
      for (int i = 0; i < PET_SPOTS; i++) {
        if (petSpotHp[i] > 0 && moved && abs(petSpongeX - (UI_W / 2 + petSpotPos[i][0])) < 16 && abs(petSpongeY - (PET_WASH_BY + petSpotPos[i][1])) < 14) { petSpotHp[i]--; petWashScrub = true; }
      }
    }
    for (int i = 0; i < PET_SPOTS; i++) if (petSpotHp[i] > 0) left++;
    if (!left) { petWashPhase = 1; }
    else if (petWashScrub) psPlay(PS_SCRUB, true);
  } else if (petWashPhase == 1 && (hit & PB_OK)) {
    petWashPhase = 2; petWashT = now;
  } else if (petWashPhase == 2 && now - petWashT > 2800) {
    if (petClean < 80) { petCareReward(3); petScore = min(9999, petScore + 3); petSay(trL("Чистый! +3 монеты", "Clean! +3 coins")); }
    else petSay(trL("Блестит!", "Sparkling!"));
    petClean = 100;
    updatePetLevel(); petRecalcMood(); petCareSave(); savePetData();
    petMode = PM_HOME;
    return;
  }

  if (petWashPhase == 2) psPlay(PS_WATER, true);

  petHeaderDraw(trL("Купание", "Bath time"));
  // кафель и пол
  display.fillRect(6, 25, UI_W - 12, 130, uiRGB(150, 210, 224));
  for (int k = 6; k < UI_W - 6; k += 24) display.drawFastVLine(k, 25, 113, uiRGB(206, 238, 244));
  for (int k = 45; k < 138; k += 22) display.drawFastHLine(6, k, UI_W - 12, uiRGB(206, 238, 244));
  display.fillRect(6, 138, UI_W - 12, 17, uiRGB(96, 140, 160));
  // труба и лейка душа
  const uint16_t metal = uiRGB(176, 186, 200), dark = uiRGB(92, 100, 118);
  display.fillRect(236, 30, 70, 5, metal); display.fillRect(300, 30, 6, 108, metal); display.drawFastVLine(305, 30, 108, dark);
  display.fillRect(232, 30, 5, 12, metal);
  display.fillRect(190, 40, 47, 4, metal);
  display.fillTriangle(176, 40, 204, 40, 190, 32, metal);
  display.fillRoundRect(162, 40, 56, 9, 4, metal); display.drawRoundRect(162, 40, 56, 9, 4, dark);
  for (int k = 0; k < 7; k++) display.fillRect(168 + k * 7, 47, 2, 2, dark);

  const int hat = petHat, gl = petGlass, nk = petNeck;           // купаемся без одежды
  petHat = petGlass = petNeck = 0;
  petShowNeeds = false;
  petDrawCat(UI_W / 2, PET_WASH_BY, PET_WASH_S, petWashPhase == 2 ? 1 : 0, 0);
  petShowNeeds = true;
  petHat = hat; petGlass = gl; petNeck = nk;

  const float rinse = petWashPhase == 2 ? min(1.0f, (now - petWashT) / 2400.0f) : 0.0f;
  for (int i = 0; i < petSpotN; i++) {
    const int x = UI_W / 2 + petSpotPos[i][0], y = PET_WASH_BY + petSpotPos[i][1];
    if (petSpotHp[i] > 0) {
      const int r = 2 + petSpotHp[i] / 6;
      display.fillCircle(x, y, r, uiRGB(120, 84, 44));
      display.fillCircle(x + r, y + 2, r / 2 + 1, uiRGB(96, 66, 34));
    }
    // пена растёт по мере оттирания и смывается водой
    const float f = (24 - petSpotHp[i]) / 24.0f * (1.0f - rinse);
    if (f > 0.05f) {
      static const int8_t bub[6][3] = { {0,0,9}, {-9,3,6}, {9,2,7}, {-4,-7,6}, {6,-6,5}, {2,8,5} };
      const int slide = (int)(rinse * 30);                    // пена стекает вниз
      for (int k = 0; k < 6; k++) {
        const int r = (int)(bub[k][2] * f + 0.5f);
        if (r < 1) continue;
        display.fillCircle(x + bub[k][0], y + bub[k][1] + slide, r, 0xFFDF);
        display.drawCircle(x + bub[k][0], y + bub[k][1] + slide, r, uiRGB(150, 206, 240));
      }
    }
  }
  if (petWashPhase == 0) {
    if (petWashScrub) for (int k = 0; k < 4; k++) {              // летящие пузырьки
      const int t = (int)((now / 12 + k * 17) % 40);
      display.drawCircle(petSpongeX - 20 + k * 13, petSpongeY - 8 - t, 2 + k % 2, 0xFFDF);
    }
    // губка: объёмное жёлтое тело с порами и зелёный жёсткий слой сверху
    const int px = petSpongeX - 17, py = petSpongeY - 11;
    display.fillRoundRect(px + 2, py + 4, 34, 20, 5, uiRGB(186, 132, 20));
    display.fillRoundRect(px, py + 2, 34, 19, 5, uiRGB(255, 212, 58));
    display.fillRoundRect(px, py, 34, 8, 3, uiRGB(46, 150, 82));
    for (int k = 0; k < 9; k++) display.drawPixel(px + 3 + k * 4 - (k % 2), py + 2 + (k * 3) % 5, uiRGB(130, 214, 140));
    static const uint8_t pore[8][3] = { {5,11,2}, {12,16,1}, {17,10,1}, {23,15,2}, {29,11,1}, {9,18,1}, {29,18,1}, {17,17,1} };
    for (int k = 0; k < 8; k++) display.fillCircle(px + pore[k][0], py + pore[k][1], pore[k][2], uiRGB(204, 148, 24));
    display.drawFastHLine(px + 4, py + 9, 12, uiRGB(255, 240, 160));
  } else if (petWashPhase == 2) {
    for (int j = 0; j < 7; j++) {                             // струи из лейки
      const int sx = 169 + j * 7, ex = 112 + j * 16;
      for (int k = 0; k < 6; k++) {
        const float t = ((now / 4 + k * 100 + j * 37) % 600) / 600.0f;
        const float t2 = min(1.0f, t + 0.07f);
        display.drawLine(sx + (int)((ex - sx) * t), 50 + (int)(96 * t), sx + (int)((ex - sx) * t2), 50 + (int)(96 * t2), k & 1 ? uiRGB(60, 140, 236) : 0xFFDF);
      }
    }
    for (int k = 0; k < 9; k++) {                             // брызги на полу
      const int t = (int)((now / 30 + k * 5) % 10);
      display.drawPixel(108 + k * 13 - t, 148 - t, 0xFFDF); display.drawPixel(108 + k * 13 + t, 148 - t, 0xFFDF);
    }
  }
  petPill(12, 30, 146, petWashPhase == 0 ? trL("Ототри пятна губкой!", "Scrub the spots") : (petWashPhase == 1 ? trL("ОК: смыть пену", "OK: rinse") : trL("Смываем...", "Rinsing...")), 0xFFDF);
  uiFooter(trL("СТРЕЛКИ: ГУБКА   НАЗАД: ВЫХОД", "ARROWS: SPONGE   BACK: EXIT"));
}

// ---------------------------------------------------------------- клубок
static void petArrow(int x, int y, int d, uint16_t c) {       // 0 вверх, 1 вниз, 2 влево, 3 вправо
  if (d == 0) display.fillTriangle(x, y - 8, x - 9, y + 6, x + 9, y + 6, c);
  if (d == 1) display.fillTriangle(x, y + 8, x - 9, y - 6, x + 9, y - 6, c);
  if (d == 2) display.fillTriangle(x - 8, y, x + 6, y - 9, x + 6, y + 9, c);
  if (d == 3) display.fillTriangle(x + 8, y, x - 6, y - 9, x - 6, y + 9, c);
}
static const int petPadX[4] = { 160, 160, 56, 264 }, petPadY[4] = { 54, 143, 100, 100 };
static int petDirOf(uint8_t hit) { return (hit & PB_UP) ? 0 : (hit & PB_DN) ? 1 : (hit & PB_LF) ? 2 : (hit & PB_RT) ? 3 : -1; }

// ---------------------------------------------------------------- «Рыбалка»: кот в лодке
// Стрелки: лодка влево/вправо, крючок вниз/вверх. Рыбу надо вытащить до поверхности. Медуза отбирает улов и жизнь.
#define FISH_N     5           // 0..3 - рыбы, 4 - медуза
#define FISH_WATER 70
#define FISH_SECS  45
struct PetFish { float x, v; int y, type; };          // type: 0 обычная (+1), 1 золотая (+3), 2 медуза
static PetFish petFish[FISH_N];
static float petBoatX, petHookY;
static int petHooked = -1;                            // тип рыбы на крючке
static unsigned long petFishEnd, petHurtT;

static void petFishSpawn(int i) {
  PetFish& f = petFish[i];
  const bool right = random(0, 2);
  f.type = i == FISH_N - 1 ? 2 : (random(0, 6) == 0 ? 1 : 0);
  f.y = FISH_WATER + 18 + (f.type == 1 ? random(38, 52) : (i * 15 + random(0, 10)) % 52);
  f.v = (f.type == 1 ? 85 : (f.type == 2 ? 34 : 38 + random(0, 30))) * (right ? -1 : 1);
  f.x = right ? UI_W + random(0, 90) : -random(10, 100);
}
static void petFishReset() {
  for (int i = 0; i < FISH_N; i++) { petFishSpawn(i); petFish[i].x = random(20, UI_W - 20); }
  petFish[FISH_N - 1].x = 40;
  petBoatX = 130; petHookY = FISH_WATER + 4; petHooked = -1; petHurtT = 0;
  petFishEnd = millis() + FISH_SECS * 1000UL;
}
static void petFishStep(unsigned long now, float dt) {
  const uint8_t k = petKeys();
  if (k & PB_LF) petBoatX -= 110 * dt;
  if (k & PB_RT) petBoatX += 110 * dt;
  petBoatX = constrain(petBoatX, 34.0f, (float)(UI_W - 62));
  if (k & PB_DN) petHookY += 80 * dt;
  if (k & (PB_UP | PB_OK)) petHookY -= (petHooked >= 0 ? 62 : 100) * dt;
  petHookY = constrain(petHookY, (float)FISH_WATER - 6, 146.0f);
  const float hx = petBoatX + 36;
  if (petHooked >= 0 && petHookY <= FISH_WATER) { petGameScore += petHooked == 1 ? 3 : 1; petHooked = -1; }
  for (int i = 0; i < FISH_N; i++) {
    PetFish& f = petFish[i];
    f.x += f.v * dt;
    if ((f.v > 0 && f.x > UI_W + 20) || (f.v < 0 && f.x < -20)) petFishSpawn(i);
    const bool touch = fabsf(f.x - hx) < 14 && fabsf(f.y - petHookY) < 9;
    if (!touch || petHookY <= FISH_WATER) continue;
    if (f.type == 2) {
      if (now - petHurtT > 1200) { petHurtT = now; petGameLives--; petHooked = -1; }
    } else if (petHooked < 0 && now - petHurtT > 600) { petHooked = f.type; petFishSpawn(i); }
  }
}
static void petFishSprite(int x, int y, int dir, bool gold) {       // dir: 1 плывёт вправо
  const int wig = (int)((millis() / 180 + x / 40) & 1);
  petImage(x, y + wig, gold ? petImgGoldFish : petImgFish, dir < 0);
  if (gold && (millis() / 200) % 2) { display.drawFastHLine(x - 3, y - 14, 5, PC_WHITE); display.drawFastVLine(x - 1, y - 16, 5, PC_WHITE); }
}
static void petJellySprite(int x, int y, unsigned long now) {
  const int pulse = (int)((now / 350) & 1);
  for (int k = -3; k <= 3; k++) {                                   // щупальца волной
    const int len = 16 - abs(k) * 2;
    int px = x + k * 3, py = y + 3;
    for (int s = 1; s <= len; s++) {
      const int nx = x + k * 3 + (int)(sinf(s / 3.0f - now / 220.0f + k) * (s / 6.0f));
      display.drawLine(px, py, nx, y + 3 + s, uiRGB(214, 170, 250));
      px = nx; py = y + 3 + s;
    }
  }
  for (int s = -1; s <= 1; s += 2)                                  // толстые ротовые лопасти
    for (int j = 0; j < 11; j++) display.fillRect(x + s * 2 + (int)(sinf(j / 2.0f - now / 200.0f) * 2), y + 3 + j, 2, 1, uiRGB(246, 130, 208));
  petImage(x, y - 5, pulse ? petImgJelly1 : petImgJelly0);
}
static void petFishDraw(unsigned long now) {
  display.setClipRect(8, 27, UI_W - 16, 124);
  display.fillRect(8, 27, UI_W - 16, FISH_WATER - 27, uiRGB(150, 214, 255));
  display.fillCircle(288, 40, 8, uiRGB(255, 220, 70));
  for (int j = 0; j < 151 - FISH_WATER; j += 6) display.fillRect(8, FISH_WATER + j, UI_W - 16, 6, uiRGB(48 - j / 3, 150 - j, 216 - j));
  for (int x = 8; x < UI_W - 8; x += 12) display.fillRoundRect(x + (int)((now / 120) % 6), FISH_WATER - 1, 7, 3, 1, PC_WHITE);
  for (int k = 0; k < 8; k++) {                                   // водоросли и дно
    const int x = 20 + k * 40, sway = (int)(sinf(now / 500.0f + k) * 4);
    display.drawLine(x, 151, x + sway, 134 + (k * 5) % 12, uiRGB(46, 160, 90));
    display.drawLine(x + 1, 151, x + 1 + sway, 134 + (k * 5) % 12, uiRGB(46, 160, 90));
  }
  display.fillRect(8, 147, UI_W - 16, 4, uiRGB(214, 180, 110));
  for (int i = 0; i < FISH_N; i++) {
    const PetFish& f = petFish[i];
    const int x = (int)f.x, y = f.y;
    if (f.type == 2) petJellySprite(x, y, now);
    else petFishSprite(x, y, f.v > 0 ? 1 : -1, f.type == 1);
  }
  const int bx = (int)petBoatX, hx = bx + 36, hy = (int)petHookY;
  const int hat = petHat;
  petDrawCat(bx - 4, FISH_WATER - 4, 32, now - petHurtT < 900 ? 2 : (petHooked >= 0 ? 1 : 0), 1);
  petHat = hat;
  display.fillRoundRect(bx - 26, FISH_WATER - 9, 48, 14, 6, uiRGB(160, 96, 50));
  display.drawFastHLine(bx - 24, FISH_WATER - 5, 44, uiRGB(226, 170, 100));
  display.drawLine(bx + 6, FISH_WATER - 12, hx, 36, uiRGB(110, 70, 30));      // удочка
  display.drawLine(bx + 7, FISH_WATER - 12, hx + 1, 36, uiRGB(110, 70, 30));
  display.drawFastVLine(hx, 36, hy - 36, uiRGB(240, 240, 250));
  if (petHooked >= 0) petFishSprite(hx, hy + 8, 1, petHooked == 1);
  display.drawFastVLine(hx, hy, 5, uiRGB(60, 60, 70));
  display.drawFastHLine(hx - 4, hy + 5, 5, uiRGB(60, 60, 70));
  display.drawFastVLine(hx - 4, hy + 2, 3, uiRGB(60, 60, 70));
  display.clearClipRect();
}
// счёт поверх картинки
static void petGameHud(const char* b) {
  display.fillRoundRect(12, 30, uiTextW(b) + 12, 13, 6, uiRGB(34, 28, 42));
  uiText(18, 33, b, 0xFFDF);
}

static void petRunPlay(unsigned long now, uint8_t hit) {
  if (hit & PB_BK) { if (petGameScore > 0) petGameEnd(); petMode = PM_PICK; return; }
  const float dt = min(50UL, now - petPlayT) / 1000.0f;
  petPlayT = now;
  const char* foot = "";
  petHeaderDraw(petGameName(petGameId));
  display.fillRoundRect(6, 25, UI_W - 12, 128, 6, uiP.panel);
  char b[40];
  petShowNeeds = false;

  if (petGameId == 0) {                       // ---- клубок: 7 бросков, зона каждый раз новая и уже
    if (petGamePhase) {
      if (now - petGameMark > 600) {
        petGamePhase = 0;
        if (++petGameStep >= 7) { petGameEnd(); return; }
        petYarnNext();
      }
    } else {
      petBallX += petBallV * dt;
      if (petBallX > UI_W - 26) { petBallX = UI_W - 26; petBallV = -fabsf(petBallV); }
      if (petBallX < 26)        { petBallX = 26;        petBallV =  fabsf(petBallV); }
      if (hit & PB_OK) {
        petGameGood = petBallX >= petZoneX && petBallX <= petZoneX + petZoneW;
        if (petGameGood) petGameScore++;
        psPlay(PS_PAW);
        petGamePhase = 1; petGameMark = now;
      }
    }
    petDrawCat(UI_W / 2, 116, 62, petGamePhase ? (petGameGood ? 1 : 2) : 0, petBallX < UI_W / 2 - 30 ? -1 : (petBallX > UI_W / 2 + 30 ? 1 : 0));
    display.fillRoundRect(petZoneX, 126, petZoneW, 24, 6, uiMix(uiP.panelHi, uiP.ok, 0.55f));
    static const PetImg* const roll[6] = { &petImgBall0, &petImgBall1, &petImgBall2, &petImgBall3, &petImgBall4, &petImgBall5 };
    int fr = ((int)petBallX / 9) % 6;                                   // клубок катится
    petImage((int)petBallX, 138, *roll[fr]);
    snprintf(b, sizeof(b), "%d/7   +%d", petGameStep + 1, petGameScore);
    if (petGamePhase) uiText2C(UI_W / 2, 34, petGameGood ? trL("ЛАПОЙ!", "GOTCHA!") : trL("МИМО", "MISS"), petGameGood ? uiP.ok : uiP.bad);
    foot = trL("ОК, когда клубок в зелёной зоне", "OK when the ball is in the zone");
  }

  if (petGameId == 1) {                       // ---- мышки: жми стрелку в сторону мыши, собаку не трогай
    const unsigned long show = max(550, 1500 - petGameScore * 50);
    const int d = petDirOf(hit);
    if (petGamePhase == 0 && (long)(now - petGameMark) >= 0) {
      const bool late = now - petGameMark > show;
      if (d >= 0 || late) {
        petGameGood = petGameAux ? (d < 0) : (d == petGameDir);
        if (petGameGood) { if (!petGameAux) petGameScore++; } else petGameLives--;
        petGamePhase = 1; petGameMark = now;
      }
    } else if (petGamePhase == 1 && now - petGameMark > 350) {
      if (petGameLives <= 0 || petGameScore >= 30) { petGameEnd(); return; }
      petMouseNext(now + 250);
    }
    petDrawCat(UI_W / 2, 118, 44, petGamePhase ? (petGameGood ? 1 : 2) : 0, petGameDir == 2 ? -1 : (petGameDir == 3 ? 1 : 0));
    for (int k = 0; k < 4; k++) {                                 // норки
      display.fillRoundRect(petPadX[k] - 24, petPadY[k] - 5, 48, 14, 7, uiRGB(132, 88, 52));
      display.fillRoundRect(petPadX[k] - 19, petPadY[k] - 2, 38, 9, 4, uiRGB(20, 12, 10));
    }
    if ((long)(now - petGameMark) >= 0 || petGamePhase) {
      const int x = petPadX[petGameDir] - 16, y = petPadY[petGameDir] - 26;
      if (petGameAux) petSprite(x, y, sprDog, 15, 2);
      else            petSprite(x, y + 2, sprMouse, 14, 2);
    }
    snprintf(b, sizeof(b), "+%d  %s:%d", petGameScore, trL("жизни", "lives"), petGameLives);
    foot = trL("СТРЕЛКА К МЫШИ. СОБАКУ НЕ ТРОГАЙ!", "ARROW TO THE MOUSE. SKIP THE DOG!");
  }

  if (petGameId == 2) {                       // ---- память: повтори цепочку стрелок
    int lit = -1;
    if (petGamePhase == 0) {                  // показ
      const unsigned long t = now - petGameMark;
      if (t > 700) {
        const int k = (t - 700) / 550;
        if (k >= petGameStep) { petGamePhase = 1; petGameAux = 0; petGameT = now - 1000; }
        else if ((t - 700) % 550 < 380) lit = petSimon[k];
      }
    } else if (petGamePhase == 1) {           // ввод
      if (now - petGameT < 220) lit = petGameDir;
      const int d = petDirOf(hit);
      if (d >= 0) {
        petGameDir = lit = d; petGameT = now;
        if (d != petSimon[petGameAux]) { petGamePhase = 3; petGameMark = now; }
        else if (++petGameAux >= petGameStep) { petGameScore++; petGamePhase = 2; petGameMark = now; }
      }
    } else if (now - petGameMark > 800) {
      if (petGamePhase == 3 || petGameStep >= 14) { petGameEnd(); return; }
      petGameStep++; petGamePhase = 0; petGameMark = now;
    }
    petDrawCat(UI_W / 2, 122, 50, petGamePhase == 2 ? 1 : (petGamePhase == 3 ? 2 : 0), lit == 2 ? -1 : (lit == 3 ? 1 : 0));
    static const uint8_t pc[4][3] = { {90,200,110}, {240,190,50}, {80,150,240}, {235,90,100} };
    for (int k = 0; k < 4; k++) {
      const uint16_t col = uiRGB(pc[k][0], pc[k][1], pc[k][2]);
      display.fillRoundRect(petPadX[k] - 24, petPadY[k] - 12, 48, 24, 8, lit == k ? col : uiP.panelHi);
      petArrow(petPadX[k], petPadY[k], k, lit == k ? 0xFFDF : col);
    }
    snprintf(b, sizeof(b), "%s %d", trL("круг", "round"), petGameStep);
    foot = petGamePhase == 0 ? trL("Запоминай...", "Watch...") : (petGamePhase == 1 ? trL("Повтори стрелками", "Repeat with arrows") : (petGamePhase == 2 ? trL("Верно!", "Right!") : trL("Ошибка!", "Wrong!")));
  }

  if (petGameId == 3) {                       // ---- рыбалка
    petFishStep(now, dt);
    if (petGameLives <= 0 || (long)(now - petFishEnd) >= 0) { petGameEnd(); return; }
    petFishDraw(now);
    snprintf(b, sizeof(b), "+%d  %s:%d  %lus", petGameScore, trL("жизни", "lives"), petGameLives, (petFishEnd - now) / 1000);
    foot = trL("ВНИЗ: ЗАБРОС  ВВЕРХ: ТЯНИ  </>: ЛОДКА", "DOWN: CAST  UP: REEL  </>: BOAT");
    petGameHud(b); uiFooter(foot); return;
  }

  uiText(14, 31, b, uiP.fg);
  uiFooter(foot);
}

static void petRunPick(uint8_t hit) {
  if (hit & PB_BK) { petMode = PM_HOME; return; }
  if (hit & PB_UP) petGameId = (petGameId + 3) % 4;
  if (hit & PB_DN) petGameId = (petGameId + 1) % 4;
  if (hit & PB_OK) { petGameStart(petGameId); return; }
  petHeaderDraw(trL("Во что играем?", "Pick a game"));
  const char* ru[4] = { "поймай лапой", "кто в норке?", "повтори стрелки", "улов на удочку" };
  const char* en[4] = { "catch it", "who is there?", "repeat arrows", "go fishing" };
  char b[32];
  for (int g = 0; g < 4; g++) {
    const int y = 27 + g * 32;
    const bool s = g == petGameId;
    uiCard(8, y, UI_W - 16, 29, s, uiP.accent);
    if (s) display.fillRoundRect(12, y + 5, 4, 19, 2, uiP.accent);
    const PetImg* gi[4] = { &petImgBall0, &petImgMouse, &petImgMemory, &petImgFishing };
    petImage(33, y + 14, *gi[g]);
    uiText2(52, y + 7, petGameName(g), s ? uiP.fg : uiP.dim);
    uiText(166, y + 5, trL(ru[g], en[g]), uiP.dim);
    snprintf(b, sizeof(b), "%s: %d", trL("рекорд", "best"), petRec[g]);
    uiText(166, y + 17, b, uiP.accent2);
  }
  uiFooter(trL("ВВЕРХ/ВНИЗ  ОК: ИГРАТЬ  НАЗАД", "UP/DOWN  OK: PLAY  BACK"));
}

static void petRunResult(uint8_t hit) {
  if (hit & PB_OK) { petMode = PM_PICK; return; }
  if (hit & PB_BK) { petMode = PM_HOME; return; }
  petHeaderDraw(petGameName(petGameId));
  display.fillRoundRect(6, 25, UI_W - 12, 128, 6, uiP.panel);
  petShowNeeds = false;
  petDrawCat(70, 140, 76, petGameScore > 2 ? 1 : 0, 0);
  petShowNeeds = true;
  char b[32];
  uiText2C(214, 40, petGameBest ? trL("РЕКОРД!", "NEW BEST!") : trL("Итог", "Result"), petGameBest ? uiP.warn : uiP.fg);
  snprintf(b, sizeof(b), "%d", petGameScore);
  uiTextBigC(214, 68, b, uiP.ok, 4);
  petSprite(178, 109, sprCoin, 13, 2);
  snprintf(b, sizeof(b), "+%d", petGameCoins);
  uiText2(208, 115, b, uiP.warn);
  uiFooter(trL("ОК: ЕЩЁ ИГРАТЬ   НАЗАД: ДОМОЙ", "OK: PLAY MORE   BACK: HOME"));
}

// ---------------------------------------------------------------- гардероб
static void petRunWard(uint8_t hit) {
  if (hit & PB_BK) { petMode = PM_HOME; petCareSave(); return; }
  if (hit & PB_UP) petWardRow = (petWardRow + 3) % 4;
  if (hit & PB_DN) petWardRow = (petWardRow + 1) % 4;
  if (hit & PB_LF) petWardSel[petWardRow] = (petWardSel[petWardRow] + petItemCount[petWardRow] - 1) % petItemCount[petWardRow];
  if (hit & PB_RT) petWardSel[petWardRow] = (petWardSel[petWardRow] + 1) % petItemCount[petWardRow];
  if (hit & PB_OK) {
    const int i = petShow[petWardRow][petWardSel[petWardRow]];
    const PetItem& it = petItems[petWardRow][i];
    if (petHas(petWardRow, i)) { *petSlot(petWardRow) = i; petSay(trL("Надето!", "Equipped!")); }
    else if (petLevel < it.lvl) petSay(trL("Мал уровень", "Level too low"));
    else if (petCoins >= it.price) {
      petCoins -= it.price; petOwned[petWardRow] |= 1UL << i; *petSlot(petWardRow) = i;
      petSay(trL("Куплено!", "Bought!"));
    } else petSay(trL("Мало монет: играй!", "Not enough coins"));
    petCareSave();
  }

  petHeaderDraw(trL("Гардероб", "Wardrobe"));
  char b[32];
  display.fillRoundRect(6, 25, 126, 128, 6, uiP.panel);
  display.fillRect(8, 134, 122, 17, uiP.panelHi);
  int keep[4];
  for (int r = 0; r < 4; r++) { keep[r] = *petSlot(r); *petSlot(r) = petShow[r][petWardSel[r]]; }     // примерка: только на время кадра
  petShowNeeds = false;
  petDrawCat(69, 144, 80, 0, 0);
  petShowNeeds = true;
  for (int r = 0; r < 4; r++) *petSlot(r) = keep[r];

  const char* cat[4] = { trL("ГОЛОВА", "HEAD"), trL("ОЧКИ", "EYES"), trL("ШЕЯ", "NECK"), trL("ОКРАС", "FUR") };
  for (int r = 0; r < 4; r++) {
    const int y = 25 + r * 29, i = petShow[r][petWardSel[r]];
    const PetItem& it = petItems[r][i];
    const bool s = r == petWardRow;
    uiCard(138, y, 176, 27, s, uiP.accent);
    uiText(146, y + 4, cat[r], s ? uiP.accent : uiP.dim);
    uint16_t sc = 0xFFDF;
    bool coin = false;
    if (*petSlot(r) == i)      { snprintf(b, sizeof(b), "%s", trL("надето", "on")); sc = uiRGB(110, 240, 140); }
    else if (petHas(r, i))     { snprintf(b, sizeof(b), "%s", trL("есть", "owned")); }
    else if (petLevel < it.lvl){ snprintf(b, sizeof(b), "%s %d", trL("с ур.", "lvl"), it.lvl); }
    else                       { snprintf(b, sizeof(b), "%d", it.price); sc = uiRGB(255, 214, 72); coin = true; }
    const int pw = uiTextW(b) + (coin ? 26 : 12);
    display.fillRoundRect(310 - pw, y + 2, pw, 13, 6, uiRGB(34, 28, 42));
    uiTextR(304, y + 5, b, sc);
    if (coin) petCoin(310 - pw + 10, y + 8);
    snprintf(b, sizeof(b), "< %s >", trL(it.ru, it.en));
    uiText(146, y + 16, b, s ? uiP.fg : uiP.dim);
  }
  if ((long)(petToastEnd - millis()) > 0) uiText(146, 143, petToast, uiP.warn);
  else { petCoin(152, 146); snprintf(b, sizeof(b), "%d", petCoins); uiText(163, 143, b, uiP.warn); }
  uiFooter(trL("СТРЕЛКИ: ВЫБОР  ОК: НАДЕТЬ  НАЗАД", "ARROWS: PICK  OK: WEAR  BACK"));
}

// ---------------------------------------------------------------- вход из loop()
void runPetMenu() {
  petShowNeeds = true;
  petAnimService();
  const unsigned long now = millis();
  static unsigned long lastFrame = 0, idleSince = 0, restT = 0, strokeT = 0;
  static uint8_t prev = 0xFF;
  if (now - lastFrame > 500) { petSleeping = false; petMode = PM_HOME; idleSince = restT = now; prev = 0xFF; }
  lastFrame = now;
  if (!petNameLoaded) petNameLoad();
  petCareLoad();

  if (petMode == PM_NAME) {
    const int ev = petKbStep();
    if (ev == PWKB_OK) petNameSave(petKb.text);
    if (ev == PWKB_OK || ev == PWKB_CANCEL) { petMode = PM_HOME; prev = 0xFF; idleSince = now; lastButtonPress = now; }
    else { petKbDraw(); return; }
  }

  const uint8_t held = petKeys();
  const uint8_t hit = held & ~prev;           // prev = 0xFF после входа: зажатая кнопка не считается
  prev = held;
  if (held) { idleSince = now; lastButtonPress = now; }

  static int lastMode = PM_HOME;
  const bool skip = lastMode != PM_HOME;      // только что вышли из под-экрана — это нажатие не считаем
  lastMode = petMode;

  uiRefreshPalette();
  if (petMode == PM_WASH)      petRunWash(now, held, hit);
  else if (petMode == PM_PLAY) petRunPlay(now, hit);
  else if (petMode == PM_PICK) petRunPick(hit);
  else if (petMode == PM_RESULT) petRunResult(hit);
  else if (petMode == PM_WARD) petRunWard(hit);
  if (petMode != PM_HOME) { lastMode = petMode; display.display(); return; }

  if (petLevel > petSeenLevel) {                 // награда за новые уровни
    const int bonus = (petLevel - petSeenLevel) * 5;
    petSeenLevel = petLevel; petCareReward(bonus);
    char m[48]; snprintf(m, sizeof(m), "%s %d! +%d", trL("Уровень", "Level"), petLevel, bonus);
    petSay(m);
  }

  if (petSleeping) {
    if (now - restT > 3000) { restT = now; petEnergy = min(100, petEnergy + 2); petRecalcMood(); }
  } else {
    restT = now;
    if (petEnergy < 40 && now - idleSince > 20000UL) petSleeping = true;
  }

  if (!skip && (hit & ~PB_DN)) {                  // «вниз» на главном экране ничего не делает
    if (petSleeping) {
      petSleeping = false;
      petCareSave();
      if (hit & PB_BK) { changeState(MAIN_MENU); return; }
    } else {
      if (hit & PB_BK) { petCareSave(); changeState(MAIN_MENU); return; }
      if (hit & PB_LF) petSel = (petSel + 5) % 6;
      if (hit & PB_RT) petSel = (petSel + 1) % 6;
      if ((hit & PB_UP) && !petIsMeowing()) {          // погладить: мяу и чуть радости
        petMeow();
        if (now - strokeT > 5000) { strokeT = now; petFun = min(100, petFun + 2); petRecalcMood(); }
      }
      if (hit & PB_OK) {
        switch (petSel) {
          case 0: petCareSave(); changeState(PET_FEED); return;
          case 1: petWashStart(); break;
          case 2: petMode = PM_PICK; break;
          case 3: petSleeping = true; break;
          case 4: petMode = PM_WARD; petWardRow = 0; for (int r = 0; r < 4; r++) { petWardSel[r] = 0; for (int k = 0; k < petItemCount[r]; k++) if (petShow[r][k] == *petSlot(r)) petWardSel[r] = k; } petToastEnd = 0; break;
          default: petKbOpen(petName, langRU); petMode = PM_NAME; return;
        }
      }
    }
  }
  lastMode = petMode;
  petDrawHome(now);
  display.display();
}
