# Проверка MixDelay 0.1.2 r6

Host.cpp загружает готовый VST3. Проверяет обнаружение и девять стабильных factory program IDs, Mix 100 по умолчанию, сохранение Mix/Output при выборе factory, независимые Stereo/Wide, противофазный вход, пары Ping Pong (включая Feedback 0), уровень Plex, BPM хоста, dotted/triplet, fallback tempo, state, output, bypass и редактор. Матрица 44.1/48/96/192 кГц × блоки 32/127/512/2048. Через прикреплённый нативный редактор также проверяется кнопка Sync off/on при BPM 150. Без дисплея только эта часть пропускается; финальный r6 проверен с доступом к дисплею, без SKIP.

ResizeHost.mm — raw VST3 view в настоящем NSView. 983 проверки согласования размеров и содержимого. Для контроля кнопок из Host.cpp нативный JUCE wrapper прикрепляется к окну и находится редактор самого плагина.

AUHost.cpp использует стандартные Audio Unit render/state API и регистрацию внутри процесса, без установки. Нужен доступ к нативной регистрации; при её недоступности возвращает SKIP (77). Финальный r6 проверен без SKIP на той же матрице частот/блоков.

## Сборка и запуск

Нужен JUCE из исходного комплекта или MIXDELAY_JUCE_PATH.

```sh
cmake -S ValidationHost -B host-build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build host-build --parallel 4
host-build/MixDelayHost_artefacts/Release/MixDelayHost /полный/путь/MixDelay.vst3 /полный/путь/результаты
host-build/MixDelayHost_artefacts/Release/MixDelayHost /полный/путь/MixDelay.vst3 --resize
```

Ни звуковая карта, ни проекты DAW не используются. Проверка установленным хостом в музыкальном проекте остаётся отдельной субъективной проверкой.

## Реальные референсы

PlexReference.cpp поддерживает два стиля: plex (по умолчанию) и tape (Studio Tape).

```sh
cmake --build host-build --target PlexReferenceHost
PlexReferenceHost /Library/Audio/Plug-Ins/VST3/Soundtoys/EchoBoyJr.vst3 OUTPUT reference tape
PlexReferenceHost unused OUTPUT engine tape
python3 ValidationHost/analyze_studio_tape.py validation/studio-tape-2026-11-15
```

Для EchoBoy Jr нужна установленная лицензия и доступ к iLok. Хост обслуживает MessageManager, ведёт транспорт, прогревает тишиной и отвергает пустой wet. HighCut 0 в отображении соответствует normalized 1 (открыт). Измерения stereo float32 / 48 кГц не нормализуются. Только WAV для прослушивания Studio Tape выровнены по громкости; коэффициенты в summary.json. Анализаторы используют NumPy.

Для прежнего Plex: последний аргумент plex, анализ analyze_plex.py. fit_plex.py воспроизводит прежнюю линейную подгонку. Отчёты в validation/plex-2026-11-15 и validation/studio-tape-2026-11-15.

## Производительность

MixDelayEngineBenchmark: девять комбинаций Digital/Tape/Plex × Off/Hall/Plate, 48 кГц, стерео, блок 256. Пять прогонов по четыре секунды, медиана времени обработки на стереофрейм, prepare и выделение памяти вне замера. JSON на stdout. Это офлайн-замер DSP, не общая загрузка DAW.

EngineFingerprint.cpp собирается с Engine.h и Engine.cpp одной и той же версии (через -I). Девять статичных тестовых рендеров сравнивают оптимизированный r6 с r6 до оптимизации. Отдельные тесты проверяют переключение алгоритмов и отсутствие воспроизведения старого замороженного хвоста.

## UI, Sync и пользовательские пресеты

Основной MixDelayRegression проверяет десять числовых drag/click/reset полей и настоящие контролы в полном редакторе, dark-only интерфейс, Sync↔ms, default Mix 100, Mix/Output preservation, проектное состояние и файлы пользовательских пресетов. С доступом к дисплею автоматически проходят реальные Save as / Save / Rename / Delete и отмена удаления. MIXDELAY_PRESETS_DIR изолирует тестовые файлы; CTest использует папку сборки.

Итоговые логи, CPU и размер — validation/r6-2026-11-15.
