# Аппаратное декодирование H.264 (IVA-HD) на OMAP4 с mainline Linux 7.1

![Обложка: аппаратное декодирование H.264 (IVA-HD) на OMAP4 с mainline Linux](docs/cover.png)

Внешние модули ядра, патчи и скрипты сборки, которые возвращают к жизни видеоблок OMAP4 (IVA-HD) на свежем ядре.
Для тех, кто держит на устройстве с OMAP4 postmarketOS или другую систему на mainline и хочет смотреть 720p, не нагружая процессор.
[English](README.md) | Русский

## Предупреждение: прочитайте до начала

- Нужна **замена boot-образа / дерева устройства (DTB)**. Ошибка может оставить устройство без загрузки.
- Перед прошивкой сохраните копию загрузочного раздела, который работает сейчас, и убедитесь, что сможете прошить его обратно из режима загрузки устройства (мы использовали `heimdall` с ПК). Без этого пути назад не начинайте.
- postmarketOS: обновление пакета, затрагивающего правила udev или прошивки, запускает `mkinitfs`, и при `flash_kernel_on_update=true` он пишет штатный boot-образ поверх вашего. Поставьте `false` в `/etc/deviceinfo` и не полагайтесь только на это: проверяйте раздел после обновлений.
- Падающая прошивка IPU перезапускается по кругу и может повесить всю систему. Первый запуск делайте руками, с отключённым восстановлением (см. ниже).

## Проверено ровно на одном устройстве

Samsung Galaxy Tab 2 10.1 (GT-P5110), OMAP4430, 1 ГБ ОЗУ, Linux 7.1.5, postmarketOS / Alpine, armv7.
Другие платы OMAP4 с IVA-HD: **возможно, не проверяли**. OMAP5 и AM57xx: не проверяли.

## Как устроено

```
mpv-mini (vd_omap_dce + vo_drm_omap)        нужен DRM master
   |
libdce, libmmrpc                            пространство пользователя
   |  /dev/rpmsg-dce, /dev/dce-callback
rpmsg_rpc  (+ rpmsg_core, rpmsg_ns,         внешние модули: kernel/rpmsg
   |          virtio_rpmsg_bus)
omap_remoteproc (с патчем)                  kernel/remoteproc
   |
IPU (два Cortex-M3) с прошивкой TI          в репозитории её нет
   |
IVA-HD  ->  кадры NV12  ->  видеоплоскость omapdrm
```

| Папка | Что внутри |
|---|---|
| `kernel/rpmsg` | стек rpmsg и `rpmsg_rpc` от TI, перенесённые на 7.1 |
| `kernel/remoteproc` | патч `omap_remoteproc` (carveout под vring) |
| `mpv-mini/patches` | пять патчей плеера, накладывать по номерам |
| `mpv-mini/test` | тест учёта буферов кадров |
| `dts` | фрагмент дерева устройства |
| `scripts` | скрипты сборки |

## Что работает, что нет, что не проверено

Работает на тестовом устройстве:

- Декодирование H.264 на IVA-HD, 480p и 720p при 30 кадрах/с, локальные файлы и сетевые потоки.
- Локальный файл 720p60: доигрывает до конца, с потерями кадров (цифры ниже).
- MPEG-TS / HLS (патч 0004).
- Поворот на 180 градусов: `--drm-omap-rotate=180` (патч 0003).

Не работает или с ограничениями:

- **Весь планшет дважды зависал при запуске видео с YouTube** (на тот момент около 9 таких запусков, и ни одного зависания примерно за 30 запусков локальных файлов). Следующие примерно 110 запусков видео его не воспроизвели. Причина не найдена. Мы держим включённым аппаратный сторожевой таймер.
- **Сон сломан** на этом устройстве с этим ядром: после пробуждения не работают Wi-Fi и тачскрин (`brcmfmac: brcmf_sdio_htclk: HT Avail request error: -110`, `rmi4_i2c 2-0020: PM: failed to resume async: error -110`), затем сторожевой таймер перезагрузил планшет.
- 720p60 с YouTube терял около 30% кадров. Мы ограничиваем YouTube 30 кадрами/с.
- Плеер рисует прямо в DRM, поэтому внутри Wayland-композитора не работает. Мы запускаем его на отдельном VT.
- Только один экземпляр плеера одновременно.

Не проверено:

