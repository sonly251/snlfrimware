# SNL GAMING v14.0

Самодельная карманная консоль на **ESP32-S3** с цветным экраном 320×170: игры, эмуляторы, музыка, радио, питомец, файловый менеджер и веб-пульт. Интерфейс на русском и английском.

*Homebrew ESP32-S3 handheld firmware: games, NES and Pac-Man emulation, DOOM, MP3, internet radio, web remote. UI in Russian and English.*

## Что умеет

**Игры:** Snake, Pong, Flappy Bird, Dino, Tower, Arkanoid, Racing, Apple Dash, Tetris, Tanks, Freeride, а также Pac-Man, Mario и DOOM (им нужны ваши файлы игр на SD).

**Развлечения:** Dendy/NES, MP3-плеер, интернет-радио, Paint, кубик Рубика, SoundPad, генератор случайных чисел, USB/BLE-джойстик.

**Утилиты:** файловый менеджер, веб-интерфейс, погода, часы, будильник, блокнот, калькулятор, секундомер, командная строка, флешка по USB, фонарик, управление RGB-светодиодом, 3D-рендер.

**Система:** 5 стилей меню (включая рабочий стол в духе Windows 95), темы и обои, заставка, пароль, меню BIOS, обновление прошивки с SD, таблица рекордов и виртуальный кот.

## Железо

| Компонент | Модель |
|---|---|
| Плата | ESP32-S3 **N16R8** (16 МБ Flash, 8 МБ OPI PSRAM) |
| Экран | IPS 1.9″ 170×320, ST7789, SPI |
| Звук | усилитель MAX98357A (I2S) и динамик |
| Память | модуль microSD (SPI) |
| Управление | 6 кнопок и штатная BOOT |

Распиновка: [docs/wiring.md](docs/wiring.md).

## Сборка в Arduino IDE

1. Установите пакет плат **esp32 by Espressif Systems** версии 3.x.
2. Установите библиотеки:
   - Adafruit GFX Library (вместе с Adafruit BusIO)
   - NimBLE-Arduino 2.x
   - [arduino-libhelix](https://github.com/pschatzmann/arduino-libhelix) (через «Add .ZIP Library»)
3. Откройте `snlgaming_esp32s3/snlgaming_esp32s3.ino`.
4. В меню **Tools** выставьте:

| Параметр | Значение |
|---|---|
| Board | ESP32S3 Dev Module |
| Flash Size | 16MB |
| PSRAM | OPI PSRAM |
| Partition Scheme | Custom (берётся `partitions.csv` из папки скетча) |
| USB Mode | USB-OTG (TinyUSB) |
| USB CDC On Boot | Disabled |

5. Нажмите **Upload**. Если порт не определяется, подключите кабель, удерживая BOOT.

Без USB-джойстика и режима флешки можно собрать с `SNL_USB_JOYSTICK 0` в `hardware_config.h`.

## SD-карта

Все файлы необязательны: без них не работает только соответствующая функция.

```
/music/                    MP3-треки и мелодии будильника
/roms/                     игры .nes для Dendy
/pictures/                 .bmp: обои, логотип загрузки, рисунки
/texts/                    заметки .txt
/firmware/                 образы для обновления с SD
/system files/
    doom/doom.wad          DOOM (подойдёт и doom1.wad)
    mario/mario.nes        Mario
    pacman/                pacman.6e .6f .6h .6j .5e .5f, 82s123.7f, 82s126.4a, 82s126.1m
    arkanoid/              свои уровни
    radio.txt              свои станции: Название|http://адрес
    meow.wav               голос питомца (WAV, PCM 16 бит)
```

Файлы DOOM, Mario, Pac-Man и других игр в репозиторий **не входят**. Используйте собственные копии; бесплатный вариант для DOOM — shareware `doom1.wad`.

## Веб-пульт

Откройте **Утилиты → Web Interface** или введите `snldo web`, подключитесь к сети `SNLGAMING` и зайдите на `http://192.168.4.1`.

Пароль по умолчанию `12345678`. Он известен всем, поэтому смените `SNL_AP_PASS` в `hardware_config.h` перед прошивкой.

## Командная строка

Команды начинаются с `snldo`: `snldo help`, `snldo info`, `snldo open doom`, `snldo theme blue`, `snldo bright 7`.

## Полезное

- **BOOT** в меню: коротко — заставка, удержание — глубокий сон.
- **BIOS:** три раза BACK во время загрузки.
- Интернет-радио играет только MP3-потоки.
- BLE-джойстик на время работы отключает Wi-Fi.

## Старая версия

Версии v10.0 для обычного ESP32 с OLED 128×64 лежат в ветке [`legacy-v10`](../../tree/legacy-v10).

<img src="images/snlfrimware.jpg" alt="Первые версии SNL GAMING на ESP32 и OLED" width="360">

## Лицензия

[GPL-3.0](LICENSE). В проекте используются:

- движок DOOM на базе [doomgeneric](https://github.com/ozkl/doomgeneric) (GPL-2.0 или новее);
- карта памяти и расположение спрайтов Pac-Man по проекту [Galagino](https://github.com/harbaum/galagino) (GPL-3.0).

Проект любительский и не связан с правообладателями упомянутых игр.
