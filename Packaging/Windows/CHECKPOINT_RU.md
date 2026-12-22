# Контекст передачи AudioChain Windows

Пользователь заказал Windows-версию AudioChain и согласовал AGPLv3 для новой
Windows-части. Нужен настоящий аудиохост, а не макет. Ранее сделан самостоятельный
Swift/macOS AudioChain0.1.38; его public исходники оставлены для ориентира.

Windows Preview0.1.0-preview.1:
- Source commit d9890888d3c81fd8b488565a795e826062da8853.
- GitHub Actions51022295060: build/publish success, Windows Server2022 x64 runner.
- Тесты Windows: graph, engine_session, vst3_host —3/3 PASS. Native UI640x360
  (без перекрытия11кнопок) и device enumeration —PASS. Checks/windows-ci.json.
- VST3 test — настоящая самостоятельно собранная библиотека gain0.25, не Ozone.
- EXE AMD64 и его хеш сверены после скачивания опубликованного релиза.
- Пользовательский Windows11 ПК/аппаратная карта, кабель и сторонние VST3 ещё
  НЕ проверены. Из доступной среды нельзя было управлять native RDP-клиентом.

Готово: ручной DAG, parallel unity sum, компактные draggable блоки, двойной клик
по plugin/source/output, bypass, stereo WASAPI inputs/outputs, выбор буфера,
Float32 метры dBFS, state+JSON+последний конфиг, undo/redo, zoom/search.
В комплекте полный JUCE9.0.7, закреплённый commit и dependency notices.

Уже исправленные ловушки — не возвращать:
- JUCE String(const char*) считает строку ASCII: русские строки нужны fromUTF8.
- setSize в конструкторе до создания canvas вызывает resized/refresh→null crash.
- Failed initial restore блокирует autosave до явного успешного Open/Save;
  повреждённый файл сохраняется побайтно даже после изменений/закрытия.
- Добавление суффикса SaveAs не должно перезаписать другой неподтверждённый путь.
- Все native plugin editors закрываются до уничтожения/rebuild экземпляров.
- При структурных изменениях сначала captureStates, затем копия/undo/stop.
- Grid рисуется только по viewport, длинные схемы не заворачиваются в строки.
- Callback budget не называется CPU системы. Весь тракт не является lock-free.
- JUCE может внутренне открыть fallback после hot-unplug, но running разоружён:
  обработка туда не возобновляется до явного Start.

Следующий этап — реальные Windows11 устройства и Windows VST3 пользователя.
Действуй по 02_PROMPT_FOR_WINDOWS_CHAT.txt. Не теряй конфиги и не меняй системный
аудиомаршрут без согласования. Нельзя считать CI/офлайн-тест аппаратным прослушиванием.
