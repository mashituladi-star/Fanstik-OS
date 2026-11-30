SHELL := /bin/sh

CLANG ?= clang
LLD_LINK ?= lld-link
LD_LLD ?= ld.lld
HOST_CC ?= cc
BUILD_DIR := build
KERNEL_CFLAGS := --target=x86_64-unknown-none-elf -std=c11 -O2 -Wall -Wextra -Werror -ffreestanding -fno-stack-protector -fno-builtin -fno-pic -fno-pie -mno-red-zone -mcmodel=small -mno-sse -mno-sse2 -mno-avx -mno-avx2 -mno-fma -mno-f16c -mno-mmx -mno-3dnow
UEFI_CFLAGS := --target=x86_64-pc-win32-coff -std=c11 -Oz -Wall -Wextra -Werror -ffreestanding -fno-stack-protector -fno-builtin -fshort-wchar -mno-red-zone -Iinclude -Iboot/uefi

ifeq ($(FANSTIK_ENABLE_SCHED_SELFTEST),1)
KERNEL_CFLAGS += -DFANSTIK_ENABLE_SCHED_SELFTEST=1
endif

KERNEL_OBJECTS := $(BUILD_DIR)/entry.o $(BUILD_DIR)/kernel.o $(BUILD_DIR)/boot_info.o $(BUILD_DIR)/serial.o $(BUILD_DIR)/panic.o $(BUILD_DIR)/gdt.o $(BUILD_DIR)/idt.o $(BUILD_DIR)/exceptions.o $(BUILD_DIR)/exceptions_c.o $(BUILD_DIR)/pmm.o $(BUILD_DIR)/vmm.o $(BUILD_DIR)/heap.o $(BUILD_DIR)/pic.o $(BUILD_DIR)/pit.o $(BUILD_DIR)/switch.o $(BUILD_DIR)/sched.o $(BUILD_DIR)/tss.o $(BUILD_DIR)/syscall.o $(BUILD_DIR)/syscall_entry.o
UEFI_OBJECTS := $(BUILD_DIR)/uefi_main.obj $(BUILD_DIR)/loader.obj $(BUILD_DIR)/elf64.obj $(BUILD_DIR)/serial.obj

.PHONY: all bootloader kernel test test-esp test-pmm test-vmm test-heap test-irq test-sched test-syscall run smoke-qemu clean check-tools

all: bootloader kernel

check-tools:
	@command -v $(CLANG) >/dev/null 2>&1 || { echo "error: clang was not found"; exit 1; }
	@command -v $(LLD_LINK) >/dev/null 2>&1 || { echo "error: lld-link was not found"; exit 1; }
	@command -v $(LD_LLD) >/dev/null 2>&1 || { echo "error: ld.lld was not found"; exit 1; }

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/uefi_main.obj: boot/uefi/main.c boot/uefi/uefi.h boot/uefi/loader.h | $(BUILD_DIR)
	$(CLANG) $(UEFI_CFLAGS) -c $< -o $@

$(BUILD_DIR)/loader.obj: boot/uefi/loader.c boot/uefi/uefi.h boot/uefi/elf64.h boot/uefi/loader.h include/fanstik/boot_info.h | $(BUILD_DIR)
	$(CLANG) $(UEFI_CFLAGS) -c $< -o $@

$(BUILD_DIR)/elf64.obj: boot/uefi/elf64.c boot/uefi/uefi.h boot/uefi/elf64.h | $(BUILD_DIR)
	$(CLANG) $(UEFI_CFLAGS) -c $< -o $@

$(BUILD_DIR)/serial.obj: boot/uefi/serial.c boot/uefi/uefi.h | $(BUILD_DIR)
	$(CLANG) $(UEFI_CFLAGS) -c $< -o $@

$(BUILD_DIR)/BOOTX64.EFI: $(UEFI_OBJECTS)
	$(LLD_LINK) /nologo /subsystem:efi_application /entry:efi_main /nodefaultlib /machine:x64 /timestamp:0 /out:$@ $(UEFI_OBJECTS)

