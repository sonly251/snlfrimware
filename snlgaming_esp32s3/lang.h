#ifndef _snl_lang_h
#define _snl_lang_h
#include "st7789_display.h"

bool langRU = false;

// ---------- Кириллица 5x7 (бит 0 байта-столбца = верхняя строка глифа) ----------
static const uint8_t FM_CYR_UP[32][5] PROGMEM = {
  {0x7E,0x09,0x09,0x09,0x7E},  // А
  {0x7F,0x49,0x49,0x49,0x31},  // Б
  {0x7F,0x49,0x49,0x49,0x36},  // В
  {0x7F,0x01,0x01,0x01,0x01},  // Г
  {0x60,0x3E,0x21,0x3F,0x60},  // Д
  {0x7F,0x49,0x49,0x49,0x41},  // Е
  {0x63,0x14,0x7F,0x14,0x63},  // Ж
  {0x22,0x41,0x49,0x49,0x36},  // З
  {0x7F,0x10,0x08,0x04,0x7F},  // И
  {0x7E,0x21,0x12,0x09,0x7E},  // Й 
  {0x7F,0x08,0x14,0x22,0x41},  // К
  {0x60,0x1E,0x01,0x01,0x7F},  // Л
  {0x7F,0x02,0x0C,0x02,0x7F},  // М
  {0x7F,0x08,0x08,0x08,0x7F},  // Н
  {0x3E,0x41,0x41,0x41,0x3E},  // О
  {0x7F,0x01,0x01,0x01,0x7F},  // П
  {0x7F,0x09,0x09,0x09,0x06},  // Р
  {0x3E,0x41,0x41,0x41,0x22},  // С
  {0x01,0x01,0x7F,0x01,0x01},  // Т
  {0x27,0x48,0x48,0x48,0x3F},  // У
  {0x1C,0x22,0x7F,0x22,0x1C},  // Ф
  {0x63,0x14,0x08,0x14,0x63},  // Х
  {0x3F,0x20,0x20,0x3F,0x60},  // Ц
  {0x07,0x08,0x08,0x08,0x7F},  // Ч
  {0x7F,0x40,0x7F,0x40,0x7F},  // Ш
  {0x3F,0x20,0x3F,0x20,0x7F},  // Щ
  {0x01,0x7F,0x48,0x48,0x30},  // Ъ
  {0x7F,0x48,0x78,0x00,0x7F},  // Ы
  {0x7F,0x48,0x48,0x48,0x30},  // Ь
  {0x41,0x41,0x49,0x49,0x3E},  // Э
  {0x7F,0x08,0x3E,0x41,0x3E},  // Ю
  {0x46,0x29,0x19,0x09,0x7F},  // Я
};
static const uint8_t FM_CYR_LO[32][5] PROGMEM = {
  {0x20,0x54,0x54,0x54,0x78},  // а
  {0x3E,0x49,0x49,0x49,0x31},  // б
  {0x7C,0x54,0x54,0x54,0x28},  // в
  {0x7C,0x04,0x04,0x04,0x04},  // г
  {0xC0,0x78,0x44,0x7C,0xC0},  // д
  {0x38,0x54,0x54,0x54,0x18},  // е
  {0x6C,0x10,0x7C,0x10,0x6C},  // ж
  {0x44,0x54,0x54,0x54,0x28},  // з
  {0x7C,0x20,0x10,0x08,0x7C},  // и
  {0x7C,0x21,0x12,0x09,0x7C},  // й
  {0x7C,0x10,0x10,0x28,0x44},  // к
  {0x40,0x38,0x04,0x04,0x7C},  // л
  {0x7C,0x08,0x10,0x08,0x7C},  // м
  {0x7C,0x10,0x10,0x10,0x7C},  // н
  {0x38,0x44,0x44,0x44,0x38},  // о
  {0x7C,0x04,0x04,0x04,0x7C},  // п
  {0xFC,0x44,0x44,0x44,0x38},  // р
  {0x38,0x44,0x44,0x44,0x44},  // с
  {0x04,0x04,0x7C,0x04,0x04},  // т
  {0x1C,0xA0,0xA0,0xA0,0x7C},  // у
  {0x38,0x44,0xFF,0x44,0x38},  // ф
  {0x44,0x28,0x10,0x28,0x44},  // х
  {0x7C,0x40,0x40,0x7C,0xC0},  // ц
  {0x0C,0x10,0x10,0x10,0x7C},  // ч
  {0x7C,0x40,0x7C,0x40,0x7C},  // ш
  {0x7C,0x40,0x7C,0x40,0xFC},  // щ
  {0x04,0x7C,0x50,0x50,0x20},  // ъ
  {0x7C,0x50,0x70,0x00,0x7C},  // ы
  {0x7C,0x50,0x50,0x50,0x20},  // ь
  {0x44,0x44,0x54,0x54,0x38},  // э
  {0x7C,0x10,0x38,0x44,0x38},  // ю
  {0x48,0x34,0x14,0x14,0x7C},  // я
};
static const uint8_t FM_CYR_YO_UP[5] PROGMEM = {0x7E,0x4B,0x4A,0x4B,0x42};   // Ё
static const uint8_t FM_CYR_YO_LO[5] PROGMEM = {0x38,0x55,0x54,0x55,0x18};   // ё

