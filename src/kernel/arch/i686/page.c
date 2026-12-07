
#include "page.h"
#include <stdint.h>
#include <arch/i686/pmm.h>
#include <debug.h>

#define PAGE_DIRECTORY_VADDR 0xFFFFF000
#define PAGE_TABLES_VADDR    0xFFC00000

uint32_t g_PageDirectory[1024] __attribute__((aligned(4096)));
uint32_t g_FirstPageTable[1024] __attribute__((aligned(4096)));

void i686_Page_Initialize() {
    for (int i = 0; i < 1024; i++) {
        g_PageDirectory[i] = 0;
        g_FirstPageTable[i] = (i * 0x1000)
                            | PAGE_PRESENT | PAGE_RW;
    }

    g_PageDirectory[0] =
        ((uint32_t)g_FirstPageTable) |
        PAGE_PRESENT | PAGE_RW;

    g_PageDirectory[1023] =
        ((uint32_t)g_PageDirectory) |
        PAGE_PRESENT | PAGE_RW;

    i686_Page_Directory_Load((uint32_t)g_PageDirectory);
    i686_Page_Enable();

    i686_PMM_AllocBitmap();

    log_debug("PAGE", "paging enabled");
}

void i686_Page_Map(
    uint32_t virtual_addr,
    uint32_t physical_addr,
    uint32_t flags
) {
    uint32_t pd_idx = virtual_addr >> 22;
    uint32_t pt_idx = (virtual_addr >> 12) & 0x3FF;

    if (pd_idx == 1023) {
        log_err("PAGE", "cannot map recursive page directory region");
        return;
    }

    volatile uint32_t* pd =
        (volatile uint32_t*)PAGE_DIRECTORY_VADDR;

    uint32_t pt_vaddr =
        PAGE_TABLES_VADDR + pd_idx * 0x1000;

    if (!(pd[pd_idx] & PAGE_PRESENT)) {
        uint32_t pt_phys = i686_PMM_AllocPage();

        if (pt_phys == 0xFFFFFFFF || (pt_phys & 0xFFF)) {
            log_err("PAGE", "invalid page table allocation");
            return;
        }

        pd[pd_idx] = pt_phys | PAGE_PRESENT | PAGE_RW;

        i686_Flush_Tlb(pt_vaddr);

        volatile uint32_t* pt =
            (volatile uint32_t*)pt_vaddr;

        for (int i = 0; i < 1024; i++)
            pt[i] = 0;
    }

    volatile uint32_t* pt =
        (volatile uint32_t*)pt_vaddr;

    pt[pt_idx] =
        (physical_addr & 0xFFFFF000) |
        (flags & 0xFFF) |
        PAGE_PRESENT;

    i686_Flush_Tlb(virtual_addr);
}

void i686_Page_MMIO(
    uint32_t virtual_addr,
    uint32_t physical_addr,
    uint32_t flags
) {
    i686_Page_Map(
        virtual_addr,
        physical_addr,
        flags | PAGE_PCD | PAGE_PWT
    );
}

void i686_Flush_Tlb(uint32_t addr) {
    __asm__ volatile(
        "invlpg (%0)"
        :
        : "r"(addr)
        : "memory"
    );
}