bootloader: check-tools $(BUILD_DIR)/BOOTX64.EFI

$(BUILD_DIR)/entry.o: kernel/arch/x86_64/entry.S | $(BUILD_DIR)
	$(CLANG) --target=x86_64-unknown-none-elf -ffreestanding -fno-pic -c $< -o $@

$(BUILD_DIR)/kernel.o: kernel/core/kernel.c include/fanstik/boot_info.h include/fanstik/serial.h include/fanstik/panic.h include/fanstik/arch/gdt.h include/fanstik/arch/idt.h include/fanstik/arch/pic.h include/fanstik/arch/pit.h include/fanstik/arch/syscall.h include/fanstik/arch/tss.h include/fanstik/mm/heap.h include/fanstik/mm/pmm.h include/fanstik/mm/vmm.h include/fanstik/sched/thread.h | $(BUILD_DIR)
	$(CLANG) $(KERNEL_CFLAGS) -Iinclude -c $< -o $@

$(BUILD_DIR)/boot_info.o: kernel/core/boot_info.c include/fanstik/boot_info.h | $(BUILD_DIR)
	$(CLANG) $(KERNEL_CFLAGS) -Iinclude -c $< -o $@

$(BUILD_DIR)/serial.o: kernel/drivers/serial.c include/fanstik/serial.h | $(BUILD_DIR)
	$(CLANG) $(KERNEL_CFLAGS) -Iinclude -c $< -o $@

$(BUILD_DIR)/panic.o: kernel/core/panic.c include/fanstik/serial.h include/fanstik/panic.h | $(BUILD_DIR)
	$(CLANG) $(KERNEL_CFLAGS) -Iinclude -c $< -o $@

$(BUILD_DIR)/gdt.o: kernel/arch/x86_64/gdt.c include/fanstik/arch/gdt.h | $(BUILD_DIR)
	$(CLANG) $(KERNEL_CFLAGS) -Iinclude -c $< -o $@

$(BUILD_DIR)/idt.o: kernel/arch/x86_64/idt.c include/fanstik/arch/gdt.h include/fanstik/arch/idt.h | $(BUILD_DIR)
	$(CLANG) $(KERNEL_CFLAGS) -Iinclude -c $< -o $@

$(BUILD_DIR)/exceptions.o: kernel/arch/x86_64/exceptions.S | $(BUILD_DIR)
	$(CLANG) --target=x86_64-unknown-none-elf -ffreestanding -fno-pic -c $< -o $@

$(BUILD_DIR)/exceptions_c.o: kernel/arch/x86_64/exceptions.c include/fanstik/arch/idt.h include/fanstik/panic.h include/fanstik/serial.h include/fanstik/arch/pic.h include/fanstik/arch/pit.h include/fanstik/sched/thread.h | $(BUILD_DIR)
	$(CLANG) $(KERNEL_CFLAGS) -Iinclude -c $< -o $@

$(BUILD_DIR)/pmm.o: kernel/mm/pmm.c include/fanstik/mm/pmm.h include/fanstik/boot_info.h | $(BUILD_DIR)
	$(CLANG) $(KERNEL_CFLAGS) -Iinclude -c $< -o $@

$(BUILD_DIR)/vmm.o: kernel/mm/vmm.c include/fanstik/mm/vmm.h include/fanstik/mm/pmm.h include/fanstik/serial.h | $(BUILD_DIR)
	$(CLANG) $(KERNEL_CFLAGS) -Iinclude -c $< -o $@

$(BUILD_DIR)/heap.o: kernel/mm/heap.c include/fanstik/mm/heap.h include/fanstik/mm/vmm.h include/fanstik/mm/pmm.h | $(BUILD_DIR)
	$(CLANG) $(KERNEL_CFLAGS) -Iinclude -c $< -o $@

