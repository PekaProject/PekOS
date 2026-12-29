# SDK приложений PekOS

[English](../SDK.md) · Русский

Счётчик можно написать [на C](../../system/examples/desk/counter.c) или [на Lua](../../system/examples/dev/counter.lua). В обоих случаях окно рисует один и тот же рабочий стол. Исходник Lua запускается на чистой PekOS. Для сборки внутри системы нужен [Dev](DEVELOPMENT.md).

## Ресурсы и настройки

Ищите ресурсы рядом с программой. Настройки храните отдельно, чтобы пользователь мог перенести приложение на другой ПК или заменить его при обновлении.

```lua
local pek = require("pek")
local icon = assert(pek.resource("icon.bmp"))
local path = assert(pek.profile("mayak", "prefs.txt", true))
local data, serial = pek.read(path)
if not data and serial == -2 then
    assert(pek.save(path, "color=teal\n"))
elseif not data then
    print("Ошибка чтения", serial)
else
    print(data)
end
```

`pek.resource` отсчитывает путь от `arg[0]`. Для исходника это файл `.lua`, после сборки это `.d2`. Для `require("part")` рядом с программой ищутся `part.lua` и `part/init.lua`. Копируйте их вместе с приложением. Обычные относительные имена при открытии файла отсчитываются от рабочей папки.

В C подключите [pek_app.h](../../system/sdk/include/pek_app.h) и [pek_file.h](../../system/sdk/include/pek_file.h). Для пути нужен массив `char path[256]`. Строки в путях не содержат нулевых байтов. В данных допустимы любые байты.

| Lua | C | Что возвращается в Lua |
| --- | --- | --- |
| `pek.cwd()`, `pek.path(name)` | `d2_getcwd`, `pek_path` | Рабочая папка, полный путь с разделителем `/` |
| `pek.resource(name)` | `pek_resource` | Путь к ресурсу программы |
| `pek.profile(id,name,create)` | `pek_profile` | `C:/home/config/id/name`. Флаг `true` создаёт папки |
| `pek.mkdir(path)`, `pek.stat(path)` | `mkdir`, `stat` | При создании 0. При запросе тип `"file"` или `"dir"` и размер |
| `pek.next(path,cursor)` | `d2_next` | Следующий курсор, имя, тип и размер. Начните с 0, в конце нет значений |
| `pek.drive("S")` | `d2_disk_info` | Таблица с полями `generation`, `mounted`, `writable`, `shared`, `boot`, `sectors`, `free_bytes`, `free_entries`, `revision` |
| `pek.read(path)` | `pek_read(path,&serial,buf)` | Содержимое и номер подключения диска. В C результатом служит длина |
| `pek.save(path,bytes)` | `pek_save(path,bytes,n,NULL,0,0)` | 0 при создании или замене |

При ошибке функции модуля `pek` возвращают `nil` и отрицательный код. В C его возвращают сами функции SDK, а `stat` и `mkdir` устанавливают `errno`. Передача неверного типа или нулевого байта в имени вызывает ошибку Lua.

## Сохранение после правки

```lua
local original, serial = pek.read(path)
if not original then return nil, serial end
local changed = original:gsub("color=teal", "color=mint")
local ok, err = pek.save(path, changed, original, serial)
if not ok then
    print("Правки остались в памяти", err)
end
```

В C передайте `pek_save(path,changed,n,original,length,serial)`. Нужен исходный текст целиком. Если файл удалён, изменился или диск заменён, проверка вернёт `-116`. Занятый файл может вернуть `-16`. Предложите сохранить правки под другим именем. Следующую правку сравнивайте с последней сохранённой версией.

Предел документа равен `pek.LIMIT` или `D2_CALL_MAX`, 32 КиБ. В C выделите столько байт для `pek_read`, даже для короткого файла. Функция не дописывает нулевой байт. Для больших файлов читайте порциями через `io.open` или `fopen`. При работе с общим диском проверьте наличие носителя и обрабатывайте ошибку самой операции.

## Связь между программами

В C эти функции объявлены в [d2_os.h](../../system/sdk/include/d2_os.h). Для двусторонней связи запустите помощника через `pek.link`. В родительской программе полученный номер процесса служит адресом. В помощнике адрес родителя равен 0.

