# PekOS

Одна система для Peka в [Minecraft](https://github.com/PekaProject/Minecraft), [VoxelCore](https://github.com/PekaProject/VoxelCore) и [Standalone](https://github.com/PekaProject/Standalone). Графическая оболочка, терминал, сетевые программы и инструменты разработки работают на виртуальном компьютере M1.

![Рабочий стол PekOS](docs/coast.png)

## Установка

Вставьте системную дискету, включите ПК, выберите диск и дождитесь установки. Выньте дискету. После перезагрузки откроется рабочий стол. Обновления доступны в окне "О системе". В "Программах" можно поставить Dev, открыть каталог или выбрать локальный файл .pek.

Если на HDD уже стоит PekOS со старым каналом, вставьте новую дискету, выполните `update A:` и перезагрузите ПК без дискеты. [Как сохранить файлы при обновлении](docs/OS.md#с-дискеты).

[Установочная дискета и готовый HDD](https://pekaproject.github.io/PekOS/pekos/PekOS.zip) · [Dev и исходники](https://pekaproject.github.io/PekOS/dev/PekaDev.zip)

## Сборка

Нужны Python 3.10+, Git, Task, CMake 3.20+, C++17, LLVM и Clang 21. Команда скачивает исходники [D2](https://github.com/PekaProject/D2) и [Computer](https://github.com/PekaProject/Computer) по ревизиям из peka.lock. Повторная сборка использует локальные копии.

```sh
task build
```

Образы появятся в build/os-boot.img и build/pekos-hdd.img. Для архива с дисками выполните task package, для редактора и SDK в гостевой системе выполните task dev:package.

[Работа с системой](docs/OS.md) · [SDK](docs/SDK.md) · [Пакеты](docs/APPS.md) · [Выпуски](docs/RELEASES.md)
