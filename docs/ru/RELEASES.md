# Выпуски PekOS

[English](../RELEASES.md) · Русский

Для обновления откройте [О системе](OS.md#обновление-установленного-пк) или загрузитесь с дискеты из [PekOS.zip](https://pekaproject.github.io/PekOS/pekos/PekOS.zip). После установки перезагрузите виртуальный ПК. У приложений и [Dev](https://pekaproject.github.io/PekOS/dev/PekaDev.zip) свои [обновления](APPS.md).

В архиве есть [инструкция по загрузке](../../system/README.ru.md) с каждого образа.

## Проверка сборки

Версии системы и Dev хранятся в [version.h](../../system/os/version.h) и [package.app](../../system/dev/package.app). После изменения версии зафиксируйте исходники. Для проверки архива из текущего коммита выполните в корне проекта одну из команд.

```sh
task release:build -- pekos
task release:build -- dev
```

Для Dev нужен LuaJIT 2.1. Сборка использует версии D2 и Peka Computer из [peka.lock](../../peka.lock). Соседние проекты в выпуск не попадут.

## Публикация

Владелец запускает [Обновления PekOS](https://github.com/PekaProject/PekOS/actions/workflows/updates.yml) из `main`. Для одного пакета выберите `pekos` или `dev`, для обоих выберите `both`. Для приложения используйте `app` и укажите канал. Пакеты хранятся в ветке `pages-packages`. Список сторонних [источников](../../distribution/sources.json) обновляется в режиме `sources`.

Перед подписью сверьте хеш коммита, версии, состав артефакта `packages` и адреса в каталоге. В окружении `pekos-signing` подписываются только манифесты. Сборка проверяет подписи, сохраняет их в [versions.json](../../distribution/versions.json) и передаёт сайт GitHub Pages.

Режим `check` повторяет проверку без публикации. Если подписи сохранены, а загрузка сайта оборвалась, используйте `publish`. Для локального восстановления сайта выполните `task release:site`. Нужна полная история `main` и `pages-packages`.
