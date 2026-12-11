[English](README.md) · [Русский](README_RU.md)

# MixDelay

**Andrey Novikov** · [Все плагины](../README_RU.md)

Стереодилей с тремя характерами, дакингом и реверберацией. macOS 12+, Apple Silicon: VST3, Audio Unit и самостоятельное приложение.

[**Скачать VST3 / AU · 0.1.2 r10**](https://github.com/andreynovikov86-cmd/VST-Plugins/releases/download/mixdelay-v0.1.2-r10/MixDelay-0.1.2-r10-Plugins-macOS-arm64.zip) · [Полный комплект с исходниками](https://github.com/andreynovikov86-cmd/VST-Plugins/releases/download/mixdelay-v0.1.2-r10/MixDelay-0.1.2-Soft-Studio-r10-macOS-arm64.zip) · [Описание выпуска](https://github.com/andreynovikov86-cmd/VST-Plugins/releases/tag/mixdelay-v0.1.2-r10)

![MixDelay](docs/MixDelay.png)

## Возможности

- Digital — чистые повторы; Tape — постепенно темнеющий хвост; Plex — насыщение, фазовая окраска и умеренная модуляция.
- Stereo сохраняет независимые входные каналы. Wide добавляет 13 мс правому выходу. В Ping Pong повторы затухают равными по громкости и окраске парами: 1=2, 3=4. При Feedback 0 остаётся первая пара.
- Sync: ноты 1/1…1/64, с точкой и триоли. Выключение Sync переводит долю в миллисекунды, включение подбирает ближайшую ноту и ритм.
- Tap измеряет нужный интервал повторов. С Sync выбирает ближайшую долю в BPM проекта и сохраняет синхронизацию; без Sync задаёт миллисекунды напрямую, включая быстрые нажатия короче 200 мс. При 100 BPM интервалы 150 / 225 / 100 мс дают 1/16 / 1/16 с точкой / 1/16 триоль.
- Time регулируется вертикальным перетягиванием всей ручки. Двойной клик по числу открывает ввод миллисекунд или ноты. Enter применяет, Escape отменяет. Остальные числа: drag вверх-вниз, простой клик для ввода. Двойной клик по названию сбрасывает параметр.
- High-pass / Low-pass, Ducking с Attack/Release, Hall/Plate с регулируемым Decay.
- Пресеты Factory/User, Save as / Save / Rename / Delete. Mix по умолчанию 100%; Mix и Output сохраняются при смене пресетов.
- Компактный масштабируемый тёмный интерфейс.

## Установка

Закройте DAW, распакуйте архив плагинов и запустите `Install-MixDelay.command`. Либо вручную скопируйте `Plugins/MixDelay.vst3` в `~/Library/Audio/Plug-Ins/VST3/`, а `Plugins/MixDelay.component` — в `~/Library/Audio/Plug-Ins/Components/`. Выполните повторное сканирование в DAW. Подпись локальная ad-hoc, без Apple notarization.

Пользовательские пресеты: `~/Library/Application Support/MixDelay/Presets`. Установка их не заменяет.

## Сборка

Установите Xcode Command Line Tools и CMake 3.22+. В этой папке выполните `bash scripts/build-macos.sh`: скрипт загрузит JUCE 9.0.3, проверит SHA-256, соберёт VST3/AU/standalone и запустит шесть групп тестов. Полный архив выпуска содержит JUCE для сборки без загрузки. Локальный checkout можно задать через `MIXDELAY_JUCE_PATH`.

Локально пройдены шесть групп регрессии, настоящий редактор, native AU render, аудио/состояние готового VST3 и 983 проверки его размера. Tap проверен на 21 сочетании нот/ритмов при четырёх темпах, быстрых нажатиях и восстановлении проекта.

## Лицензия

GNU AGPL v3 or later. [LICENSE.txt](LICENSE.txt), [лицензия JUCE](third_party/JUCE-LICENSE.md).
