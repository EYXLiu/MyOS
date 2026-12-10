MAKE = make
SRC_DIR = src
TOOLS_DIR = tools

DEBUG = stdio # file:debug.log

include make_scripts/config.mk

.PHONY: all floppy kernel bootloader run mdir clean always tools_fat

all: bootloader 

#
# bootloader
#
bootloader: stage1 stage2 core kernel

stage1: $(BUILD_DIR)/stage1.bin

$(BUILD_DIR)/stage1.bin: always
	@$(MAKE) -C $(SRC_DIR)/bootloader/stage1 BUILD_DIR=$(abspath $(BUILD_DIR))

stage2: $(BUILD_DIR)/stage2.bin core

$(BUILD_DIR)/stage2.bin: always
	@$(MAKE) -C $(SRC_DIR)/bootloader/stage2 BUILD_DIR=$(abspath $(BUILD_DIR))

#
# libcore
#
core: $(BUILD_DIR)/libcore.a

$(BUILD_DIR)/libcore.a: always
	@$(MAKE) -C $(SRC_DIR)/libs/core BUILD_DIR=$(abspath $(BUILD_DIR)) SRC_DIR=$(abspath $(SRC_DIR))

#
# kernel
#
kernel: $(BUILD_DIR)/kernel.bin core

$(BUILD_DIR)/kernel.bin: always
	@$(MAKE) -C $(SRC_DIR)/kernel BUILD_DIR=$(abspath $(BUILD_DIR)) SRC_DIR=$(abspath $(SRC_DIR))

#
# build folder
#
always:
	@mkdir -p $(BUILD_DIR)

#
# tools
#
tools: 

#
# floppy image
#
floppy: $(BUILD_DIR)/floppy.img
$(BUILD_DIR)/floppy.img: bootloader kernel
	@./make_scripts/make_floppy.sh $@

#
# confirm
#
mdir: floppy
	mdir -i $(BUILD_DIR)/floppy.img

#
# gdb
# 
debug: floppy
	@qemu-system-i386 \
		-fda $(BUILD_DIR)/floppy.img \
		-hda $(BUILD_DIR)/hdd.img \
		-S -s -serial stdio & sleep 1 && gdb -ex "target remote localhost:1234"

#
# log registers
#
log: floppy
	@qemu-system-i386 \
		-m 512M \
		-fda $(BUILD_DIR)/floppy.img \
		-hda $(BUILD_DIR)/hdd.img \
		-serial stdio -d int

#
# run
#
run: floppy
	@qemu-system-i386 \
		-m 512M \
		-debugcon $(DEBUG) \
		-drive file=$(BUILD_DIR)/floppy.img,format=raw,if=floppy \
		-drive file=$(BUILD_DIR)/hdd.img,format=raw,index=0 \
		-drive file=$(BUILD_DIR)/hdb.img,format=raw,index=1 \
		-netdev user,id=net0,hostfwd=udp::5000-:5000,hostfwd=tcp::1234-:1234 \
		-device rtl8139,netdev=net0 \
		-object filter-dump,id=dump0,netdev=net0,file=rtl8139.pcap \
		-device virtio-gpu-pci \
		-display cocoa

#
# clean
#
clean:
	@$(MAKE) -C $(SRC_DIR)/bootloader/stage1 BUILD_DIR=$(abspath $(BUILD_DIR)) clean
	@$(MAKE) -C $(SRC_DIR)/bootloader/stage2 BUILD_DIR=$(abspath $(BUILD_DIR)) clean
	@$(MAKE) -C $(SRC_DIR)/kernel BUILD_DIR=$(abspath $(BUILD_DIR)) clean
	@rm -rf $(BUILD_DIR)/*
	@rm -rf $(BUILD_DIR)