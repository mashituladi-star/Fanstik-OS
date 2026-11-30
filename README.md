# Fanstik-OS

**Самостоятельная операционная система x86_64 UEFI, разрабатываемая с нуля на C и Assembly.**

Fanstik-OS не является дистрибутивом Linux, форком Linux или оболочкой другой ОС. Цель проекта — собственные загрузчик, ядро, системные подсистемы, драйверы, файловая система, пользовательская среда, графический desktop и установщик.

> **Статус:** ранняя экспериментальная разработка. UEFI-загрузчик загружает ELF64-ядро, передаёт boot-info и запускает раннюю инициализацию. В ядре есть базовые реализации PMM/VMM/heap, GDT/IDT, PIC/PIT и scheduler. Однако устойчивый QEMU runtime после дальнейшей инициализации пока не подтверждён: зарегистрированная syscall-инфраструктура не активирует аппаратный SYSCALL, User Mode отсутствует, а reported #XF (vector 19) требует диагностики. ОС не пригодна для повседневного использования.

## Язык

Исходный код, идентификаторы, системные сообщения и технические названия преимущественно на английском. Документация Markdown ведётся на русском.

## Принципы

- Независимость от ядра Linux и дистрибутивов.
- x86_64 и только UEFI; Legacy BIOS не поддерживается.
- Модульная архитектура, freestanding C/Assembly.
- Проверяемые этапы и честный статус реализации.
- Безопасность и устойчивость рассматриваются с ранних этапов.

## Текущие компоненты

| Компонент | Статус |
|---|---|
| UEFI PE/COFF загрузчик | Реализован |
| Чтение kernel.elf с ESP и базовая ELF-проверка | Реализовано |
| Передача boot-info и ExitBootServices | Реализовано |
| Kernel ELF64 | Собирается |
| GDT/IDT и обработчики исключений | Базовая реализация; runtime требует проверки |
| PMM | Реализация есть; host-side тесты |
| VMM раннее identity mapping первых 4 GiB | Реализация есть; host-side тесты |
| Page-granular heap | Реализация есть; host-side тесты |
| PIC/PIT/spinlock | Реализация есть; runtime-проверка ограничена |
| Kernel-thread scheduler/context switch | Код есть; требуется QEMU runtime-проверка |
| Syscall handlers/dispatcher | Заготовка зарегистрированных обработчиков; аппаратный entry выключен |
| GDT User segments, TSS descriptor/TR, Ring 3 | Не реализованы |
| VFS, storage drivers, filesystem | Не реализованы |
| Networking/internet | Не реализованы |
| GUI/Desktop, applications | Не реализованы |
| Live ISO/installer | Не реализованы |

## Собственные типы файлов Fanstik

Планируемые расширения: `.vyrka`, `.orveth`, `.sylqen`, `.drazik`, `.qelvar`, `.nethra`, `.aunvek`, `.moryth`, `.kavryn`, `.thavik`. Пока это концепция и документация, не готовые бинарные форматы. Подробности: [docs/FILE_FORMATS.md](docs/FILE_FORMATS.md).

## Структура репозитория

- `boot/uefi/` — UEFI загрузчик.
- `include/fanstik/` — общие интерфейсы.
- `kernel/arch/x86_64/` — низкоуровневый CPU-код.
- `kernel/core/` — ядро и ранняя инициализация.
- `kernel/mm/` — память.
- `kernel/sched/` — планировщик.
- `kernel/drivers/` — ранние драйверы.
- `scripts/` — сборка образов и запуск QEMU.
- `tests/` — host-side тесты.
- `docs/` — документация на русском.

## Сборка

Необходимы Clang/LLVM (`clang`, `lld-link`, `ld.lld`), Make и host C compiler (`cc`).

```sh
make clean all test
```

Команды Make:

```sh
make                 # собрать EFI и ядро
make bootloader      # только UEFI приложение
make kernel          # только ядро
make test            # host-side тесты
make run             # запуск QEMU/OVMF
make clean           # удалить build/
```

Для запуска требуется QEMU x86_64 и OVMF UEFI. При необходимости:

```sh
OVMF_CODE=/path/to/OVMF_CODE.fd OVMF_VARS=/path/to/OVMF_VARS.fd make run
```

`make run` создаёт ESP-образ с `EFI/BOOT/BOOTX64.EFI` и `kernel.elf`. Диагностика выводится в COM1. Запуск QEMU не считается успешным только по факту появления окна: проверяйте serial output и статус в [docs/STATUS.md](docs/STATUS.md).

## Документация

- [Состояние проекта](docs/STATUS.md)
- [Архитектура](docs/ARCHITECTURE.md)
- [Дорожная карта](docs/ROADMAP.md)
- [Сборка](docs/BUILDING.md)
- [Разработка](docs/DEVELOPMENT.md)
- [Файловые форматы](docs/FILE_FORMATS.md)
- [Файловая система](docs/FILESYSTEM.md)
- [Сеть](docs/NETWORKING.md)
- [Установка](docs/INSTALLATION.md)

## Цель

Долгосрочно — собственная ОС с постоянным хранилищем, процессами в User Mode, сетевым стеком и интернетом, графической средой, проводником, настройками, приложениями, Live-средой и установщиком. Эти возможности пока находятся в планах.

Лицензия: MIT.
