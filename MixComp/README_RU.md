[English](README.md) · [Русский](README_RU.md)

# MixComp

**Автор Andrey Novikov** · [Все плагины](../README_RU.md)

Стереокомпрессор для macOS 12 и новее, Apple Silicon. Форматы VST3 и Audio Unit.

[**Скачать MixComp 0.2.13 · macOS Apple Silicon**](https://github.com/andreynovikov86-cmd/VST-Plugins/releases/download/mixcomp-v0.2.13/MixComp-0.2.13-macOS-arm64.zip) · [Релиз](https://github.com/andreynovikov86-cmd/VST-Plugins/releases/tag/mixcomp-v0.2.13)

![Интерфейс MixComp](docs/MixComp.png)

## Возможности

- Stereo, независимые Dual Mono и Mid/Side, связь параметров Link.
- Threshold, Ratio, Attack, Release, Knee, детектор Peak/RMS.
- Ручной Make Up, параллельный Mix, Input и Output.
- Внутренний и внешний сайдчейн, HPF/LPF и прослушивание Listen.
- Два стрелочных индикатора подавления, кривая компрессии, пиковые IN/OUT.
- Сохранение, загрузка, импорт, экспорт, переименование и удаление пресетов в Корзину.
- Пропорциональное масштабирование, обновление индикации примерно 60 раз в секунду.

## Индикация

IN показывает уровень после входного усиления и до компрессии. OUT показывает фактический выход после компрессии, Make Up, Mix и выходного усиления. В Bypass исходный сигнал проходит без изменений, оба индикатора показывают его уровень. Числа обновляются раз в 400 мс для удобства чтения, полосы и стрелки — примерно 60 раз в секунду.

## Установка

1. Закройте DAW и распакуйте архив.
2. Скопируйте `VST3/MixComp.vst3` в `~/Library/Audio/Plug-Ins/VST3/`.
3. Для AU скопируйте `AU/MixComp.component` в `~/Library/Audio/Plug-Ins/Components/`.
4. Откройте DAW, при необходимости повторите сканирование.

При обновлении системной установки замените существующий файл в `/Library/Audio/Plug-Ins/`. Для каждого формата оставьте одну установленную копию. Сборки подписаны локальной подписью, нотариальная проверка Apple не выполнена.

## Сборка

Нужны Xcode Command Line Tools и CMake 3.22+. Выполните `bash scripts/build-macos.sh` из этой папки. CMake скачает закреплённый архив JUCE и проверит SHA-256. Для локального JUCE задайте `MIXCOMP_JUCE_PATH`. В архив релиза также включены исходники и JUCE для офлайн-сборки.

[Руководство](docs/MANUAL_RU.md) · [Лицензия](LICENSE.md)
