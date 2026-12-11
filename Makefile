# openfpga-PowderToy — Unified Build Makefile
# Targets:
#   make firmware  -> compile RV32I C firmware -> fpga/firmware.mif (clang + lld, <0.2s)
#   make sim       -> build interactive PC SDL2 co-simulator (./pt_pc)
#   make verify    -> run headless verification test + screenshot
#   make fpga      -> compile Cyclone V bitstream in local Quartus 24.1std + package powdertoy.rbf_r
#   make all       -> firmware + sim + fpga

QUARTUS_BIN ?= /home/josi/intelFPGA_lite/24.1std/quartus/bin
CLANG       ?= clang
LLD         ?= ld.lld
OBJCOPY     ?= llvm-objcopy
CXX         ?= g++
CC          ?= gcc

RV_FLAGS    := --target=riscv32 -march=rv32i -mabi=ilp32 -Os -ffreestanding -nostdlib -Wall -Wextra

.PHONY: all firmware sim verify fpga patch clean

all: firmware sim fpga

tools/reverse_bits: tools/reverse_bits.c
	$(CC) -O2 $< -o $@

fpga/rtl/font8x8_rom.sv sim/font8x8.h: tools/gen_font.py
	python3 tools/gen_font.py

firmware: fpga/firmware.mif

fpga/firmware.mif: firmware/src/start.S firmware/src/main.c firmware/src/pt_hw.h firmware/src/elements.h firmware/link.ld tools/bin2mif.py
	$(CLANG) $(RV_FLAGS) -c firmware/src/start.S -o firmware/start.o
	$(CLANG) $(RV_FLAGS) -c firmware/src/main.c  -o firmware/main.o
	$(LLD) -T firmware/link.ld firmware/start.o firmware/main.o -o firmware/firmware.elf
	$(OBJCOPY) -O binary firmware/firmware.elf firmware/firmware.bin
	python3 tools/bin2mif.py firmware/firmware.bin fpga/firmware.mif

sim: pt_pc

pt_pc: sim/pt_sim.cpp sim/font8x8.h firmware/src/main.c firmware/src/pt_hw.h firmware/src/elements.h
	$(CC) -O2 -DHOST_SIM -Wall -Wextra -c firmware/src/main.c -o sim/main_host.o
	$(CXX) -O2 -std=c++17 -Wall -Wextra sim/pt_sim.cpp sim/main_host.o $$(sdl2-config --cflags --libs) -o pt_pc

verify: pt_pc
	./pt_pc --headless --frames 90 --ppm sim/verify_console.ppm

fpga: fpga/firmware.mif fpga/rtl/font8x8_rom.sv tools/reverse_bits
	cd fpga && $(QUARTUS_BIN)/quartus_sh --flow compile ap_core
	./tools/reverse_bits fpga/output_files/ap_core.rbf pkg/Cores/silverspork.PowderToy/powdertoy.rbf_r
	@echo "================================================================"
	@echo "Packaged Pocket core: pkg/Cores/silverspork.PowderToy/powdertoy.rbf_r"
	@echo "Copy pkg/Cores and pkg/Platforms to your Pocket SD card root!"
	@echo "================================================================"

# Fast (~15s) firmware-only bitstream update (patches firmware.mif in-place!)
patch: fpga/firmware.mif tools/reverse_bits
	cd fpga && $(QUARTUS_BIN)/quartus_cdb ap_core -c ap_core --update_mif
	cd fpga && $(QUARTUS_BIN)/quartus_asm --read_settings_files=off --write_settings_files=off ap_core -c ap_core
	./tools/reverse_bits fpga/output_files/ap_core.rbf pkg/Cores/silverspork.PowderToy/powdertoy.rbf_r
	@echo "Fast-patched pkg/Cores/silverspork.PowderToy/powdertoy.rbf_r!"

clean:
	rm -rf firmware/*.o firmware/*.elf firmware/*.bin sim/*.o sim/*.ppm pt_pc tools/reverse_bits fpga/db fpga/incremental_db fpga/output_files
