<div align="center">

![MIDI++ Logo](https://github.com/user-attachments/assets/07ee6238-43bc-4080-8514-84848d499851 "MIDI++ Logo")

# MIDI++

[English](../../README.md) · [简体中文](README.zh-Hans.md) · [हिन्दी](README.hi.md) · [Español](README.es.md) · [العربية](README.ar.md) · [Français](README.fr.md) · [বাংলা](README.bn.md) · [Português](README.pt.md) · [Bahasa Indonesia](README.id.md) · [اردو](README.ur.md) · **Русский**

[![Stars](https://img.shields.io/github/stars/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/stargazers)
[![Issues](https://img.shields.io/github/issues/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/issues)
[![Download](https://img.shields.io/github/v/release/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github&label=Download&color=brightgreen)](https://github.com/Zephkek/MIDIPlusPlus/releases/latest)
[![Users Love Us](https://img.shields.io/badge/SourceForge-Users%20Love%20Us-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)
[![Rising Star](https://img.shields.io/badge/SourceForge-Rising%20Star-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)

**MIDI++** передаёт ноты из MIDI-файлов и с MIDI-клавиатуры в виртуальные пианино Roblox и другие приложения, принимающие клавиатурный ввод.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../ui-dark.png">
  <img src="../ui-light.png" alt="MIDI++" width="651">
</picture>
</div>

Оригинальный MIDI++ разработал Zeph (Zephkek). Я создал этот форк, чтобы продолжить его работу. [Оригинальный проект MIDI++](https://github.com/Zephkek/MIDIPlusPlus)

## Возможности
- **Все ноты звучат.** Перед повторным нажатием программа отпускает зажатую клавишу. Если две ноты используют одну клавишу (`t` и `T`), прозвучат обе, даже в аккорде. Более длинная нота остаётся зажатой.
- **Низкая задержка.** Поток воспроизведения работает в реальном времени с точным таймером и одним вызовом `SendInput` на аккорд. Новые ноты идут первыми.
- **Потоковый MIDI-ввод на уровне ядра** через KSMidi с WinMM в качестве запасного варианта.
- **Black MIDI.** Пять миллионов нот загружаются примерно за полсекунды и воспроизводятся вовремя.
- **Только окно игры.** При переключении в другое приложение клавиши отпускаются, а песня ставится на паузу. При клике по MIDI++ воспроизведение продолжается.
- **Вывод.** Keys (позиции клавиш раскладки США для Roblox), Typed (текущая раскладка) и MidiConnect.
- **Темп, тональность, кривые динамики, манеры исполнения, отключение и соло дорожек, светлая и тёмная темы.**
- **Автотранспонирование.** Определяет тональность и перенастраивает пианино в игре, чтобы чаще использовать обычные клавиши и сохранять высоту нот. Включается через `AUTO_TRANSPOSE.ENABLED` в `config.json`.

## Быстрый старт
1. Скачайте последний выпуск, распакуйте его и запустите `MIDI++.exe`.
2. Поместите файлы `.mid` в папку `midi` и выберите трек.
3. Кликните в окно игры и нажмите **F1** либо нажмите **«Играть в игре»** в MIDI++.

**F1** запускает и приостанавливает воспроизведение, **F2** возвращает на 10 с, **F3** перематывает на 10 с вперёд, **F4** останавливает песню и отпускает клавиши. Если игра запущена от имени администратора, запустите MIDI++ с теми же правами.

## Манеры исполнения

Откройте **«Манера…»**, выберите оригинал, новичка, средний режим, маэстро, супермена или ручной режим и примените настройки. Прослушивание и вывод в игру используют одну обработанную партитуру. **Разнос аккордов** включён по умолчанию во всех режимах. Для точного исходного тайминга выключите его в режиме «Оригинал». Супермен сохраняет высоты, динамику и темп. Новичок добавляет короткие заминки и при включённом пропуске может опускать внутренние ноты аккордов и быстрые повторы. В ручном режиме настраиваются тайминг, пропуски и паузы. Песня загружается заново с сохранением позиции. Живой MIDI-ввод работает как прежде.

## Настройки

`config.json` лежит рядом с `MIDI++.exe`. В `KEY_MAPPINGS` можно использовать символы раскладки США, в том числе знаки препинания, сочетания вроде `ctrl+q` и имена вроде `VK_SPACE`. Для `MIDI_SETTINGS.LIVE_WAIT_MODE` доступны `BLOCK` (по умолчанию), `SPIN_THEN_BLOCK` и `SPIN`. Если значение прочитать не удалось, программа берёт значение по умолчанию и пишет об этом в журнал.

## Воспроизведение нот от модели

Сохраните ответ модели как `name.notes.json` в папке `midi` и нажмите **«Обновить»**. Выберите трек и нажмите **«Прослушать»**. Для вывода в игру нажмите **«Загрузить»**, затем **«Играть в игре»**. MIDI++ читает нотные события напрямую и применяет выбранную манеру к обоим способам воспроизведения.

```json
{
  "version": 1,
  "bpm": 120,
  "notes": [
    { "start_ms": 0, "duration_ms": 300, "note": 62, "velocity": 90 },
    { "start_ms": 0, "duration_ms": 280, "note": 65, "velocity": 78 },
    { "start_ms": 350, "duration_ms": 240, "note": 69, "velocity": 84 }
  ]
}
```

Указывайте время целыми миллисекундами, номера нот MIDI от 0 до 127 и динамику от 1 до 127. Для 88-клавишного пианино используйте ноты 21–108. Ноты аккорда начинают звучать в одно время. Избегайте перекрытия нот одной высоты, когда они приходятся на одну клавишу. Необязательное поле `bpm` по умолчанию равно 120 и задаёт опорный темп.

[Midnight Lantern](../examples/Midnight%20Lantern.notes.json) — оригинальная пробная пьеса из восьми тактов.

## Демонстрации

[Низкая задержка](https://github.com/user-attachments/assets/3b567203-da44-4a30-969d-6831ef1c6067) · [Переназначение клавиш](https://github.com/user-attachments/assets/f5f9809a-259f-46b8-8ee2-dbd527d0baef)

## Сборка

Нужны Windows 10 или 11 и Visual Studio 2022 или новее с компонентами для настольной разработки на C++. Откройте `MIDI++.sln` и соберите `Release x64`. Исполняемый файл появится в `x64/Release`. В Visual Studio 2026 примите предложение обновить набор инструментов или выполните `msbuild MIDI++.sln -p:Configuration=Release -p:Platform=x64 -p:PlatformToolset=v145`.

## Планы

- **Импорт аудио в MIDI.** Проверить [NeuralNote](https://github.com/DamRsn/NeuralNote) на записи, полученной из известного MIDI, и сравнить партии, тайминг и удары барабанов. Начать с прослушивания экспортированного MIDI. Затем при подходящем результате изучить [muscriptor.cpp](https://github.com/DamRsn/muscriptor.cpp) как локальный движок. Лицензия весов MuScriptor — CC BY-NC 4.0.

## Благодарности

Спасибо **Gene** и сообществу MIDI++ за отзывы и поддержку. Живой ввод использует [KSMidi](https://github.com/Zephkek/KSMidi) (MIT).

## Лицензия

GPL-3.0. См. [LICENSE](../../LICENSE).