// ---------- Словарь переводов (английский -> русский) ----------
struct TrEntry { const char* en; const char* ru; };
static const TrEntry TR_TABLE[] = {
  // --- главное меню ---
  {"< GAMES >", "< ИГРЫ >"}, {"< SETTINGS >", "< НАСТРОЙКИ >"},
  {"< APPS >", "< ПРИЛОЖЕНИЯ >"}, {"< PET >", "< ПИТОМЕЦ >"},
  {"< RUBIK CUBE >", "< КУБИК РУБИКА >"}, {"RUBIK CUBE", "КУБИК РУБИКА"}, {"< UTILITIES >", "< УТИЛИТЫ >"}, {"< ENTERTAINMENT >", "< РАЗВЛЕЧЕНИЯ >"},
  {"< INTERFACE >", "< ИНТЕРФЕЙС >"}, {"< WIFI >", "< ВАЙ-ФАЙ >"},
  {"UTILITIES", "УТИЛИТЫ"}, {"ENTERTAINMENT", "РАЗВЛЕЧЕНИЯ"}, {"INTERFACE", "ИНТЕРФЕЙС"},

  // --- меню приложений ---
  {"< STOPWATCH >", "< СЕКУНДОМЕР >"}, {" < FLASHLIGHT > ", " < ФОНАРИК > "},
  {"< CALCULATOR >", "< КАЛЬКУЛЯТОР >"}, {"< RANDOM GENERATOR >", "< ГЕНЕРАТОР ЧИСЕЛ >"},
  {"< COMMAND LINE >", "< КОМ. СТРОКА >"}, {"< SOUNDPAD >", "< САУНДПАД >"},
  {"< DENDY >", "< ДЕНДИ >"}, {"DENDY", "ДЕНДИ"},
  {"< USB DRIVE >", "< ФЛЕШКА >"}, {"RENAME", "ИМЯ"}, {"< NOTEPAD >", "< БЛОКНОТ >"}, {"< ALARM >", "< БУДИЛЬНИК >"}, {"< WALLPAPER >", "< ОБОИ >"}, {"USB DRIVE", "ФЛЕШКА"}, {"SAFE TO EXIT", "МОЖНО ВЫХОДИТЬ"},
  {"CONNECT CABLE TO PC", "ПОДКЛЮЧИ КАБЕЛЬ К ПК"}, {"EJECT ON PC FIRST", "СНАЧАЛА ИЗВЛЕКИ НА ПК"},
  {"WRITING...", "ИДЁТ ЗАПИСЬ..."}, {"BACK AGAIN TO EXIT", "BACK ЕЩЁ РАЗ - ВЫЙТИ"}, {"NEEDS USB-OTG BUILD", "НУЖНА СБОРКА USB-OTG"},
  {"< MP3 PLAYER >", "< MP3 ПЛЕЕР >"}, {"< 3D RENDER >", "< 3D РЕНДЕР >"},
  {"< CLOCK >", "< ЧАСЫ >"}, {"< JOYSTICK >", "< ДЖОЙСТИК >"},
  {"< WEATHER >", "< ПОГОДА >"},
  {"< FILES >", "< ФАЙЛЫ >"}, {"< PAINT >", "< РИСОВАЛКА >"},

  // --- меню игр ---
  {"< SNAKE >", "< ЗМЕЙКА >"}, {"< PONG >", "< ПОНГ >"}, {"< CITY DRIVE >", "< ГОРОД >"},
  {"< DINO >", "< ДИНО >"}, {"< APPLE DASH >", "< ЯБЛОЧКО >"},
  {"< FLAPPY BIRD >", "< ФЛЭППИ БЁРД >"}, {"< ARKANOID >", "< АРКАНОИД >"},
  {"< TANKS >", "< ТАНКИ >"}, {"< TETRIS >", "< ТЕТРИС >"}, {"< DOOM >", "< ДУМ >"}, {"< PACMAN ARCADE >", "< ПАКМАН АРКАДА >"},
  {"< FREERIDE >", "< ФРИРАЙД >"}, {"< PACMAN >", "< ПАКМАН >"}, {"< TOWER >", "< БАШНЯ >"}, {"< MARIO >", "< МАРИО >"},

  // --- меню настроек ---
  {"< RECORDS >", "< РЕКОРДЫ >"}, {"< THEME >", "< ТЕМА >"}, {"< CODE >", "< КОД >"},
  {"< ABOUT >", "< О ПРОШИВКЕ >"}, {"< BOOT MUSIC >", "< МУЗЫКА ЗАГРУЗКИ >"},
  {"< BOOT SPEED >", "< ВРЕМЯ ЗАГРУЗКИ >"}, {"< BOOT LOGO >", "< ЛОГО ЗАГРУЗКИ >"},
  {"< BRIGHTNESS >", "< ЯРКОСТЬ >"}, {"< WEB INTERFACE >", "< ВЕБ-ИНТЕРФЕЙС >"},
  {"< LANGUAGE: EN >", "< ЯЗЫК: ENGLISH >"}, {"< LANGUAGE: RU >", "< ЯЗЫК: РУССКИЙ >"},
  {"< SCREENSAVER >", "< ЗАСТАВКА >"}, {"< STYLE >", "< СТИЛЬ >"},
  {"STYLE", "СТИЛЬ"}, {"GRID", "СЕТКА"}, {"< CUSTOM THEME >", "< СВОЯ ТЕМА >"}, {"CUSTOM THEME", "СВОЯ ТЕМА"},
  {"CUSTOM: ON", "СВОЯ: ВКЛ"}, {"CUSTOM: OFF", "СВОЯ: ВЫКЛ"}, {"FROM PRESET", "ИЗ ГОТОВОЙ"}, {"BACKGROUND", "ФОН"}, {"TEXT", "ТЕКСТ"}, {"ACCENT", "АКЦЕНТ"},
  {"CURSOR", "КУРСОР"}, {"ICONS", "ИКОНКИ"}, {"PANELS", "ПАНЕЛИ"}, {"SECONDARY", "ВТОР. ТЕКСТ"}, {"LINES", "ЛИНИИ"}, {"HUE", "ТОН"}, {"SAT", "НАС"}, {"VAL", "ЯРК"},
  {"OK: SAVE  BACK: CANCEL", "OK: СОХР  НАЗАД: ОТМЕНА"}, {"CAROUSEL", "КАРУСЕЛЬ"}, {"LIST", "СПИСОК"}, {"SIDEBAR", "БОКОВОЕ"}, {"WINDOWS 95", "WINDOWS 95"},
  {"SEL:SET  BACK:CANCEL", "ОК:ВЫБОР НАЗ:ОТМЕНА"},
  {"EXTRACT ZIP?", "РАСПАКОВАТЬ ZIP?"}, {"INTO A NEW FOLDER", "В НОВУЮ ПАПКУ"},
  {"UNZIPPING...", "РАСПАКОВКА..."}, {"UNZIPPED", "РАСПАКОВАНО"}, {"UNZIP FAILED", "ОШИБКА РАСПАКОВКИ"},
  {"BAD ZIP", "ПОВРЕЖДЁН ZIP"}, {"NO MEMORY", "НЕТ ПАМЯТИ"}, {"EMPTY ZIP", "ZIP ПУСТОЙ"},
  {"SCREENSAVER", "ЗАСТАВКА"}, {"IDLE TIME:", "БЕЗДЕЙСТВИЕ:"}, {" s", " с"}, {" min", " мин"},

  // --- питомец ---
  {"HUNGER:", "ГОЛОД:"}, {"MOOD:", "НАСТР:"}, {"HAPPY", "СЧАСТЛИВЫЙ"}, {"SAD", "ГРУСТНЫЙ"},
  {"FINE", "ХОРОШО"}, {"LEVEL:", "УРОВЕНЬ:"}, {"LVL:", "УР:"}, {"MAX", "МАКС"},
  {"...HAPPY!", "...УРА!"}, {"...FEED ME!", "...ПОКОРМИ!"}, {" ...HELLO!", " ...ПРИВЕТ!"},
  {"MEOW", "МЯУ!"}, {"FED:", "СЫТ:"}, {"NO meow.wav", "НЕТ meow.wav"},
  {"OK:FEED  UP:MEOW  BACK", "ОК:КОРМ  ВВЕРХ:МЯУ  НАЗ"},
  {"CAUGHT", "ПОЙМАЛ"}, {"CATCH HEARTS!", "ЛОВИ СЕРДЦА!"}, {"PET: ", "ПИТОМЕЦ: "},

  // --- экран GAME OVER (заголовок печатается размером 2: максимум 10 символов) ---
  {"GAME OVER", "КОНЕЦ ИГРЫ"}, {"Game: ", "Игра: "}, {"Score: ", "Счёт: "},
  {"BACK: Skip", "НАЗАД: Пропуск"},

  // --- названия игр (для экрана GAME OVER) ---
  {"SNAKE", "ЗМЕЙКА"}, {"PONG", "ПОНГ"}, {"CITY", "ГОРОД"}, {"DINO", "ДИНО"},
  {"APPLE DASH", "ЯБЛОЧКО"}, {"PLATFORM", "ПЛАТФОРМА"}, {"FLAPPY", "ФЛЭППИ"}, {"ARKANOID", "АРКАНОИД"},
  {"TANKS", "ТАНКИ"}, {"TETRIS", "ТЕТРИС"}, {"DOOM", "ДУМ"}, {"FREERIDE", "ФРИРАЙД"}, {"PACMAN", "ПАКМАН"}, {"TOWER", "БАШНЯ"}, {"MARIO", "МАРИО"},

  // --- тема / рекорды ---
  {"THEME", "ТЕМА"}, {"MODE: ", "РЕЖИМ: "}, {"WHITE", "СВЕТЛАЯ"}, {"DARK", "ТЁМНАЯ"},
  {"RECORDS", "РЕКОРДЫ"},
  {"SNAKE:    ", "ЗМЕЙКА:   "}, {"PONG:     ", "ПОНГ:     "}, {"RACER:    ", "ГОНКИ:    "},
  {"DINO:     ", "ДИНО:     "}, {"PLATFORM: ", "ПЛАТФОРМА:"}, {"FLAPPY:   ", "ФЛЭППИ:   "},
  {"ARKANOID: ", "АРКАНОИД: "}, {"TANKS:    ", "ТАНКИ:    "}, {"TETRIS:   ", "ТЕТРИС:   "},
  {"DOOM ", "ДУМ"}  ,     {"FREERIDE: ", "ФРИРАЙД:  "}, {"PACMAN:   ", "ПАКМАН:   "}, {"TOWER:    ", "БАШНЯ:    "},
  {"BEST ", "РЕК "}, {"PERFECT!", "ИДЕАЛЬНО!"},
  {"WORLD", "МИР"}, {"COURSE CLEAR!", "УРОВЕНЬ ПРОЙДЕН!"}, {"YOU WIN!", "ПОБЕДА!"},

  // --- джойстик ---
  {"JOYSTICK", "ДЖОЙСТИК"}, {"CONNECTED", "ПОДКЛЮЧЕН"}, {"WAITING", "ОЖИДАНИЕ"},
  {"BACK", "НАЗ"},

  // --- генератор случайных чисел ---
  {"RANDOM GENERATOR", "ГЕНЕРАТОР ЧИСЕЛ"}, {"EDITING MIN VALUE", "ПРАВКА МИНИМУМА"},
  {"EDITING MAX VALUE", "ПРАВКА МАКСИМУМА"}, {"MIN: ", "МИН: "}, {"MAX: ", "МАКС: "},
  {"RESULT: ", "РЕЗУЛЬТАТ: "},
  {"SEL:GEN  LEFT:SWITCH  UP/DN:CHANGE", "ОК:ГЕН  ЛЕВО:СМЕНА"},

  // --- калькулятор / секундомер / о прошивке ---
  {"CALCULATOR", "КАЛЬКУЛЯТОР"}, {"RES: ", "РЕЗ: "},
  {"SEL:START/STOP", "ОК:СТАРТ/СТОП"}, {"UP:RESET", "ВВЕРХ:СБРОС"},
  {"Created: 13.04.26", "Создано: 13.04.26"}, {"by Sonly251", "автор Sonly251"},

  // --- игры: строка состояния ---
  {"SCORE:", "СЧЁТ:"}, {"SCORE: ", "СЧЁТ: "}, {"LIVES:", "ЖИЗНИ:"}, {"WAVE:", "ВОЛ:"},
  {"WAVE", "ВОЛНА"}, {"GET READY!", "К БОЮ!"}, {"Lv:", "Ур:"}, {"NEXT:", "СЛЕД:"},
  {"LEVEL OK!", "ПРОЙДЕНО!"}, {"Next level...", "След. уровень..."},
  {"ARKANOID: LEVEL", "АРКАНОИД: УРОВЕНЬ"}, {"NO SD: CLASSIC ONLY", "НЕТ SD: КЛАССИКА"},
  {"LEVELS ON SD: ", "УРОВНЕЙ НА SD: "}, {"LOAD ERROR", "ОШИБКА ЗАГРУЗКИ"},
  {"BACKFLIP", "БЭКФЛИП"}, {"FRONTFLIP", "ФРОНТФЛИП"},
  {"READY!", "ГОТОВ?"}, {"LEVEL ", "УРОВЕНЬ "},

  // --- пауза ---
  {"PAUSED", "ПАУЗА."}, {"SEL:RESUME", "ОК:ДАЛЬШЕ"}, {"BACK:EXIT", "НАЗ:ВЫХОД"},

  // --- командная строка ---
  {"COMMAND RESULT", "РЕЗУЛЬТАТ КОМАНДЫ"}, {"UP/DN scroll  BACK", "ВВЕРХ/ВНИЗ  НАЗАД"},
  {"BACK: Return", "НАЗАД: Вернуться"},

  // --- веб-пульт ---
  {"WEB REMOTE", "ВЕБ-ПУЛЬТ"}, {"ON", "ВКЛ"}, {"OFF", "ВЫКЛ"}, {"Pass: ", "Пароль: "},
  {"Open in browser:", "Открой в браузере:"}, {"Remote is stopped.", "Пульт остановлен."},
  {"Screen + buttons in", "Экран и кнопки в"}, {"your browser.", "твоём браузере."},
  {"SELECT:stop BACK:exit", "ОК:стоп НАЗАД:выход"}, {"SELECT:run BACK:exit", "ОК:старт НАЗАД:выход"},

  // --- звуки ---
  {"SOUNDPAD", "ЗВУКИ"}, {"COIN", "МОНЕТА"}, {"BEEP", "ПИСК"}, {"LASER", "ЛАЗЕР"},
  {"EXPLODE", "ВЗРЫВ"}, {"POWERUP", "БОНУС"}, {"ERROR", "ОШИБКА"}, {"BOING", "ПРУЖИНА"},
  {"VICTORY", "ПОБЕДА"},

  // --- время загрузки / яркость ---
  {"BOOT SPEED", "ВРЕМЯ ЗАГРУЗКИ"}, {"boot time", "время загрузки"},
  {"UP/DOWN: CHANGE", "ВВЕРХ/ВНИЗ: ИЗМЕН."}, {"SEL:SAVE BACK:CANCEL", "ОК:СОХР НАЗ:ОТМЕНА"},
  {"BRIGHTNESS", "ЯРКОСТЬ"},

  {"UP/DOWN:CHANGE  OK:SAVE", "ВВЕРХ/ВНИЗ:ЗНАЧ.  ОК:СОХР"}, {"OK:SET  BACK:CANCEL", "ОК:ВЫБРАТЬ  НАЗ:ОТМЕНА"},
  {"OK:START/STOP  UP:RESET", "ОК:СТАРТ/СТОП  ВВ:СБРОС"}, {"UP/DOWN:PAGE", "ВВЕРХ/ВНИЗ:СТРАНИЦА"},
  {"OK:GEN <:SWITCH UP/DN:VAL", "ОК:ГЕН <:МИН/МАКС ВВ/ВН"}, {"UP/DN:SELECT  OK:PLAY", "ВВ/ВН:ВЫБОР  ОК:ИГРАТЬ"},
  {"RUNNING", "ИДЁТ"}, {"STOPPED", "СТОП"}, {"MIN", "МИН"}, {"MAX", "МАКС"}, {"OK:PAUSE", "ОК:ПАУЗА"}, {"OK:SCROLL", "ОК:ПРОКРУТКА"},
  {"L/R:SHAPE UP/DN:SPEED", "L/R:ФОРМА UP/DN:СКОР."}, {"CODE", "КОД"},
  {"OK:FEED  BACK:EXIT", "ОК:КОРМИТЬ  НАЗ:ВЫХОД"},
  // --- MP3 / громкость ---
  {"MP3 PLAYER", "MP3 ПЛЕЕР"}, {"SCANNING SD...", "ПОИСК НА SD..."}, {"NO TRACK PLAYING", "НЕТ ТРЕКА"},
  {"NO MP3 FILES", "НЕТ MP3-ФАЙЛОВ"}, {"BACK: OPEN LIST", "НАЗАД: СПИСОК"}, {"PUT MP3 IN /music", "ПОЛОЖИТЕ MP3 В /music"},
  {"UNKNOWN ARTIST", "АВТОР НЕИЗВЕСТЕН"}, {"STOPPED", "ОСТАНОВЛЕНО"}, {"REPEAT ALL", "ВСЕ ПО КРУГУ"},
  {"REPEAT ONE", "ОДИН ТРЕК"}, {"SHUFFLE", "ПЕРЕМЕШАТЬ"}, {"TRACKS", "ТРЕКИ"},
  {"OK:PLAY/PAUSE BACK:LIST", "ОК:ПУСК/ПАУЗА НАЗ:СПИСОК"}, {"<>:TRACK  UP/DN:VOLUME", "<>:ТРЕК  ВВ/ВН:ГРОМК."},
  {"HOLD OK: STOP", "УДЕРЖ. ОК: СТОП"}, {"OK:PLAY <>:MODE BACK:EXIT", "ОК:ИГРАТЬ <>:РЕЖИМ НАЗ:ВЫХОД"},
  {"OK:RESCAN  BACK:EXIT", "ОК:ПОИСК  НАЗ:ВЫХОД"}, {"OK: RESCAN", "ОК: ИСКАТЬ СНОВА"},
  {"VOLUME", "ГРОМКОСТЬ"}, {"SOUNDS", "ЗВУКИ"}, {"SOUND", "ЗВУК"}, {"<>:ADJUST BACK:SAVE", "<>:ГРОМК. НАЗ:СОХР."}, {"MUSIC", "МУЗЫКА"},
  {"<>:ADJUST UP/DN:ROW BACK:SAVE", "<>:ЗНАЧ. ВВ/ВН:СТРОКА НАЗ:ОК"},
  {"OK:RESUME", "ОК:ДАЛЬШЕ"},

  // --- 3D ---
  {"CUBE", "КУБ"}, {"PYRAMID", "ПИРАМИДА"}, {"RECT", "ПРЯМОУГОЛЬНИК"}, {"SPD:", "СКР:"},
  {"L/R:SHAPE UP/DN:SPEED", "L/R:ФОРМА UP/DN:СКОР."},

  // --- часы / Wi-Fi ---
  {"SELECT CITY", "ВЫБОР ГОРОДА"}, {"WiFi: OFFLINE", "WiFi: НЕТ СЕТИ"},
  {"CONNECT WiFi", "ПОДКЛЮЧИ WiFi"}, {"UP: CITY  BACK: EXIT", "ВВЕРХ:ГОРОД НАЗ:ВЫХ"},
  {"SYNC...", "СИНХР..."}, {"Connecting", "Подключение"}, {"SELECT WIFI", "ВЫБОР СЕТИ"},
  {"NO NETWORKS", "НЕТ СЕТЕЙ"}, {"SAVED NETWORKS", "СОХРАНЁННЫЕ СЕТИ"},
  {"NO SAVED WIFI", "НЕТ СОХРАНЁННЫХ"}, {"PASS: ", "ПАРОЛЬ: "},
  {"JOIN SAVED WIFI", "К СОХРАНЁННЫМ"}, {"ADD NETWORK", "ДОБАВИТЬ СЕТЬ"},
  {"DISABLE WIFI", "ВЫКЛЮЧИТЬ WIFI"}, 
  {"NO WIFI CONNECTION", "НЕТ ПОДКЛЮЧЕНИЯ"}, {"SERVER UNREACHABLE", "СЕРВЕР НЕДОСТУПЕН"}, {"NO DATA", "НЕТ ДАННЫХ"},
  {"OK: AGAIN   BACK", "OK: ЕЩЁ РАЗ  НАЗАД"}, {"BACK: STOP", "НАЗАД: СТОП"}, {"WiFi disabled.", "WiFi выключен."},
  {"Connected", "Подключено"}, {"Connection failed.", "Ошибка подключения."},
  {"Check password.", "Проверь пароль."},

  // --- погода ---
  {"LOADING...", "ЗАГРУЗКА..."}, {"NO DATA", "НЕТ ДАННЫХ"}, {"FEELS ", "ОЩУЩ. "},
  {"NOVOSIBIRSK", "НОВОСИБИРСК"}, {"MOSCOW", "МОСКВА"}, {"LONDON", "ЛОНДОН"},
  {"NEW YORK", "НЬЮ-ЙОРК"}, {"TOKYO", "ТОКИО"}, {"DUBAI", "ДУБАЙ"},
  {"BEIJING", "ПЕКИН"}, {"LOS ANGELES", "ЛОС-АНДЖЕЛЕС"},

  // --- boot-логотип ---
  {"READING SD...", "ЧТЕНИЕ SD..."}, {"NOW: ", "СЕЙЧАС: "}, {"NO SD CARD", "НЕТ SD-КАРТЫ"},
  {"BACK: EXIT", "НАЗАД: ВЫХОД"}, {"NO PICTURES IN", "НЕТ КАРТИНОК В"},
  {"DRAW SOME IN PAINT", "НАРИСУЙ В РИСОВАНИИ"}, {"SEL:SET  RIGHT:VIEW", "ОК:ВЫБОР  ПРАВО:ВИД"},
  {"READ ERROR", "ОШИБКА ЧТЕНИЯ"}, {"USE DEFAULT LOGO?", "СТАНДАРТНЫЙ ЛОГО?"},
  {"SELECT: YES", "ВЫБОР: ДА"}, {"BACK:   NO", "НАЗАД:  НЕТ"},
  {"CHOOSE FROM SD", "ВЫБРАТЬ С SD"}, {"RESET TO DEFAULT", "СБРОС НА СТАНДАРТ"},

  // --- рисовалка ---
  {"PAINT  ", "РИСОВАЛКА"}, {"SD-OK", "SD-ОК"}, {"NO SD", "НЕТ SD"},
  {"SEL:SAVE UP:HIDE BACK", "ОК:СОХР UP:СКРЫТЬ НАЗ"}, {"SAVED", "СОХР."}, {"SAVE ERR", "ОШИБКА"},

  // --- проводник (в строке помещается не больше 20 символов) ---
  {"  (NO SD CARD)", "  (НЕТ SD-КАРТЫ)"}, {"  (EMPTY)", "  (ПУСТО)"},
  {"TOO MANY FILES", "СЛИШКОМ МНОГО ФАЙЛОВ"}, {"BACK: CANCEL", "НАЗАД: ОТМЕНА"},
  {"DELETE FOLDER?", "УДАЛИТЬ ПАПКУ?"}, {"DELETE FILE?", "УДАЛИТЬ ФАЙЛ?"},
  {"WITH ALL CONTENTS!", "ВМЕСТЕ С СОДЕРЖИМЫМ!"}, {"INFO", "ИНФО"}, {"(EMPTY FILE)", "(ПУСТОЙ ФАЙЛ)"},
  {"FILES", "ФАЙЛЫ"}, {"SELECT: RETRY", "ВЫБОР: ПОВТОР"}, {"BACK:   EXIT", "НАЗАД:  ВЫХОД"},
  {"WI-FI UPLOAD", "ЗАГРУЗКА ПО WI-FI"}, {"WAITING...", "ОЖИДАНИЕ..."}, {"BACK: STOP", "НАЗАД: СТОП"},
  {"OPEN", "ОТКРЫТЬ"}, {"DELETE", "УДАЛИТЬ"}, {"DELETED", "УДАЛЕНО"},
  {"DELETE FAILED", "ОШИБКА УДАЛЕНИЯ"},
  {"COPY", "КОПИРОВАТЬ"}, {"MOVE", "ПЕРЕНЕСТИ"}, 
  {"+ PASTE", "+ ВСТАВИТЬ"}, {"UPLOAD", "ЗАГРУЗИТЬ"}, {"PASTE", "ВСТАВИТЬ"}, 
  {"COPYING...", "КОПИРОВАНИЕ..."}, {"MOVING...", "ПЕРЕНОС..."},
  {"COPIED", "СКОПИРОВАНО"}, {"MOVED", "ПЕРЕНЕСЕНО"}, 
  {"COPY FAILED", "ОШИБКА КОПИРОВАНИЯ"}, {"MOVE FAILED", "ОШИБКА ПЕРЕНОСА"},
  {"CANCELLED", "ОТМЕНЕНО"},
  {"PICK FOLDER > PASTE", "ПАПКА > ВСТАВИТЬ"}, {"CLIPBOARD CLEARED", "БУФЕР ОЧИЩЕН"},
  {"SAME FOLDER", "ТА ЖЕ ПАПКА"}, {"INTO ITSELF", "ПАПКА В СЕБЯ НЕЛЬЗЯ"},
  {"NAME EXISTS", "ИМЯ ЗАНЯТО"}, 
  {"SOURCE GONE", "ФАЙЛ ИСЧЕЗ"}, {"READ-ONLY", "ТОЛЬКО ЧТЕНИЕ"},

  // --- прошивка (fwupdate.h) ---
  {"< FIRMWARE >", "< ПРОШИВКА >"}, {"FIRMWARE", "ПРОШИВКА"},
  {"INSTALL FROM SD", "УСТАНОВИТЬ С SD"}, {"BACKUP CURRENT", "СОХРАНИТЬ КОПИЮ"},
  {"SWITCH FIRMWARE", "СМЕНИТЬ ПРОШИВКУ"}, {"SLOT INFO", "СЛОТЫ ПРОШИВКИ"},
  {"RUNNING:", "РАБОТАЕТ:"}, {"RUNNING", "РАБОТАЕТ"}, {"READY", "ГОТОВА"}, {"EMPTY", "ПУСТО"}, {"NEXT", "СЛЕДУЮЩАЯ"},
  {"SELECT FIRMWARE", "ВЫБОР ПРОШИВКИ"},
  {"NO .BIN IN /firmware", "НЕТ .BIN В /firmware"},
  {"PUT .BIN THERE OR", "ПОЛОЖИТЕ .BIN ТУДА"}, {"OPEN IT IN FILES", "ИЛИ ОТКРОЙТЕ В ФАЙЛАХ"},
  {"BACK: MENU", "НАЗАД: МЕНЮ"}, {"BACK: LATER", "НАЗАД: ПОЗЖЕ"},
  {"INSTALL FIRMWARE", "УСТАНОВКА ПРОШИВКИ"}, {"SIZE:", "РАЗМЕР:"}, {"SLOT:", "СЛОТ:"},
  {"SAME AS CURRENT FW", "ТАКАЯ ЖЕ, КАК ТЕКУЩАЯ"}, {"IMAGE CHECK: OK", "ПРОВЕРКА ОБРАЗА: OK"},
  {"SELECT: INSTALL", "ВЫБОР: УСТАНОВИТЬ"}, {"SELECT: REBOOT NOW", "ВЫБОР: ПЕРЕЗАГРУЗКА"},
  {"SELECT: BOOT IT", "ВЫБОР: ЗАПУСК"},
  {"CHECKING FILE", "ПРОВЕРКА ФАЙЛА"}, {"CHECKING SLOT", "ПРОВЕРКА СЛОТА"},
  {"INSTALLING", "УСТАНОВКА"}, {"BACKUP", "КОПИЯ"}, {"DO NOT POWER OFF!", "НЕ ВЫКЛЮЧАЙТЕ!"},
  {"INSTALLED OK!", "УСТАНОВЛЕНО!"}, {"BACKUP SAVED:", "КОПИЯ СОХРАНЕНА:"}, {"IN /firmware", "В /firmware"},
  {"FAILED:", "ОШИБКА:"}, {"OLD FIRMWARE IS SAFE", "СТАРАЯ ПРОШИВКА ЦЕЛА"}, {"REBOOTING...", "ПЕРЕЗАГРУЗКА..."},
  {"(UNKNOWN)", "(НЕИЗВЕСТНО)"}, {"OTHER SLOT:", "ДРУГОЙ СЛОТ:"},
  {"ONLY ONE FW SLOT", "ТОЛЬКО ОДИН СЛОТ"}, {"FLASH VIA USB WITH", "ПРОШЕЙТЕ ПО USB С"},
  {"NOT A FIRMWARE FILE", "ЭТО НЕ ПРОШИВКА"}, {"USE .INO.BIN FILE", "НУЖЕН ФАЙЛ .INO.BIN"},
  {"NOT FOR ESP32", "НЕ ДЛЯ ESP32"}, {"NOT AN APP IMAGE", "НЕ ОБРАЗ ПРОГРАММЫ"}, {"FILE IS TRUNCATED", "ФАЙЛ ОБРЕЗАН"},
  {"TOO BIG FOR SLOT", "НЕ ВЛЕЗАЕТ В СЛОТ"}, {"BAD CHECKSUM", "ОШИБКА КОНТР. СУММЫ"}, {"BAD SHA-256", "ОШИБКА SHA-256"},
  {"NO 2ND FW SLOT", "НЕТ 2-ГО СЛОТА"}, {"SLOT IS EMPTY", "СЛОТ ПУСТ"},
  // --- SD GAMES (CHIP-8 / SUPER-CHIP с SD-карты) ---
  {"< SD GAMES >", "< ИГРЫ С SD >"}, {"SD GAMES", "ИГРЫ С SD"},
  {"NO /games/*.ch8", "НЕТ /games/*.ch8"}, {"GAMES ON SD: ", "ИГР НА SD: "}, {"GAMES: ", "ИГР: "},
  {"FILE TOO BIG", "ФАЙЛ СЛИШКОМ БОЛЬШОЙ"},
  {"RESUME", "ПРОДОЛЖИТЬ"}, {"KEYS", "КЛАВИШИ"}, {"SPEED: ", "СКОРОСТЬ: "}, {"SOUND: ", "ЗВУК: "},
  {"RESET", "СБРОС"}, {"EXIT", "ВЫХОД"}, {"CLASSIC", "КЛАССИКА"}, {"MODERN", "НОВЫЙ"},
  {"PRESET: ", "ШАБЛОН: "}, {"NUMPAD", "ЦИФРЫ"}, {"CUSTOM", "СВОИ"},
  {"UP", "ВВЕРХ"}, {"DOWN", "ВНИЗ"}, {"LEFT", "ВЛЕВО"}, {"RIGHT", "ВПРАВО"}, {"SELECT", "ОК"},
  {"EXIT...", "ВЫХОД..."}, {"AUTO", "АВТО"},
  {"PROGRAM ENDED", "ПРОГРАММА ЗАВЕРШЕНА"}, {"STACK ERROR", "ОШИБКА СТЕКА"},
  // --- погода / проводник / логотип загрузки (160x80) ---
  {"<>:PAGE UP:CITY OK:SYNC", "<>:СТР ВВ:ГОРОД ОК:ОБН"}, {"OK:SELECT  BACK:CLOSE", "ОК:ВЫБОР  НАЗ:ЗАКРЫТЬ"},
  {"CONVERTING...", "КОНВЕРТАЦИЯ..."}, {"OK:SET  >:VIEW", "ОК:ВЫБОР  >:ВИД"},
  {"NOT A BMP", "ЭТО НЕ BMP"}, {"BMP UNSUPPORTED", "BMP НЕ ПОДДЕРЖАН"}, {"LOGO SET", "ЛОГО УСТАНОВЛЕНО"},
  {"COPY FAILED", "ОШИБКА КОПИРОВАНИЯ"}, {"DEFAULT ACTIVE", "СТАНДАРТНЫЙ ЛОГО"},
  {"OR PUT .BMP PHOTOS", "ИЛИ ПОЛОЖИТЕ .BMP"}, {"FILES: SD /pictures", "ФАЙЛЫ: SD /pictures"},
  {"CANT OPEN", "НЕ ОТКРЫТЬ"}, {"READ ERROR", "ОШИБКА ЧТЕНИЯ"},
  // --- экраны Wi-Fi / часы / CMD / веб-пульт / Paint / прошивка / SD GAMES (родной вид 160x80) ---
  {"OK: SELECT   BACK", "OK: ВЫБОР   НАЗАД"}, {"OK: WIFI  UP: CITY  BACK", "OK: WIFI  ВВЕРХ: ГОРОД"},
  {"UP: CITY   BACK: EXIT", "ВВЕРХ: ГОРОД  НАЗАД"}, {"OK: MENU", "OK: МЕНЮ"},
  {"UP/DN: SCROLL   BACK", "ВВЕРХ/ВНИЗ   НАЗАД"}, {"BACK: RETURN", "НАЗАД: ВОЗВРАТ"},
  {"OK: STOP   BACK: EXIT", "OK: СТОП  НАЗАД: ВЫХОД"}, {"OK: RUN   BACK: EXIT", "OK: ПУСК  НАЗАД: ВЫХОД"},
  {"OK:SAVE  UP:HIDE  BACK", "OK:СОХР  ВВЕРХ:ВИД  НАЗАД"}, {"SD OK", "SD ОК"},
  {"OK: PLAY   BACK: EXIT", "OK: ИГРА  НАЗАД: ВЫХОД"}, {"OK: SELECT   BACK: MENU", "OK: ВЫБОР  НАЗАД: МЕНЮ"},
  {"OK: INSTALL   BACK: CANCEL", "OK: УСТАНОВИТЬ  НАЗАД"}, {"OK: REBOOT NOW   BACK: LATER", "OK: ПЕРЕЗАГРУЗКА  НАЗАД"},
  {"REBOOT TO RUN IT", "ПЕРЕЗАГРУЗИТЕ ДЛЯ ЗАПУСКА"}, {"OK: BOOT IT   BACK: CANCEL", "OK: ЗАПУСК  НАЗАД: ОТМЕНА"},
  {"OK: SELECT   BACK: PLAY", "OK: ВЫБОР  НАЗАД: ИГРА"},
  {"PRESET", "ШАБЛОН"}, {"SPEED", "СКОРОСТЬ"}, {"MODE", "РЕЖИМ"}, {"SOUND", "ЗВУК"},
  {"OR OPEN .BIN IN FILES", "ИЛИ .BIN ЧЕРЕЗ ФАЙЛЫ"}, {"FLASH WITH partitions.csv", "ПРОШЕЙТЕ С partitions.csv"},
  {"Pass:", "Пароль:"}, {"PAINT", "РИСОВАЛКА"}, {"WIFI", "WI-FI"}, {"OTHER SLOT: ", "ДРУГОЙ СЛОТ: "},
  // --- пароль устройства ---
  {"< PASSWORD >", "< ПАРОЛЬ >"}, {"PASSWORD", "ПАРОЛЬ"}, {"STATUS", "СТАТУС"},
  {"ENABLE PASSWORD", "ВКЛЮЧИТЬ ПАРОЛЬ"}, {"CHANGE PASSWORD", "СМЕНИТЬ ПАРОЛЬ"}, {"DISABLE PASSWORD", "ОТКЛЮЧИТЬ ПАРОЛЬ"},
  {"NEW PASSWORD", "НОВЫЙ ПАРОЛЬ"}, {"CONFIRM PASSWORD", "ПОВТОР ПАРОЛЯ"}, {"CURRENT PASSWORD", "ТЕКУЩИЙ ПАРОЛЬ"},
  {"PASSWORD ON", "ПАРОЛЬ ВКЛЮЧЁН"}, {"PASSWORD OFF", "ПАРОЛЬ ОТКЛЮЧЁН"}, {"PASSWORD CHANGED", "ПАРОЛЬ ИЗМЕНЁН"},
  {"WRONG PASSWORD", "НЕВЕРНЫЙ ПАРОЛЬ"}, {"DO NOT MATCH", "НЕ СОВПАДАЮТ"}, {"MIN 4 CHARACTERS", "МИНИМУМ 4 СИМВОЛА"},
  {"TOO MANY TRIES", "МНОГО ПОПЫТОК"}, {"LOCKED", "БЛОКИРОВКА"}, {"FORGOT? BIOS: 3x BACK", "ЗАБЫЛИ? BIOS: 3x НАЗАД"},
  {"INDIVIDUAL NO.", "ИНДИВ. НОМЕР"}, {"2x OK: HIDE", "2x OK: СКРЫТЬ"},
  // --- приложение LED ---
  {"< LED >", "< СВЕТОДИОД >"}, {"COLOR", "ЦВЕТ"}, {"BRIGHT", "ЯРК."}, {"RATE", "ТЕМП"}, {"SCREEN", "ЭКРАН"},
  {"SOLID", "ЦВЕТ"}, {"BREATHE", "ДЫХАНИЕ"}, {"RAINBOW", "РАДУГА"}, {"STROBE", "СТРОБ"}, {"POLICE", "ПОЛИЦИЯ"},
  {"CANDLE", "СВЕЧА"}, {"HEART", "СЕРДЦЕ"}, {"DISCO", "ДИСКО"},
  {"UP/DN:ROW <>:SET OK:ON/OFF", "ВВ/ВН:ПУНКТ <>:ЗНАЧ OK:ВКЛ"},
  // --- интернет-радио ---
  {"< RADIO >", "< РАДИО >"}, {"RADIO", "РАДИО"}, {"SONGS", "ПЕСНИ"}, {"STORIES", "ИСТОРИИ"}, {"MY", "МОИ"},
  {"NO STATION", "НЕТ СТАНЦИИ"}, {"BACK: OPEN LIST", "НАЗАД: СПИСОК"}, {"NO STATIONS", "НЕТ СТАНЦИЙ"},
  {"CONNECTING...", "ПОДКЛЮЧЕНИЕ..."}, {"BUFFERING...", "БУФЕР..."}, {"ON AIR", "В ЭФИРЕ"}, {"STOPPED", "СТОП"}, {"PAUSED", "ПАУЗА"},
  {"NO WI-FI", "НЕТ WI-FI"}, {"DNS ERROR", "ОШИБКА DNS"}, {"NO ANSWER", "НЕТ ОТВЕТА"}, {"CONNECT FAILED", "НЕ ПОДКЛЮЧИТЬСЯ"},
  {"STREAM LOST", "ПОТОК ПРОПАЛ"}, {"STREAM TIMEOUT", "ПОТОК МОЛЧИТ"}, {"BAD URL", "ПЛОХОЙ АДРЕС"}, {"NOT A STREAM", "ЭТО НЕ ПОТОК"},
  {"FORMAT: NOT MP3", "ФОРМАТ: НЕ MP3"}, {"HLS UNSUPPORTED", "HLS НЕ ПОДДЕРЖАН"}, {"BAD PLAYLIST", "ПЛОХОЙ ПЛЕЙЛИСТ"},
  {"NOT MP3 DATA", "ЭТО НЕ MP3"}, {"TOO MANY REDIRECTS", "МНОГО ПЕРЕАДРЕС."}, {"NO MEMORY", "НЕТ ПАМЯТИ"}, {"RADIO ERROR", "ОШИБКА РАДИО"},
  {"LIST RELOADED", "СПИСОК ОБНОВЛЁН"}, {"ADD TO SD: /radio.txt", "ДОБАВЬ В SD: /radio.txt"}, {"NAME|http://URL", "ИМЯ|http://АДРЕС"},
  {"<>:STATION  UP/DN:VOLUME", "<>:СТАНЦИЯ ВВ/ВН:ГРОМК"}, {"OK:PLAY/STOP BACK:LIST", "OK:ПУСК/СТОП НАЗ:СПИСОК"},
  {"OK:PLAY <>:TAB BACK:EXIT", "OK:ИГРАТЬ <>:ВКЛАДКА НАЗ"}, {"NO WI-FI: SEE SETTINGS", "НЕТ WI-FI: НАСТРОЙКИ"},
  {"OK: RELOAD  <>:TAB  BACK", "OK:ОБНОВИТЬ <>:ВКЛ НАЗ"}, {"<>:TAB  BACK:EXIT", "<>:ВКЛАДКА НАЗАД"},
  // --- добавлено: игры, BIOS, сообщения ---
  {"SIZE: %s   SLOT: %s", "РАЗМЕР: %s  СЛОТ: %s"}, {"OTHER SLOT: %s", "ДРУГОЙ СЛОТ: %s"}, {"TO: %s", "КУДА: %s"}, {"FAIL: %s", "СБОЙ: %s"},
  {"RACING", "ГОНКИ"},
  {"< RACING >", "< ГОНКИ >"},
  {"< VOLUME >", "< ГРОМКОСТЬ >"},
  {"GAMES", "ИГРЫ"},
  {"SETTINGS", "НАСТРОЙКИ"},
  {"Snake", "Змейка"},
  {"Pong", "Понг"},
  {"Dino", "Дино"},
  {"Flappy", "Флэппи"},
  {"Arkanoid", "Арканоид"},
  {"Tanks", "Танки"},
  {"Tetris", "Тетрис"},
  {"Doom", "Дум"},
  {"Freeride", "Фрирайд"},
  {"Pacman", "Пакман"},
  {"Tower", "Башня"},
  {"Mario", "Марио"},
  {"Minigotchi", "Миниготчи"},
  {"Pet name", "Имя питомца"}, {"LEFT: PET NAME", "ВЛЕВО: ИМЯ"}, {"OK:FEED UP:MEOW DN:ZZZ", "ОК:КОРМ ВВ:МЯУ ВН:СОН"}, {"ANY KEY: WAKE UP", "ЛЮБАЯ КНОПКА: ПОДЪЁМ"},
  {"PET", "ПИТОМЕЦ"},
  {"BEST", "РЕКОРД"},
  {"LAP %d/%d", "КРУГ %d/%d"},
  {"%s PLACE", "%s МЕСТО"},
  {"1st", "1-е"},
  {"2nd", "2-е"},
  {"3rd", "3-е"},
  {"4th", "4-е"},
  {"SCORE %d", "СЧЁТ %d"},
  {"NITRO", "НИТРО"},
  {"GO!", "СТАРТ!"},
  {"LV%d %d", "УР%d %d"},
  {"LEVEL %d", "УРОВЕНЬ %d"},
  {"LEVEL CLEAR!", "УРОВЕНЬ ПРОЙДЕН!"},
  {"+1 LIFE!", "+1 ЖИЗНЬ!"},
  {"DOWN: THROW SEED", "ВНИЗ: СЕМЕЧКО"}, {"SEEDS +3", "СЕМЕЧКИ +3"}, {"STAR POWER!", "СИЛА ЗВЕЗДЫ!"},
  {"COMBO x%d", "КОМБО x%d"}, {"CLEAR! BONUS +%d", "ПРОЙДЕН! БОНУС +%d"}, {"LEVEL %d: BOSS", "УРОВЕНЬ %d: БОСС"},
  {"BOSS!", "БОСС!"}, {"BOSS DOWN!", "БОСС ПОБЕЖДЁН!"}, {"KILL THE BOSS!", "УБЕЙ БОССА!"},
  {"WAVE %d/5", "ВОЛНА %d/5"},
  {"BOUNCE", "РИКОШЕТ"},
  {"REAR HIT", "УДАР В КОРМУ"},
  {"TRACK OFF", "СБИТА ГУСЕНИЦА"},
  {"REPAIR", "РЕМОНТ"},
  {"RDY", "ОК"},
  {"OK: FIRE", "OK: ОГОНЬ"},
  {"HOLD OK: AIM", "ДЕРЖИ OK: ПРИЦЕЛ"},
  {"HP", "ХП"},
  {"HI %d", "РЕК %d"},
  {"LN:", "ЛИН:"},
  {"UP:ROT", "ВВ:ПОВ"},
  {"DN:SOFT", "ВН:БЫСТР"},
  {"OK:DROP", "ОК:СБРОС"},
  {"FPS:%d", "К/С:%d"},
  {"SPD:%.1f", "СКР:%.1f"},
  {"You need a blue keycard!", "Нужна синяя ключ-карта!"},
  {"Picked up a stimpack.", "Взят стимулятор."},
  {"Picked up a medikit that you REALLY need!", "Аптечка! Очень вовремя!"},
  {"Picked up a medikit.", "Взята аптечка."},
  {"Picked up a health bonus.", "Бонус здоровья."},
  {"Picked up an armor bonus.", "Бонус брони."},
  {"Picked up the armor.", "Взята броня."},
  {"Picked up a clip.", "Взята обойма."},
  {"Picked up 4 shotgun shells.", "Взято 4 патрона."},
  {"You got the shotgun!", "Получен дробовик!"},
  {"You got the chaingun!", "Получен пулемёт!"},
  {"Picked up a blue keycard.", "Взята синяя ключ-карта."},
  {"HANGAR PURGED!", "АНГАР ЗАЧИЩЕН!"},
  {"ESCAPED THE HANGAR!", "ВЫБРАЛСЯ ИЗ АНГАРА!"},
  {"RAN LIKE A COWARD!", "СБЕЖАЛ КАК ТРУС!"},
  {"KILLS  %3d%%", "ВРАГИ  %3d%%"},
  {"ITEMS  %3d%%", "ВЕЩИ   %3d%%"},
  {"TIME   %d:%02d", "ВРЕМЯ  %d:%02d"},
  {"PRESS OK", "ЖМИ OK"},
  {"VISIBLE", "ВИДЕН"},
  {"NO SRV", "НЕТ СЕРВ"},
  {"ADV OFF", "НЕ ВИДЕН"},
  {"STARTING", "ЗАПУСК"},
  {"NO MEM %uK", "МАЛО ПАМ. %uК"},
  {"RESULT:", "ИТОГ:"},
  {"ERROR: no number", "ОШИБКА: нет числа"},
  {"STOPWATCH", "СЕКУНДОМЕР"},
  {"ABOUT", "О ПРОШИВКЕ"},
  {"snl firmware " SNL_FW_VERSION, "прошивка snl " SNL_FW_VERSION},
  {"+ UPLOAD", "+ ЗАГРУЗИТЬ"},
  {"NAME ERROR", "ОШИБКА ИМЕНИ"},
  {"OPEN FAILED", "НЕ ОТКРЫТЬ"},
  {"BAD VIDEO", "ПЛОХОЕ ВИДЕО"},
  {"WIFI FAILED", "ОШИБКА WI-FI"},
  {"ERR FILES: %d", "ОШИБОК: %d"},
  {"PATH TOO LONG", "ДЛИННЫЙ ПУТЬ"},
  {"BAD NAME", "ПЛОХОЕ ИМЯ"},
  {"MKDIR FAILED", "ПАПКА НЕ СОЗДАНА"},
  {"NO SPACE", "НЕТ МЕСТА"},
  {"FOLDER", "ПАПКА"},
  {"PART", "РАЗДЕЛ"},
  {"FILE", "ФАЙЛ"},
  {"END", "КОНЕЦ"},
  {"PAUSE", "ПАУЗА"},
  {"LOOP", "КРУГ"},
  {"PLAY", "ИГРА"},
  {"LOOP ON", "ПОВТОР ВКЛ"},
  {"LOOP OFF", "ПОВТОР ВЫКЛ"},
  {"VOL %d", "ГРОМК %d"},
  {"AP FAILED", "ОШИБКА ТОЧКИ"},
  {"WiFi start failed", "WiFi не запустился"},
  {"Scanning", "Поиск"},
  {"SSID ", "СЕТЬ "},
  {"OCTO", "OCTO"},
  {"GREEN", "ЗЕЛЁНЫЙ"},
  {"BLUE", "СИНИЙ"},
  {"RED", "КРАСНЫЙ"},
  {"ORANGE", "ОРАНЖЕВЫЙ"},
  {"PURPLE", "ФИОЛЕТОВЫЙ"},
  {"CYAN", "ГОЛУБОЙ"},
  {"PINK", "РОЗОВЫЙ"},
  {"YELLOW", "ЖЁЛТЫЙ"},
  {"LIME", "ЛАЙМ"},
  {"MINT", "МЯТНЫЙ"},
  {"SKY", "НЕБЕСНЫЙ"},
  {"INDIGO", "ИНДИГО"},
  {"VIOLET", "СИРЕНЬ"},
  {"ROSE", "РОЗА"},
  {"CORAL", "КОРАЛЛ"},
  {"STANDARD", "ОБЫЧНЫЙ"},
  {"SOFT", "МЯГКИЙ"},
  {"VIVID", "ЯРКИЙ"},
  {"DEEP", "ГЛУБОКИЙ"},
  {"WARM", "ТЁПЛЫЙ"},
  {"COOL", "ХОЛОДНЫЙ"},
  {"LIGHT", "СВЕТЛАЯ"},
  {"<>:COLOR ^v:SHADE OK:MODE", "<>:ЦВЕТ ^v:ТОН OK:РЕЖИМ"},
  {"Random", "Случайно"},
  {"Games", "Игры"},
  {"Utilities", "Утилиты"},
  {"Settings", "Настройки"},
  {"Boot", "Загр"},
  {"Brightness", "Яркость"},
  {"Screensaver", "Заставка"},
  {"Firmware", "Прошивка"},
  {"Records", "Рекорды"},
  {"EXIT GAME", "ВЫЙТИ ИЗ ИГРЫ"},
  {"^v:SELECT <>:VOLUME OK", "^v:ВЫБОР <>:ЗВУК OK"},
  {"^v:SELECT OK:START BACK", "^v:ВЫБОР OK:ПУСК BACK"},
  {"PUT .NES FILES IN /roms", "ПОЛОЖИ .NES В /roms"},
  {"CANNOT OPEN FILE", "ФАЙЛ НЕ ОТКРЫТЬ"},
  {"NOT ENOUGH MEMORY", "МАЛО ПАМЯТИ"},
  {"UNSUPPORTED ROM / MAPPER", "ИГРА НЕ ПОДДЕРЖАНА"},
  {"OK+BACK:EXIT  BOOT:MENU", "OK+BACK:ВЫХОД  BOOT:МЕНЮ"},
  {"OK: AGAIN   BACK: MENU", "OK: ЗАНОВО   BACK: МЕНЮ"},
  {"OK:GEN <:SWITCH >:TYPE UP/DN:VAL", "OK:СТАРТ <:ПОЛЕ >:ВВОД ^v:ЧИСЛО"},
  {"OK:PRESS  BACK:CANCEL", "OK:НАЖАТЬ  BACK:ОТМЕНА"},

};
#define TR_COUNT (sizeof(TR_TABLE) / sizeof(TR_TABLE[0]))

