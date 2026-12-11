#ifndef MINIOS_PMM_H
#define MINIOS_PMM_H

typedef unsigned int pmm_u32;
typedef unsigned long long pmm_u64;
typedef unsigned int pmm_size_t;

#define PMM_PAGE_SIZE 4096U
#define PMM_MAX_MEMORY_BYTES (1024U * 1024U * 1024U)
#define PMM_MAX_FRAMES (PMM_MAX_MEMORY_BYTES / PMM_PAGE_SIZE)

typedef struct {
    pmm_u64 base;
    pmm_u64 length;
    pmm_u32 type; /* 1 means usable, matching Multiboot memory-map types. */
} pmm_region_t;

/*
 * Initialize from a physical memory map. reserved_end is the first byte after
 * the kernel and all boot data that must remain reserved. The first MiB is
 * always reserved. Returns 0 on success, -1 for invalid input.
 */
int pmm_init(const pmm_region_t *regions, pmm_size_t region_count,
             pmm_u32 reserved_end);
void *pmm_alloc_frame(void);
int pmm_free_frame(pmm_u32 physical_address);
/* Counts usable RAM frames from the bootloader map, including reserved ones. */
pmm_u32 pmm_total_frames(void);
pmm_u32 pmm_free_frames(void);
pmm_u32 pmm_used_frames(void);
int pmm_is_initialized(void);

#endif
