# Сборка и запуск

## Инструменты

- Clang/LLVM: `clang`, `lld-link`, `ld.lld`.
- GNU Make.
- Host C compiler (`cc`) для тестов.
- Для QEMU runtime: `qemu-system-x86_64`, UEFI OVMF CODE/VARS firmware.

Хостовая ОС — только среда разработки. Fanstik-OS не использует ядро или runtime хостового дистрибутива.

## Сборка и тесты

В корне репозитория:

```sh
make clean all test
```

Артефакты:
- `build/BOOTX64.EFI` — UEFI x64 boot app.
- `build/kernel.elf` — freestanding ELF64 kernel.

Host-side тесты выполняются на хосте и не доказывают корректность выполнения ядра на CPU/в QEMU.

## Запуск в QEMU

Укажи путь к UEFI firmware. В зависимости от дистрибутива/установки файлы OVMF могут располагаться в разных каталогах:

```sh
OVMF_CODE=/path/to/OVMF_CODE.fd OVMF_VARS=/path/to/OVMF_VARS.fd make run
```

QEMU script создаёт FAT ESP с `EFI/BOOT/BOOTX64.EFI` и `kernel.elf`. Serial output (COM1) — главный источник диагностики раннего boot. Сохраняй полный лог, command line, OVMF и QEMU version при сообщении об ошибке.

Не считать runtime успешным только по сборке. Smoke criteria должны проверяться по serial output; текущий runtime после ранней инициализации имеет известный reported #XF blocker и требует воспроизводимой диагностики.

## Собственные форматы

Fanstik extensions описаны в `FILE_FORMATS.md`, но пока не используются как реальные бинарные форматы загрузки или пакетов.

## Очистка

```sh
make clean
make all test
```