// Перевод строки (только в режиме RU). nullptr — перевода нет.
static const char* trLookup(const char* s) {
  if (!langRU || !s || !s[0]) return nullptr;
  for (size_t i = 0; i < TR_COUNT; i++) {
    const char* k = TR_TABLE[i].en;
    if (k[0] == s[0] && strcmp(k, s) == 0) return TR_TABLE[i].ru;
  }
  return nullptr;
}

// Перевод, а если его нет — исходная строка.
static inline const char* trs(const char* s) {
  const char* t = trLookup(s);
  return t ? t : s;
}

// Строка на выбранном языке — для экранов, которые не идут через словарь.
static inline const char* trL(const char* ru, const char* en) { return langRU ? ru : en; }

// Длина строки в символах (кириллица в UTF-8 занимает 2 байта).
static size_t trLen(const char* s) {
  size_t n = 0;
  for (; *s; s++) if (((uint8_t)*s & 0xC0) != 0x80) n++;
  return n;
}

// ---------- Дисплей с поддержкой перевода и кириллицы ----------
class LangDisplay : public StCanvas {
 public:
  LangDisplay(int16_t w, int16_t h) : StCanvas(w, h) {}

  using Print::write;
  // Печать как есть, без перевода по словарю (для имён, которые вводит пользователь).
  void printRaw(const char* s) { rawWrite((const uint8_t*)s, strlen(s)); }
  size_t write(uint8_t c) override { return write(&c, 1); }     // одиночные символы тоже идут через общий путь
  size_t write(const uint8_t* buf, size_t size) override {
    if (langRU && size >= 2 && size < 64) {
      char tmp[64];
      memcpy(tmp, buf, size);
      tmp[size] = 0;
      const char* t = trLookup(tmp);
      if (t) { rawWrite((const uint8_t*)t, strlen(t)); return size; }
    }
    return rawWrite(buf, size);
  }

