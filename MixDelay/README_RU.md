[English](README.md) · [Русский](README_RU.md)

# MixDelay

**Andrey Novikov** · [Все плагины](../README_RU.md)

Стереодилей с тремя характерами, дакингом и реверберацией. VST3 и самостоятельное приложение для Windows x64 и macOS 12+ на Apple Silicon. Audio Unit доступен на macOS.

[**Скачать VST3 / AU · 0.1.2 r10**](https://github.com/andreynovikov86-cmd/VST-Plugins/releases/download/mixdelay-v0.1.2-r10/MixDelay-0.1.2-r10-Plugins-macOS-arm64.zip) · [Полный комплект с исходниками](https://github.com/andreynovikov86-cmd/VST-Plugins/releases/download/mixdelay-v0.1.2-r10/MixDelay-0.1.2-Soft-Studio-r10-macOS-arm64.zip) · [Описание выпуска](https://github.com/andreynovikov86-cmd/VST-Plugins/releases/tag/mixdelay-v0.1.2-r10)

[**Скачать Windows x64 · VST3 и самостоятельное приложение**](https://github.com/andreynovikov86-cmd/VST-Plugins/releases/download/mixdelay-v0.1.2-r10/MixDelay-0.1.2-r10-Windows-x64.zip)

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

## Установщик следующих выпусков

В следующие архивы включается `Install.command`; прежнее имя `Install-MixDelay.command` остаётся совместимым запускателем. Скрипт проверяет подписи и контрольные суммы всех файлов плагинов, готовит обе замены, полностью заменяет прежние VST3/AU без устаревших файлов и снимает `com.apple.quarantine` только с проверенных копий плагинов. Пресеты сохраняются. При ошибке замены возвращаются предыдущие bundles. Установка в пользовательские папки не требует пароля администратора.

Запускайте установщик только для доверенного релиза из этого репозитория: контрольная сумма и подпись ad-hoc сами по себе не подтверждают автора. Системные настройки Gatekeeper скрипт не меняет. Опубликованные архивы r10 сохраняют прежний установщик; новый предназначен для следующих выпусков.

Developer ID и нотарификация Apple — отдельный следующий этап: для него понадобятся сертификат подписи автора и доступ Apple Developer. [Руководство Apple](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution).

## Сборка

Установите Xcode Command Line Tools и CMake 3.22+. В этой папке выполните `bash scripts/build-macos.sh`: скрипт загрузит JUCE 9.0.3, проверит SHA-256, соберёт VST3/AU/standalone и запустит шесть групп тестов. Полный архив выпуска содержит JUCE для сборки без загрузки. Локальный checkout можно задать через `MIXDELAY_JUCE_PATH`.

Локально пройдены шесть групп регрессии, настоящий редактор, native AU render, аудио/состояние готового VST3 и 983 проверки его размера. Tap проверен на 21 сочетании нот/ритмов при четырёх темпах, быстрых нажатиях и восстановлении проекта.

## Windows x64

Закройте DAW и распакуйте Windows ZIP из релиза. Скопируйте папку `VST3/MixDelay.vst3` целиком в `C:\Program Files\Common Files\VST3` и обновите список плагинов в DAW. Для работы без DAW запустите `Standalone/MixDelay.exe`. Пользовательские пресеты хранятся в `%APPDATA%\MixDelay\Presets`.

Для сборки установите CMake и Visual Studio 2022 с компонентом «Разработка классических приложений на C++». Распакуйте `third_party/JUCE.tar.gz` из комплекта и укажите папку JUCE в `MIXDELAY_JUCE_PATH`. Настройте CMake с `-A x64`, соберите с `--config Release` и запустите `ctest --test-dir build -C Release --output-on-failure`.

## Лицензия

GNU AGPL v3 or later. [LICENSE.txt](LICENSE.txt), [лицензия JUCE](third_party/JUCE-LICENSE.md).
