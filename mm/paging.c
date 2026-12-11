#include "paging.h"

/*
 * A small static table pool avoids depending on PMM while paging is brought
 * up. The pool covers virtual addresses below 1 GiB (256 page-directory slots).
 */
#define PAGING_TABLE_POOL_SIZE 256U
#define PAGING_TABLE_ENTRIES 1024U
#define PAGING_ADDRESS_MASK 0xFFFFF000U

static paging_u32 page_directory[1024] __attribute__((aligned(4096)));
static paging_u32 page_tables[PAGING_TABLE_POOL_SIZE][PAGING_TABLE_ENTRIES]
    __attribute__((aligned(4096)));
static unsigned char page_table_used[PAGING_TABLE_POOL_SIZE];
static unsigned char page_table_owner[PAGING_TABLE_POOL_SIZE];
static int enabled;

int paging_init_identity(void) {
    paging_u32 index;
    paging_u32 directory_address = (paging_u32)page_directory;

    if (enabled) return 0;
    for (index = 0U; index < 1024U; ++index) {
        page_directory[index] = 0U;
    }
    for (index = 0U; index < PAGING_TABLE_POOL_SIZE; ++index) {
        paging_u32 page;
        page_table_used[index] = 0U;
        page_table_owner[index] = 0U;
        for (page = 0U; page < PAGING_TABLE_ENTRIES; ++page) page_tables[index][page] = 0U;
    }
    page_table_used[0] = 1U;
    page_table_owner[0] = 0U;
    for (index = 0U; index < PAGING_TABLE_ENTRIES; ++index)
        page_tables[0][index] = (index * PAGING_PAGE_SIZE) | PAGING_PRESENT | PAGING_WRITABLE;
    page_directory[0] = ((paging_u32)page_tables[0]) | PAGING_PRESENT | PAGING_WRITABLE;

    __asm__ volatile("mov %0, %%cr3" : : "r"(directory_address) : "memory");
    {
        paging_u32 cr0;
        __asm__ volatile("mov %%cr0, %0" : "=r"(cr0));
        cr0 |= 0x80000000U;
        __asm__ volatile("mov %0, %%cr0" : : "r"(cr0) : "memory");
    }
    enabled = 1;
    return 0;
}

int paging_map(paging_u32 virtual_address, paging_u32 physical_address, paging_u32 flags) {
    paging_u32 directory_index;
    paging_u32 table_index;
    paging_u32 page_index;
    paging_u32 pool_index;
    paging_u32 *table;

    if (!enabled || (virtual_address & (PAGING_PAGE_SIZE - 1U)) != 0U ||
        (physical_address & (PAGING_PAGE_SIZE - 1U)) != 0U) return -1;
    directory_index = virtual_address >> 22;
    if (directory_index >= PAGING_TABLE_POOL_SIZE) return -1;
    table_index = directory_index;
    if ((page_directory[table_index] & PAGING_PRESENT) == 0U) {
        for (pool_index = 0U; pool_index < PAGING_TABLE_POOL_SIZE; ++pool_index)
            if (!page_table_used[pool_index]) break;
        if (pool_index == PAGING_TABLE_POOL_SIZE) return -1;
        page_table_used[pool_index] = 1U;
        for (page_index = 0U; page_index < PAGING_TABLE_ENTRIES; ++page_index)
            page_tables[pool_index][page_index] = 0U;
        page_directory[table_index] = ((paging_u32)page_tables[pool_index]) |
                                      PAGING_PRESENT | PAGING_WRITABLE;
        /* Use the directory's physical address as the pool slot's owner map. */
        page_table_owner[table_index] = (unsigned char)pool_index;
    }
    table = page_tables[page_table_owner[table_index]];
    page_index = (virtual_address >> 12) & 0x3FFU;
    if ((table[page_index] & PAGING_PRESENT) != 0U) return -1;
    table[page_index] = (physical_address & PAGING_ADDRESS_MASK) |
                        (flags & 0xFFFU) | PAGING_PRESENT;
    __asm__ volatile("invlpg (%0)" : : "r"(virtual_address) : "memory");
    return 0;
}

int paging_unmap(paging_u32 virtual_address) {
    paging_u32 directory_index;
    paging_u32 page_index;
    paging_u32 *table;
    if (!enabled || (virtual_address & (PAGING_PAGE_SIZE - 1U)) != 0U) return -1;
    directory_index = virtual_address >> 22;
    if (directory_index >= PAGING_TABLE_POOL_SIZE ||
        (page_directory[directory_index] & PAGING_PRESENT) == 0U) return -1;
    table = page_tables[page_table_owner[directory_index]];
    page_index = (virtual_address >> 12) & 0x3FFU;
    if ((table[page_index] & PAGING_PRESENT) == 0U) return -1;
    table[page_index] = 0U;
    __asm__ volatile("invlpg (%0)" : : "r"(virtual_address) : "memory");
    return 0;
}

int paging_query(paging_u32 virtual_address, paging_u32 *physical_address,
                 paging_u32 *flags) {
    paging_u32 directory_index;
    paging_u32 page_index;
    paging_u32 entry;
    paging_u32 *table;
    if (!enabled || physical_address == 0 || flags == 0) return -1;
    directory_index = virtual_address >> 22;
    if (directory_index >= PAGING_TABLE_POOL_SIZE ||
        (page_directory[directory_index] & PAGING_PRESENT) == 0U) return -1;
    table = page_tables[page_table_owner[directory_index]];
    page_index = (virtual_address >> 12) & 0x3FFU;
    entry = table[page_index];
    if ((entry & PAGING_PRESENT) == 0U) return -1;
    *physical_address = (entry & PAGING_ADDRESS_MASK) |
                        (virtual_address & (PAGING_PAGE_SIZE - 1U));
    *flags = entry & 0xFFFU;
    return 0;
}

int paging_is_enabled(void) { return enabled; }