 private:
  // Печать без перевода: UTF-8 кириллица рисуется нашим шрифтом, остальное — как раньше.
  size_t rawWrite(const uint8_t* buf, size_t size) {
    size_t i = 0;
    while (i < size) {
      uint8_t c = buf[i];
      if ((c == 0xD0 || c == 0xD1) && i + 1 < size && !gfxFont) {
        uint8_t d = buf[i + 1];
        uint16_t cell = 0;
        if (c == 0xD0) {
          if (d == 0x81) cell = 0x401;                                  // Ё
          else if (d >= 0x90 && d <= 0xBF) cell = 0x410 + (d - 0x90);   // А-п
        } else {
          if (d == 0x91) cell = 0x451;                                  // ё
          else if (d >= 0x80 && d <= 0x8F) cell = 0x440 + (d - 0x80);   // р-я
        }
        if (cell) { drawCyr(cell); i += 2; continue; }
      }
      Adafruit_GFX::write(c);
      i++;
    }
    return size;
  }

  void drawCyr(uint16_t cell) {
    uint8_t g[5];
    if (cell == 0x401)       for (int i = 0; i < 5; i++) g[i] = pgm_read_byte(&FM_CYR_YO_UP[i]);
    else if (cell == 0x451)  for (int i = 0; i < 5; i++) g[i] = pgm_read_byte(&FM_CYR_YO_LO[i]);
    else if (cell <= 0x42F)  for (int i = 0; i < 5; i++) g[i] = pgm_read_byte(&FM_CYR_UP[cell - 0x410][i]);
    else                     for (int i = 0; i < 5; i++) g[i] = pgm_read_byte(&FM_CYR_LO[cell - 0x430][i]);

    int s = textsize_x ? textsize_x : 1;
    if (wrap && (cursor_x + s * 6 > _width)) {          // перенос строки, как у обычных символов
      cursor_x = 0;
      cursor_y += textsize_y * 8;
    }
    if (textbgcolor != textcolor) fillRect(cursor_x, cursor_y, s * 6, textsize_y * 8, textbgcolor);
    for (int cx = 0; cx < 5; cx++) {
      for (int ry = 0; ry < 8; ry++) {
        if (!(g[cx] & (1 << ry))) continue;
        if (s == 1 && textsize_y == 1) drawPixel(cursor_x + cx, cursor_y + ry, textcolor);
        else fillRect(cursor_x + cx * s, cursor_y + ry * textsize_y, s, textsize_y, textcolor);
      }
    }
    cursor_x += s * 6;
  }
};

#endif
