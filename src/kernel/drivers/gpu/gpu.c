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

    if (g_Gpu.bar_type != 0) {
        log_err("GPU", "expected Memory BAR");
        return;
    }

    log_debug("GPU", "MMIO = 0x%x", g_Gpu.base);

    uint32_t gpu_phys = g_Gpu.base;
    uint32_t gpu_page = gpu_phys & ~(PAGE_SIZE - 1);

    i686_Page_MMIO(
        gpu_page,
        gpu_page,
        PAGE_RW
    );

    log_debug("GPU", "Vendor: 0x%x", g_Gpu.vendor_id);
    log_debug("GPU", "MMIO mapped: phys=0x%x virt=0x%x", gpu_page, gpu_page);
}

void GPU_Test() {
}
