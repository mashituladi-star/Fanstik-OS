# Сборка и запуск Fanstik-OS

## Инструменты

Для сборки нужны:

- Clang/LLVM: `clang`, `lld-link`, `ld.lld`;
- GNU Make;
- Python 3;
- хостовый C-компилятор с именем `cc` (или значение `HOST_CC`);
- для QEMU — `qemu-system-x86_64`;
- для UEFI firmware — OVMF CODE и OVMF VARS.

Хостовая ОС используется только как среда разработки. Сама Fanstik-OS не зависит от Linux-дистрибутива во время выполнения.

## Сборка

Из корня репозитория:

~~~sh
make clean all
~~~

Результаты:

- `build/BOOTX64.EFI` — UEFI PE/COFF application x86_64;
- `build/kernel.elf` — freestanding ELF64 kernel.

Сборка не использует hosted C runtime ядра. Для ядра включены флаги `-ffreestanding`, `-fno-stack-protector`, `-mno-red-zone` и отключены SSE/MMX инструкции.

## Host-side тесты

~~~sh
make test
~~~

Тесты запускаются на хосте и проверяют отдельные алгоритмы, интерфейсы и структуры. Они не исполняют привилегированные инструкции ядра и не подтверждают runtime-корректность IRQ/context switching в QEMU.

Для полной повторяемой проверки используйте:

~~~sh
make clean all test
~~~

## Интерактивный запуск QEMU

Понадобятся QEMU и два файла OVMF: CODE и шаблон VARS. Укажите актуальные пути для своей системы:

~~~sh
OVMF_CODE=/usr/share/OVMF/OVMF_CODE_4M.fd \
OVMF_VARS=/usr/share/OVMF/OVMF_VARS_4M.fd \
make run
~~~

Если файлы находятся в другом месте, замените пути. Скрипт `scripts/run-qemu.sh` проверяет наличие артефактов и файлов прошивки, создаёт ESP и запускает QEMU. Последовательные сообщения загрузчика и ядра выводятся в терминал через COM1.

## Автоматический QEMU smoke-тест

~~~sh
make smoke-qemu
~~~

Цель выполняет чистую сборку с `FANSTIK_ENABLE_SCHED_SELFTEST=1`, создаёт FAT32 ESP, запускает QEMU с OVMF и записывает COM1 в `build/qemu-serial.log`. Скрипт проверяет маркеры входа в ядро, инициализацию PMM/VMM и фактическое выполнение потоков в тесте вытеснения таймером.

Smoke-тест завершает QEMU по timeout после проверки ожидаемых сообщений. Код возврата timeout допустим только в случае, если все обязательные маркеры действительно найдены в serial log.

Переменные окружения:

- `QEMU` — альтернативный исполняемый файл QEMU;
- `OVMF_CODE` — путь к образу прошивки CODE;
- `OVMF_VARS` — путь к шаблону хранилища переменных VARS.

## Команды Make

| Команда | Назначение |
| --- | --- |
| `make` или `make all` | Собрать загрузчик и ядро |
| `make bootloader` | Собрать только UEFI-загрузчик |
| `make kernel` | Собрать только ядро |
| `make test` | Выполнить host-side тесты |
| `make smoke-qemu` | Собрать тестовый вариант и выполнить QEMU smoke-тест |
| `make run` | Интерактивно запустить QEMU |
| `make clean` | Удалить каталог build |

## Диагностика

- `clang was not found` — установите Clang/LLVM.
- `lld-link` или `ld.lld` не найден — установите соответствующие инструменты LLVM.
- `qemu-system-x86_64 not found` — установите QEMU для x86.
- OVMF CODE/VARS не найден — задайте `OVMF_CODE` и `OVMF_VARS`.
- Ошибка в smoke-тесте — откройте `build/qemu-serial.log`; скрипт также выводит журнал при отсутствии обязательного маркера.
- При изменении заголовков Makefile должен иметь соответствующие зависимости, чтобы пересобирать все затронутые объекты.

## Очистка и пересборка

~~~sh
make clean
make all
make test
~~~