$(BUILD_DIR)/pic.o: kernel/arch/x86_64/pic.c include/fanstik/arch/pic.h | $(BUILD_DIR)
	$(CLANG) $(KERNEL_CFLAGS) -Iinclude -c $< -o $@

$(BUILD_DIR)/pit.o: kernel/arch/x86_64/pit.c include/fanstik/arch/pit.h include/fanstik/arch/spinlock.h | $(BUILD_DIR)
	$(CLANG) $(KERNEL_CFLAGS) -Iinclude -c $< -o $@

$(BUILD_DIR)/switch.o: kernel/arch/x86_64/switch.S | $(BUILD_DIR)
	$(CLANG) --target=x86_64-unknown-none-elf -ffreestanding -fno-pic -c $< -o $@

$(BUILD_DIR)/sched.o: kernel/sched/sched.c include/fanstik/sched/thread.h include/fanstik/arch/spinlock.h include/fanstik/mm/heap.h | $(BUILD_DIR)
	$(CLANG) $(KERNEL_CFLAGS) -Iinclude -c $< -o $@

$(BUILD_DIR)/tss.o: kernel/arch/x86_64/tss.c include/fanstik/arch/tss.h include/fanstik/arch/gdt.h | $(BUILD_DIR)
	$(CLANG) $(KERNEL_CFLAGS) -Iinclude -c $< -o $@

$(BUILD_DIR)/syscall.o: kernel/arch/x86_64/syscall.c include/fanstik/arch/syscall.h include/fanstik/sched/thread.h | $(BUILD_DIR)
	$(CLANG) $(KERNEL_CFLAGS) -Iinclude -c $< -o $@

$(BUILD_DIR)/syscall_entry.o: kernel/arch/x86_64/syscall.S | $(BUILD_DIR)
	$(CLANG) --target=x86_64-unknown-none-elf -ffreestanding -fno-pic -c $< -o $@

kernel: check-tools $(BUILD_DIR)/kernel.elf

$(BUILD_DIR)/kernel.elf: $(KERNEL_OBJECTS) linker/kernel.ld
	$(LD_LLD) -nostdlib -static -z max-page-size=0x1000 -T linker/kernel.ld -o $@ $(KERNEL_OBJECTS)

test: test-esp test-pmm test-vmm test-heap test-irq test-sched test-syscall | $(BUILD_DIR)
	$(HOST_CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/test_boot_info.c kernel/core/boot_info.c -o $(BUILD_DIR)/test_boot_info
	$(BUILD_DIR)/test_boot_info

test-esp: | $(BUILD_DIR)
	python3 tests/test_esp_image.py

test-pmm: | $(BUILD_DIR)
	$(HOST_CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/test_pmm.c kernel/mm/pmm.c -o $(BUILD_DIR)/test_pmm
	$(BUILD_DIR)/test_pmm

test-vmm: | $(BUILD_DIR)
	$(HOST_CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/test_vmm.c -o $(BUILD_DIR)/test_vmm
	$(BUILD_DIR)/test_vmm

test-heap: | $(BUILD_DIR)
	$(HOST_CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/test_heap.c kernel/mm/heap.c -o $(BUILD_DIR)/test_heap
	$(BUILD_DIR)/test_heap

test-irq: | $(BUILD_DIR)
	$(HOST_CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/test_irq.c -o $(BUILD_DIR)/test_irq
	$(BUILD_DIR)/test_irq

test-sched: | $(BUILD_DIR)
	$(HOST_CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/test_sched.c -o $(BUILD_DIR)/test_sched
	$(BUILD_DIR)/test_sched

test-syscall: | $(BUILD_DIR)
	$(HOST_CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/test_syscall.c -o $(BUILD_DIR)/test_syscall
	$(BUILD_DIR)/test_syscall

run: all
	./scripts/run-qemu.sh

smoke-qemu:
	$(MAKE) clean all FANSTIK_ENABLE_SCHED_SELFTEST=1
	./scripts/smoke-qemu.sh

clean:
	rm -rf $(BUILD_DIR)
