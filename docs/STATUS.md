# Текущее состояние Fanstik-OS

Дата аудита: 2026-11-30.

Статусы здесь основаны на просмотре исходного кода, документации и конфигурации CI. В рамках этого исправления сборка/запуск в локальном QEMU не выполнялись; результаты runtime ниже не считаются независимо подтверждёнными.

## Реализовано в коде

### Загрузчик и сборка
- UEFI x86_64 приложение PE/COFF.
- Сборка freestanding ELF64 ядра и linker script.
- Создание FAT32 ESP и стандартного пути `EFI/BOOT/BOOTX64.EFI`.
- Чтение `kernel.elf` через UEFI Simple File System.
- Базовая проверка ELF64 и сегментов, загрузка, GOP/ACPI RSDP, карта памяти, стек.
- `ExitBootServices` и передача boot-info ядру.
- COM1 для ранней диагностики.

### Ядро и архитектура
- GDT с kernel code/data descriptor.
- IDT и stub-код для CPU exceptions 0–31 и IRQ 32–47.
- Kernel panic и вывод номера exception/error code.
- PMM с bitmap и allocation/free страниц.
- Ранний x86_64 VMM: identity map первых 4 GiB 2-MiB страницами; точечные 4-KiB mappings в ограниченном диапазоне.
- Heap с гранулярностью страниц, не allocator мелких объектов.
- PIC 8259A и PIT channel 0, базовая частота 100 Hz.
- Spinlock-примитив.
- Round-robin scheduler и kernel-thread context-switch код; host tests проверяют API/соглашения, не доказывают реальное переключение в QEMU.
- TSS структура и rsp0 поле инициализируются, но TSS descriptor и TR не установлены; полноценный вход из Ring 3 не готов.

### Syscall — НЕ активен
- C handlers/dispatcher для WRITE, EXIT, GETPID, YIELD регистрируются.
- Hardware SYSCALL MSR setup отключён.
- Assembly entry не считается готовым безопасным входом из User Mode.
- GDT не содержит user descriptors; TSS descriptor/TR не установлены; нет per-thread kernel stack switching для syscall.
- Не реализованы проверка/копирование пользовательских указателей и address spaces.
- Поэтому syscall API — только подготовленная внутренняя заготовка, не рабочий user/kernel ABI.

### Тесты
CI workflow выполняет `make clean all` и `make test`. Host-side tests покрывают boot-info, ESP, PMM, VMM helpers, heap, IRQ helpers, scheduler API и syscall constants/API. Эти тесты не заменяют запуск ядра, hardware interrupt tests, context-switch tests или user-mode tests.

## Блокирующие/непроверенные проблемы

1. **#XF (vector 19):** ранее в отчётах отмечено появление SIMD Floating-Point Exception на некоторых QEMU/OVMF конфигурациях. Причина не установлена и не воспроизведена в ходе текущего аудита. Exception handler теперь трактует исключения как фатальные и выводит диагностику; попытка считать #XF harmless и возвращаться через iretq удалена из описаний. Нужен свежий serial log с QEMU, конфигурацией CPU и OVMF, затем анализ FPU/SSE/CR0/CR4/MXCSR и кода до точки fault.
2. **Runtime scheduler:** есть реализация, но ядро не создаёт демонстрационные threads; timer preemption/context switching не подтверждены runtime.
3. **Syscall/Ring 3:** не включать hardware entry до подготовки GDT user segments, TSS descriptor/TR, безопасного kernel-stack transition, syscall register ABI, SYSRET validation и user-pointer access checks.
4. **IRQ/exception assembly:** ABI alignment обработчиков исправлена на этом branch; требуется сборка и QEMU verification.
5. **Система пока не имеет VFS, storage, network, userspace, GUI, installer или update system.**

## Исправления текущего аудита

- Удалён повторный вывод early-init и memory statistics в `kernel/core/kernel.c`.
- Диагностический hex-вывод kernel переведён в один helper.
- Исправлена таблица exception names с корректными vector indexes (включая #XF=19 и Security Exception=30).
- Exception handler больше не содержит ошибочного утверждения о benign #XF/resume; exceptions fatal до реализации recovery.
- IRQ C handler валидирует диапазон векторов; убрана принудительная `sti` внутри обработчика, чтобы IF восстанавливался через `iretq`.
- Assembly exception/IRQ call sites выравнивают стек для C ABI.
- Syscall EXIT теперь вызывает общий thread_exit API, вместо пометки terminated и вызова yield (yield не переключал бы поток с state TERMINATED).
- Syscall entry/MSR setup явно оставлен выключенным, пока не подготовлены необходимые Ring 3 механизмы; документация перестала заявлять, что SYSCALL/SYSRET уже работает.

## Рекомендуемый следующий шаг

Воспроизвести и диагностировать #XF в QEMU, приложив serial log, QEMU command line, версию OVMF и CPU model. После устранения runtime blocker добавить kernel-thread test task, подтвердить переключения и timer ticks, затем подготовить GDT/TSS и отдельные address spaces для Ring 3. Не переходить к файловой системе или GUI до надёжного выполнения kernel runtime.
