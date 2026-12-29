<h1 align="center">PekOS</h1>

<p align="center"><a href="README.md">English</a> · Русский</p>

PekOS - операционная система для [платы M1](https://github.com/PekaProject/Peka-Computer/blob/main/README.ru.md). Загрузитесь с дискеты, откройте терминал и напишите первую программу на Lua. В Dev есть редактор кода и компилятор C. С их помощью можно собрать PekOS прямо в PekOS.

[Скачать образы дисков](https://pekaproject.github.io/PekOS/pekos/PekOS.zip) · [Руководство](docs/ru/OS.md) · [Dev](docs/ru/DEVELOPMENT.md) · [SDK](docs/ru/SDK.md)

![Рабочий стол PekOS](docs/coast.png)

## Первый запуск

Для установки на пустой диск загрузитесь с `install.img`. После установки извлеките дискету и перезагрузите компьютер. Можно сразу открыть готовый `hdd.img` в [Standalone](https://github.com/PekaProject/Peka-Standalone/blob/main/README.ru.md).

Обновления доступны в окне **О системе**. Если на ПК ещё старый канал обновлений, вставьте новую дискету, выполните `update A:` и [перезагрузитесь без дискеты](docs/ru/OS.md#с-дискеты).

## Сборка

```sh
task build
```

Понадобятся Git, Python 3.10+, [Task](https://taskfile.dev/) и [инструменты D2](https://github.com/PekaProject/D2/blob/main/docs/ru/D2CC.md). Task скачает версии D2 и Peka Computer из [peka.lock](peka.lock) и соберёт образы `build/os-boot.img` и `build/pekos-hdd.img`.

[Оконные приложения](docs/ru/DESK.md) · [Пакеты](docs/ru/APPS.md) · [Выпуски](docs/ru/RELEASES.md) · [Лицензия](LICENSE) · [Графика и звук](system/ASSETS.md)