- Кодеки кроме H.264.
- Патч 0005 (`--omap-dce-low-delay`): собирается, на экране не проверялся.
- Фильм целиком в 720p. Картинку и звук долгого прогона на глаз и на слух не оценивали.
- `dts/omap4-ivahd.dtsi` в читаемом виде на железе не загружался. Загружали декомпилированный DTB, в который те же свойства вписаны руками.
- `scripts/build-userspace.sh` составлен из наших рабочих команд и в таком виде с нуля не запускался. `scripts/build-kernel-modules.sh` проверен: пять модулей, без предупреждений, версии символов совпали с нашей прежней сборкой.

## Замеры

Условия: GT-P5110, Linux 7.1.5, `mpv --no-config --vo=drm_omap`, панель 1280x800, плеер на своём VT, рабочий стол неактивен. Без звука, если не указано иное.

| Что играли | Длительность | Результат |
|---|---|---|
| 480p30 H.264 High, файл | 60 с | 30 кадров/с, 0 потерь, mpv 16-17% CPU, общая память 45 МБ, 60 C |
| 720p30, файл | 60 с | 30 кадров/с, 0 потерь, mpv 16-17% CPU, общая память 83 МБ, 62 C |
| 720p30, поворот 180, звук ALSA 48 кГц | 5 мин | 0-1 потеря, mpv около 31% CPU, до 57 C, расхождение звука и видео меньше 0,5 мс |
| 720p60, файл | 180 с | потеряно 111 кадров из примерно 10800 |
| 720p30 с YouTube по сети | 60 с | 30 кадров/с, 0 потерь, mpv 17-21% CPU |
| фильм 480p, 96 минут: с YouTube по сети, со звуком, запущен нашей обёрткой (в репозитории её нет), а не `mpv --no-config` | 5753 с | 0 потерь, расхождение звука и видео не больше 2 мс, до 58,5 C |

720p60 с YouTube до патча 0002: за первые 20 с потеряно 26 кадров, на 22-й секунде воспроизведение встало с `Failed get video buffer`.

## Требования

- Ядро 7.1.x с `REMOTEPROC`, `OMAP_REMOTEPROC=m`, `OMAP_IOMMU`, почтовыми ящиками OMAP, `VIRTIO`, `CMA`, `DMA_CMA`, omapdrm и `MODULES`. В нашем ядре `RPMSG` **не** был включён; если у вас включён, эти модули будут конфликтовать со встроенными.
- Настроенное дерево сборки ядра с `Module.symvers` (модули должны совпадать по vermagic и CRC символов) и исходники ядра. Мы собирали LLVM 22.1.8.
- Отводится около 155 МБ ОЗУ: 90 МБ буферов ввода-вывода и 1 МБ vring отнимаются у Linux, плюс пул CMA 64 МБ.
- Прошивка IPU (см. «Прошивка»).
- Для пользовательской части: система armv7 или chroot с gcc (у нас GCC 15), make, autoconf, automake, libtool, pkgconf, patch и файлы разработки libdrm, alsa-lib, libass, lua 5.1, zlib, openssl, заголовки Linux. Этот список на чистой системе не проверялся.

## Установка

### 1. Модули ядра

```sh
scripts/build-kernel-modules.sh /path/to/kernel-build /path/to/kernel-source /path/to/out ARCH=arm LLVM=1
```

Установка на устройстве:

- `omap_remoteproc.ko` в `/lib/modules/<версия>/updates/`
- четыре модуля rpmsg в `/lib/modules/<версия>/extra/`
- выполнить `depmod`
- до первого удачного запуска внести модули rpmsg в чёрный список в `/etc/modprobe.d/`

### 2. Дерево устройства

Положите `dts/omap4-ivahd.dtsi` рядом с `.dts` вашей платы, подключите в конце через `#include`, соберите DTB и вставьте в boot-образ так, как это делает ваш дистрибутив. **См. предупреждение вверху.**

- `ipu-vring@98800000` (1 МБ, `no-map`): vring и буфер vdev. Патченый `omap_remoteproc` берёт её как вторую запись `memory-region`.
- `ipu-iobufs@b4000000` (90 МБ, `no-map`): буферы ввода-вывода прошивки. Должны совпадать с таблицей ресурсов прошивки.
- `ipu-memory@9a000000` (64 МБ, `shared-dma-pool`): пул CMA под код и данные прошивки.
- `&ipu`: включает IPU, перечисляет три области, `ti,timers` (timer3) и `ti,watchdog-timers` (timer9, timer11).
- `&timer3`: `ti,timer-alwon`.
- `&vio`: `regulator-always-on`, `regulator-boot-on`. Без этого ядро отключает питание IVA-HD.

Адреса подобраны под плату с 1 ГБ, у которой загрузочный framebuffer лежит по `0xbef00000`. На другой плате сверьте их со своей картой памяти.