| Lua | C | Результат в Lua |
| --- | --- | --- |
| `pek.exec(path,args,background)` | `d2_exec` | Код завершения программы или номер фонового процесса при `true` |
| `pek.link(path,args)` | `d2_start_linked` | Номер дочернего процесса с каналом связи |
| `pek.job(pid)` | `d2_job_info` | Поля `name`, `pid`, `instance`, `ram`, `steps`, `steps_hi`, `polls`, `background`, `waiting` |
| `pek.post(pid,bytes)` | `d2_post` | 0 при отправке. До чтения предыдущего сообщения канал занят |
| `pek.receive(pid)` | `d2_receive` | Строка байтов. Пока нет сообщения, нет и возвращаемых значений |
| `pek.clip_set(bytes)`, `pek.clip_get()` | `d2_clip_set`, `d2_clip_get` | Число записанных байтов, содержимое буфера |

Сообщение занимает от 1 байта до 32 КиБ. Буфер обмена доступен родителю и связанным окнам. Пустая строка очищает его. Пока вы ждёте ответ, обрабатывайте события окна или уступайте время через `d2.sleep(10)`.

## Сеть

В C подключите [d2_net.h](../../system/sdk/include/d2_net.h), в Lua используйте `local net = require("net")`. В Dev есть [выбор Wi-Fi](../../system/examples/dev/wifi.lua), [запрос HTTP](../../system/examples/dev/web.lua) и [эхо-сервер](../../system/examples/dev/echo.lua). Сначала проверьте `flags` [сетевого адаптера](https://github.com/PekaProject/Peka-Computer/blob/main/docs/ru/ABI.md#сетевой-адаптер). Доступ к внешней сети зависит от хоста.

| Назначение | C | Lua |
| --- | --- | --- |
| Адаптер и соседи | `d2_net_config`, `d2_net_peer`, `d2_net_lookup` | `config()`, `peers()`, `lookup(name)` |
| Wi-Fi | `d2_wifi_scan`, `d2_wifi_join`, `d2_wifi_leave`, `d2_wifi_saved`, `d2_wifi_forget` | `wifi()`, `join(ssid [, password])`, `leave()`, `saved()`, `forget(ssid)` |
| Поток LAN | `d2_net_listen`, `d2_net_connect`, `d2_net_accept` | `listen(port)`, `connect(host, port)`, `accept(fd)` |
| Дейтаграммы LAN | `d2_net_udp`, `d2_net_sendto`, `d2_net_recvfrom` | `udp([port])`, `sendto(fd, host, port, bytes)`, `recvfrom(fd)` |
| Чтение и запись | `d2_net_read`, `d2_net_write` | `read(fd [, limit])`, `write(fd, bytes)` |
| События и закрытие | `d2_net_wait`, `d2_net_address`, `d2_net_close` | `wait(fd, events [, ms])`, `address(fd)`, `close(fd)` |
| Внешний клиент | `d2_tcp_connect`, `d2_udp_connect` | `tcp_connect(host, port)`, `udp_connect(host, port)` |
| Внешний сервер | `d2_tcp_open`, `d2_udp_open` | `tcp_open(port)`, `udp_open(port)` |
| HTTP(S) | `d2_http_open`, `d2_http_status`, `d2_http_headers` | `http(method, url [, body, headers, ms])`, `status(fd)`, `headers(fd)` |

Программа передаёт `D2_NETWORK` через порт 33. В `flags` передаётся операция `D2N_*`, в `fd` дескриптор, в `pos` параметр операции. При обращении к порту 37 ядро указывает PID владельца сокета.

### Wi-Fi

[Драйвер](../../system/os/wifi.c) хранит до восьми профилей на загрузочном диске и восстанавливает подключение после сна. Для работы с профилями есть `D2N_WIFI_JOIN`, `D2N_WIFI_FORGET`, `D2N_WIFI_SAVED`. Ядро добавляет бит `D2_WIFI_SAVED` (8).

`wifi()` возвращает список сетей с полями `ssid`, `locked`, `saved` и `active`. `saved()` возвращает имена сохранённых сетей в порядке выбора. Пароли в списках отсутствуют. Бит 64 (`D2_NET_WIFI`) у адаптера означает, что он сейчас использует Wi-Fi.

При выборе сети из окна сохраните номер списка через `d2_wifi_revision()`, затем вызовите `d2_wifi_scan`. Передайте этот номер в `d2_wifi_join_at(ssid, password, revision)` или `d2_wifi_leave_at(revision)`. Код -116 означает, что во время выбора список изменился. Обновите список и предложите выбрать заново. Для подключения по известному имени без открытого списка остаётся обычный `d2_wifi_join` с нулевой ревизией.

### Сокеты

Результат C при ошибке отрицательный. Lua возвращает `nil, код`. Адрес сокета - два значения `host, port`. `recvfrom` возвращает `bytes, host, port`. C получает адрес и данные через `d2_datagram`. Порт 0 у `udp` выбирается автоматически. Адрес `255.255.255.255` доставляет сообщение другим ПК текущей линии. TCP-сервер вызывает `accept` после готовности чтения. Для внешнего клиента UDP достаточно `write` и `read`, для сервера нужны `recvfrom` и `sendto`.

1. Внешний вызов возвращает дескриптор ещё до выдачи разрешения. Проверьте `ASK`, затем ждите `READY`. Для HTTP после этого доступны статус, заголовки и тело через `read`. Входные заголовки передаются одной строкой с разделителем `\n`. В C порядок параметров у `d2_http_open` - метод, URL, заголовки, тело, размер тела, таймаут
2. `wait` возвращает пересечение маски и готовых событий. `IN=1` - есть данные, конец потока или новый клиент. `OUT=2` - есть место для отправки. `READY=4` - соединение установлено или запрос завершён. `ASK=8` - нужно подтверждение пользователя. В C добавьте к имени `D2_NET_`. Ноль мс означает немедленную проверку. Положительное ожидание до 60 000 мс усыпляет процесс. Нулевой результат означает, что срок истёк
3. Поток может принять или выдать часть данных. Повторите операцию для остатка. Пустая строка при чтении потока означает конец данных. При `-11` ждите готовности нужного направления. У UDP сохраняются границы пакетов. Слишком длинная для буфера дейтаграмма удаляется с ошибкой `-90`
4. Закройте дескриптор, когда закончили. При выходе из процесса ОС освобождает его сокеты. При восстановлении старый номер возвращает `-9`. Если нужна связь, откройте сеанс заново

## USB

Подключите [pek_usb.h](../../system/sdk/include/pek_usb.h) или [модуль usb](../../system/dev/lua/usb.c). Передайте имя протокола устройства. Порт 0 выбирает первый подходящий разъём. После замены устройства откройте его заново. Дескриптор сохраняет поколение подключения.

| Lua | C | Результат |
| --- | --- | --- |
| `usb.open(protocol,port)` | `pek_usb_find(protocol,port,&device)` | В Lua объект с полями `protocol`, `port`, `version`. В C заполняется `d2_device` |
| `device:call(op,bytes)` | `pek_usb_call(&device,op,buf,n,cap)` | До 4096 байт. В C ответ заменяет запрос в том же буфере, функция возвращает длину |
| `device:poll()` | `pek_usb_call(&device,D2_USB_EVENT,buf,0,cap)` | Следующее событие устройства, `-11` при пустой очереди |
| `usb.change()` | `pek_usb_next(&event)` | Смена устройства. В Lua номер порта и `"add"`, `"shared"` или `"remove"` |

Для текстовых протоколов `device:query(command,...)` вызывает операцию 1. Поля разделены табуляцией, пустые поля и нулевые байты запрещены. Lua возвращает до 32 значений и преобразует числовые поля в числа. Пустой ответ даёт `true`.

## Другие службы

- [Окна, события и диалоги](DESK.md#протокол-окна), [вызовы Lua](../../system/dev/README.ru.md#гостевой-sdk-lua) и [палитра с буфером обмена](../../system/os/apps/demo/src/palette.lua)
- В [d2_os.h](../../system/sdk/include/d2_os.h) есть `d2_command_key()` для сочетаний клавиш и `d2_yes()` для подтверждений на русской и английской раскладках. При вводе текста сохраняйте исходный символ.
- Для [сигнала микрофона](https://github.com/PekaProject/Peka-Computer/blob/main/docs/ru/DEVICES.md#вход-pcm) проверьте `D2_AUDIO_INPUT`. В оконной программе вызовите `d2_audio_acquire()` перед захватом и `d2_audio_release()` при выходе, в том числе при ошибке. Пример есть в [осциллографе](../../system/os/apps/demo/src/scope.c).
- [Разбор JSON в C](../../system/sdk/include/pek_json.h) и [клиент GitHub на Lua](../../system/os/apps/demo/src/github.lua)
