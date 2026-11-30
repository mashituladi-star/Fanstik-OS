# Обзор архитектуры Fanstik-OS

## Целевые ограничения

- Архитектура: x86_64.
- Firmware: UEFI; Legacy BIOS не поддерживается.
- Системное ядро: собственное, freestanding C и Assembly; не Linux и не fork.
- Документация: русский язык. Код и системные технические обозначения преимущественно английские.

## UEFI boot flow

`boot/uefi/` содержит UEFI PE/COFF приложение. Загрузчик открывает `kernel.elf` на ESP через Simple File System, валидирует ELF64 headers/segments, загружает сегменты по адресам линковки, собирает boot-info с GOP, ACPI RSDP и memory map, выделяет kernel stack, вызывает `ExitBootServices` и передаёт управление ядру. Съёмный носитель использует стандартный `EFI/BOOT/BOOTX64.EFI`.

Загрузчик и ядро — отдельные артефакты сборки; их ABI описан в `include/fanstik/boot_info.h`.

## Kernel initialization

`kernel/core/kernel.c` выполняет раннюю инициализацию в порядке: serial diagnostics → boot-info validation → GDT → TSS data structure → syscall handler registration (hardware entry disabled) → IDT → PMM → VMM → heap → PIC → PIT → scheduler → IRQ enable → scheduler start.

Kernel код собирается freestanding, без hosted C runtime. Компиляция отключает SIMD-инструкции; CR0/CR4 на раннем этапе настроены с ограниченной FPU/SSE поддержкой. Это временная политика до явной реализации сохранения FPU/SSE state и управления MXCSR. Reported #XF remains unresolved; исключения фатальны.

## CPU/interrupt layer

- GDT: сейчас настроены только kernel code/data descriptors. User segments пока отсутствуют.
- IDT: stubs для vectors 0–31 и IRQ vectors 32–47.
- CPU exceptions: диагностируются и приводят к kernel panic; recovery/resume не реализовано.
- PIC: legacy 8259A с IRQ remap и EOI.
- PIT: channel 0, nominal 100 Hz; runtime tick measurement требует подтверждения.
- IRQ handler сохраняет регистры, выравнивает stack перед C, вызывает handler, восстанавливает state и возвращается через `iretq`. IF не включается принудительно в C handler.
- Spinlock: early synchronization primitive; полноценные SMP semantics/локальный APIC ещё не реализованы.

## Memory

- PMM: bitmap-based физические страницы, основываясь на UEFI memory map.
- VMM: раннее identity mapping первых 4 GiB 2-MiB страниц; 4-KiB mappings доступны только в раннем диапазоне и не являются полноценной policy для процессов.
- Heap: page-granular allocations; small-object allocator отсутствует.
- Нет изоляции адресных пространств процессов, user mappings, полноценной memory protection policy или SMP-safe allocator.

## Scheduler

Round-robin kernel-thread scheduler, thread control blocks, ready queue, context switching через Assembly, yield/exit и timer tick preemption code. Реальная работа в QEMU не подтверждена; текущий kernel_main не создаёт демонстрационные worker threads, поэтому scheduler может перейти в idle. Host tests проверяют только API/helper behavior, а не CPU context switch.

## Syscalls и TSS

Syscall handler registration/dispatch code присутствует, но hardware SYSCALL/SYSRET MSR setup отключён. Assembly entry не готов к безопасному переходу из User Mode. Текущая GDT не имеет user descriptors; TSS descriptor/TR не загружены, а kernel stack switching на per-thread stack не завершено. User-pointer validation, process address spaces, SYSRET validation и Ring 3 отсутствуют. Не включать syscall entry до выполнения этих требований.

TSS структура и RSP0 storage — ранняя заготовка, не полноценная активная TSS.

## Остальные подсистемы — план

- Storage drivers, block layer, VFS, filesystem: отсутствуют.
- Userspace/init/shell: отсутствуют.
- Networking, DHCP, TCP/IP, DNS, internet access: отсутствуют.
- Framebuffer renderer, input stack, window manager, desktop: отсутствуют.
- Live environment, installer, package manager, update/recovery: отсутствуют.

Собственные расширения Fanstik (.vyrka, .orveth, .sylqen, .drazik, .qelvar, .nethra, .aunvek, .moryth, .kavryn, .thavik) пока документированы как концепция; рабочие бинарные форматы не созданы.

## Проверки и критерии статуса

Host-side tests и CI подтверждают сборку отдельных компонентов и тестируемых helper функций, но не полноценный runtime ядра. Любое заявление о runtime, hardware support или end-to-end feature должно подтверждаться воспроизводимым QEMU/устройственным тестом и логом.
