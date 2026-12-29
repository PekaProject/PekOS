# Обновления PekOS

В окне "О системе" нажмите "Обновления". После установки перезагрузите виртуальный ПК. Если доступа к сети нет, возьмите дискету из [PekOS.zip](https://pekaproject.github.io/PekOS/pekos/PekOS.zip). Приложения обновляются в "Программах". [Dev](https://pekaproject.github.io/PekOS/dev/PekaDev.zip) можно поставить отдельно.

Канал переехал на https://pekaproject.github.io/PekOS. Чтобы перейти со старой установки, обновите мод и загрузитесь с новой системной дискеты. Выберите обновление существующего диска и перезагрузите ПК.

## Для разработчиков

Версии системы и Dev хранятся в [version.h](../system/os/version.h) и [package.app](../system/dev/package.app). После изменения версии зафиксируйте исходники. Для проверки архива из текущего коммита выполните в этом репозитории

```sh
task release:build -- pekos
task release:build -- dev
```

Для Dev нужен LuaJIT 2.1. Сборка использует версии D2 и Computer из peka.lock. Соседние проекты в выпуск не попадут.

## Публикация

Владелец запускает [Обновления PekOS](https://github.com/PekaProject/PekOS/actions/workflows/updates.yml) из main. Для одного пакета выберите pekos или dev, для обоих выберите both. Для приложения используйте app и заполните канал. Пакеты хранятся в ветке pages-packages. Список сторонних [источников](../distribution/sources.json) обновляется в режиме sources.

Перед подписью сверьте хеш коммита, версии, состав артефакта packages и адреса в каталоге. В окружении pekos-signing подписываются только манифесты. Сборка проверяет подписи, сохраняет их в [versions.json](../distribution/versions.json) и передаёт сайт GitHub Pages.

Режим check повторяет проверку без публикации. Если подписи сохранены, а загрузка сайта оборвалась, используйте publish. Для локального восстановления сайта выполните task release:site. Нужна полная история main и pages-packages.

Архивы модов выходят отдельно в [Minecraft](https://github.com/PekaProject/Minecraft/releases) и [VoxelCore](https://github.com/PekaProject/VoxelCore/releases).
