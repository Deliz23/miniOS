#ifndef MINIOS_PAGING_H
#define MINIOS_PAGING_H

typedef unsigned int paging_u32;

#define PAGING_PAGE_SIZE 4096U
#define PAGING_PRESENT 0x001U
#define PAGING_WRITABLE 0x002U
#define PAGING_USER 0x004U

/* Identity maps the first 4 MiB and enables paging (32-bit, non-PAE). */
int paging_init_identity(void);
/* Maps/unmaps 4 KiB pages below the 1 GiB virtual-address limit. */
int paging_map(paging_u32 virtual_address, paging_u32 physical_address, paging_u32 flags);
int paging_unmap(paging_u32 virtual_address);
/* Returns 0 for a present page and fills the physical address and low flags. */
int paging_query(paging_u32 virtual_address, paging_u32 *physical_address,
                 paging_u32 *flags);
int paging_is_enabled(void);

#endif