### 3. Прошивка

Прошивка **не входит** в репозиторий, и ссылку на бинарный файл мы не даём. IPU загружает `/lib/firmware/omap4-ipu-fw.xem3`.

В штатной таблице ресурсов буферы ввода-вывода (90 МБ) стоят по физическому адресу `0xba300000`. На этом планшете такой диапазон наезжает на загрузочный framebuffer по `0xbef00000`, поэтому на нашем устройстве буферы были на `0xb4000000`, и фрагмент дерева устройства выше рассчитан на этот адрес.

Путь получить такую прошивку: собрать её из исходников.

- Скрипт сборки: `ti-ducati-fw` от MobiAqua (коммит `91a8289`). Он скачивает инструменты TI и несколько деревьев исходников, в том числе `ti-ipumm` (https://github.com/mobiaqua/ti-ipumm).
- В `ti-ipumm`, в файле `platform/ti/dce/baseimage/custom_rsc_table_omap4_ipu.h` (коммит `3783a4c584641408323fb6b3ee80879274616aa9`), замените константу физического адреса `PHYS_MEM_IOBUFS` с `0xBA300000` на `0xB4000000`. `IPU_MEM_IOBUFS` (`0x88000000`, адрес с точки зрения IPU) и `IPU_MEM_IOBUFS_SIZE` (90 МБ) не трогайте.
- **Сборку прошивки из исходников мы не проверяли.** Замеры выше сделаны с прошивкой, у которой буферы на `0xb4000000`. В готовом файле TI без изменений они на `0xba300000`, поэтому с ним этот device tree не совпадёт. Приложенная к готовому файлу TI Text File License (`ipu-fw.licenses`) разрешает использовать его только без изменений.
- **Лицензии проверьте сами** до того, как использовать или передавать прошивку.

### 4. Первый запуск

После загрузки с новым DTB, от root, пока файла прошивки ещё нет в `/lib/firmware`:

```sh
modprobe rpmsg_core && modprobe rpmsg_ns && modprobe virtio_rpmsg_bus && modprobe rpmsg_rpc
echo disabled > /sys/kernel/debug/remoteproc/remoteproc0/recovery
cp your-omap4-ipu-fw.xem3 /lib/firmware/omap4-ipu-fw.xem3
echo start > /sys/class/remoteproc/remoteproc0/state
```

При отладке мы сразу после запуска убирали файл из `/lib/firmware`, чтобы неудачная настройка не загрузила его при следующем старте системы.

(Чёрный список в `modprobe.d` не мешает явному `modprobe` по имени. Проверьте номер своего экземпляра `remoteproc`.)

Удачный запуск в `dmesg` выглядит так, и появляются `/dev/rpmsg-dce` и `/dev/dce-callback`:

```
remoteproc remoteproc0: remote processor 55020000.ipu is now up
rpmsg_rpc virtio0.rpmsg-rpc.-1.101: published functions = 4
rpmsg_rpc virtio0.rpmsg-rpc.-1.102: published functions = 9
```

Дайте плееру доступ к этим двум файлам устройств (у нас права 0666 через udev). Файл правил с нашего устройства, `/etc/udev/rules.d/91-dce.rules`:

```
KERNEL=="dce-callback", MODE="0666"
KERNEL=="rpmsg-dce", MODE="0666"
```

Службы, которая запускает IPU при загрузке, в этом репозитории нет. Упавший IPU без перезагрузки у нас не поднимался.

### 5. Пользовательская часть

```sh
mkdir src && cd src
git clone https://github.com/mobiaqua/ti-libmmrpc && git -C ti-libmmrpc checkout f055cbf0e3644593a1034c6eb2b9d1126d447df2
git clone https://github.com/mobiaqua/ti-libdce && git -C ti-libdce checkout 5edaf7e20e0bc04f61a2509ea5eafc4177bd13a5
git clone https://github.com/FFmpeg/FFmpeg ffmpeg && git -C ffmpeg checkout c28527e3f44dabb04c45ca7101590c0106be9762
git clone https://github.com/mobiaqua/mpv-mini && git -C mpv-mini checkout 9304d7950f8cae67d764f9089b582bb7cd7e8bfe
cd ..
scripts/build-userspace.sh src /opt/iva
```

Бинарные файлы собираются с ключом FFmpeg `--enable-nonfree` и годятся только для личного использования.

### 6. Воспроизведение

Из root-оболочки, на свободном VT, где дисплей не занят композитором:

```sh
openvt -c 8 -f -s -w -- /opt/iva/bin/mpv --no-config --vo=drm_omap \
    --ao=alsa --audio-device=alsa/plughw:0,0 FILE
chvt 7    # обратно на VT рабочего стола
```

Номера VT и звуковое устройство взяты с нашего планшета. Добавьте `--drm-omap-rotate=180`, если панель стоит вверх ногами.

## Откат

- Boot-образ: прошить сохранённый загрузочный раздел из режима загрузки.
- Модули: удалить установленные `.ko` (`updates/omap_remoteproc.ko` и четыре rpmsg), выполнить `depmod`.
- Прошивка: удалить `/lib/firmware/omap4-ipu-fw.xem3`.
- Пользовательская часть: удалить папку установки.

## Частые проблемы: все стены, в которые мы упёрлись, по порядку

Тексты ошибок скопированы из наших журналов.

### 1. Прошивка IPU падает сразу после старта

```
omap-iommu 55082000.mmu: iommu fault: da 0xaa0f4080 flags 0x0
remoteproc remoteproc0: crash detected in 55020000.ipu: type mmufault
remoteproc remoteproc0: crash detected in 55020000.ipu: type fatal error
```

и дальше `handling crash #N` сотни раз. Причина: таблица ресурсов просит vring с `da = ANY`, ядро берёт их из CMA (`0x9a0...`), а IOMMU блока IPU это не отображает. Прошивка ищет адрес внутри своих физических диапазонов `devmem`. Правка: патч из `kernel/remoteproc`, который кладёт vring по физическим `0x98800000` / `0x98804000` с `da == pa`. (Адреса сбоев бывают разными; по ходу отладки мы видели также `da 0x8020b540` и `da 0x377060`, не все из них прослежены до этой причины.)

### 2. Прошивка работает, первый вызов кодека зависает

Единственный намёк в журнале ядра, через несколько секунд после загрузки:

```
VIO: disabling
```

Причина: на этой плате линия `VIO` микросхемы TWL6032 питает IVA-HD (VDD_IVA), а Linux отключает её как неиспользуемую. Прошивка зависает при запуске IVA-HD. Правка: `&vio` в дереве устройства.

### 3. mpv падает (сборка GCC 15)

GCC 15 больше не обнуляет объединение целиком при `{0}`. Правка: `-fzero-init-padding-bits=unions` (скрипт сборки добавляет его вместе с `-DNDEBUG`). Текст падения мы не сохранили.

### 4. Oops ядра на первом декодированном кадре

```
Unable to handle kernel paging request at virtual address bf5d3024 when read
PC is at rppc_xlate_buffers+0x32c/0x8c4 [rpmsg_rpc]
```

Причина: omapdrm экспортирует буферы, отображённые через DMM/TILER, по адресу TILER, `struct page` за ними нет, а использовался `kmap`. Правка: `ioremap_wc()` для таких страниц (уже в `kernel/rpmsg`). После oops модуль не выгружался, а мёртвый плеер держал DRM master и около 330 МБ памяти: нужна перезагрузка.

### 5. Fatal Error на первом кадре, `could not remap`

```
omapdrm omapdrm.0: could not remap: -12 (3)
rpmsg-rpc rpmsg-dce: error from rproc_pa_to_da, rproc = c0861e29, pa = 0xae4bc000 ret = -22
rpmsg-rpc rpmsg-dce: failed to translate all pointers for remote core!
```

и в mpv: `VIDDEC3_process() Fatal Error`. Причина: плеер создавал dumb-буферы NV12 как `width=1, height=size`; omapdrm выравнивает шаг строки до 8 байт, поэтому каждый буфер был в 8 раз больше, и место TILER (около 128 МБ) кончалось. Правка: патч 0001. Та же ловушка есть в других программах, которые выделяют на omapdrm dumb-буферы с `width=1`.

### 6. Воспроизведение встаёт с `Failed get video buffer`

Кадры, выброшенные до показа, не возвращались в пул. Правка: патч 0002.

### 7. `Unsupported codec id: 0000001b` на HLS / MPEG-TS

MPEG-TS кладёт тип потока в `codec_tag`. Правка: патч 0004.

## Лицензия

У разных частей разные лицензии, см. [LICENSE](LICENSE), [NOTICE](NOTICE) и [THIRD-PARTY.md](THIRD-PARTY.md).
Код ядра: GPL-2.0. Патчи mpv: LGPL-2.1-or-later. Наши скрипты и документация: Apache-2.0.

Copyright 2026 Minison434. Made with Claude, an AI model by Anthropic. Not affiliated with or endorsed by Anthropic.

<!-- SPDX-License-Identifier: Apache-2.0 -->
