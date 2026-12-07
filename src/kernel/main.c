#include <stdint.h>
#include "stdio.h"
#include "memory.h"
#include <hal/hal.h>
#include <arch/i686/irq.h>
#include "debug.h"
#include <boot/bootparams.h>
#include <mem/block_allocator.h>
#include <shell/shell.h>
#include <fat12/fat.h>
#include <arch/i686/page.h>
#include <arch/i686/ide.h>
#include <kfat/fat.h>
#include <string.h>
#include <arch/i686/pmm.h>
#include <drivers/keyboard/keyboard.h>
#include <drivers/rtl8139/rtl8139.h>
#include <drivers/vbe/vbe.h>
#include <drivers/gpu/gpu.h>
#include <kstring/string.h>
#include <kernel/kernel.h>
#include <drivers/timer/pit.h>

extern uint8_t __bss_start;
extern uint8_t __end;

void __attribute__((section(".entry"))) kstart(BootParams* bootParams) {
    memset(&__bss_start, 0, (&__end) - (&__bss_start));

    /*
    for (int i = 0; i < bootParams->Memory.RegionCount; i++) {
        log_debug("K", "Type %x, length %llx, begin %llx", bootParams->Memory.Regions[i].Type, bootParams->Memory.Regions[i].Length, bootParams->Memory.Regions[i].Begin);
    }

    log_debug("K", "Start 0x%x, end 0x%x", &__bss_start, &__end);
    */

    HAL_Initialize();

    i686_PMM_Initialize((uintptr_t)&__end, &bootParams->Memory);

    i686_Page_Initialize();

    // initialize first because framebuffer is required memory
    // VBE_Initialize(bootParams->vbeInfo, bootParams->vbeMode);
    
    uint32_t root = FS_Initialize();
    Directory dir;
    FS_SetDirectory(&dir, root);

    // VBE_SetBG(&dir, "bgr.bin");

    BlockMem_Initialize();
    
    GPU_Initialize();
    GPU_Test();

    RTL8139_Initialize();
    Keyboard_Initialize();
    PIT_Initialize(100);

    RTL8139_SendARPRequest();

    Shell_Initialize(&dir);
    Shell_Run();
    
    Kernel_Run();

end:
    for (;;) {};
}
