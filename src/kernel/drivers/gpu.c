#include "gpu.h"
#include <stdint.h>
#include <arch/i686/pci.h>
#include <debug.h>
#include <arch/i686/mmio.h>
#include <arch/i686/page.h>
#include <arch/i686/pmm.h>

PCIDevice g_Gpu;

void GPU_Initialize() {
    g_Gpu = i686_PCI_Initialize(0x1AF4);

    if (g_Gpu.vendor_id == 0xFFFF) {
        log_err("GPU", "unable to find GPU");
        return;
    }

    log_debug("GPU", "mmio = 0x%x", g_Gpu.base);

    uint32_t gpu_phys = g_Gpu.base;
    uint32_t gpu_page = gpu_phys & ~(PAGE_SIZE - 1);

    i686_Page_MMIO(
        gpu_page,
        gpu_page,
        PAGE_RW
    );

    log_debug("GPU", "vendor: 0x%x", g_Gpu.vendor_id);
    log_debug("GPU", "device: 0x%x", g_Gpu.device_id);
    log_debug("GPU", "base: 0x%x", g_Gpu.base);
}

void GPU_Test() {
    for (int i = 0; i < 6; i++) {
        uint32_t bar = i686_PCI_Read(
            g_Gpu.bus,
            g_Gpu.device,
            g_Gpu.func,
            0x10 + i * 4
        );

        log_debug("GPU", "BAR%d = 0x%x", i, bar);
    }
    
    uint8_t cap = i686_PCI_Read16(
        g_Gpu.bus,
        g_Gpu.device,
        g_Gpu.func,
        0x34
    ) & 0xFF;

    while (cap) {
        uint32_t header = i686_PCI_Read(
            g_Gpu.bus,
            g_Gpu.device,
            g_Gpu.func,
            cap
        );

        uint8_t id = header & 0xFF;
        uint8_t next = (header >> 8) & 0xFF;

        log_debug("GPU", "Capability: id=%x offset=%x", id, cap);

        cap = next;
    }
}
