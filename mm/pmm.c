#include "pmm.h"

#define PMM_BITMAP_BYTES ((PMM_MAX_FRAMES + 7U) / 8U)
#define PMM_MIN_RESERVED_BYTES (1024U * 1024U)

static unsigned char frame_bitmap[PMM_BITMAP_BYTES];
static unsigned char usable_bitmap[PMM_BITMAP_BYTES];
static pmm_u32 frame_limit;
static pmm_u32 usable_frames;
static pmm_u32 free_frames;
static pmm_u32 allocation_hint;
static pmm_u32 reserved_frame_limit;
static int initialized;

static void set_frame(pmm_u32 frame) {
    unsigned char mask = (unsigned char)(1U << (frame & 7U));
    unsigned char *slot = &frame_bitmap[frame >> 3];
    if ((*slot & mask) == 0U) {
        *slot |= mask;
        if (free_frames > 0U) --free_frames;
    }
}

static void clear_frame(pmm_u32 frame) {
    unsigned char mask = (unsigned char)(1U << (frame & 7U));
    unsigned char *slot = &frame_bitmap[frame >> 3];
    if ((*slot & mask) != 0U) {
        *slot &= (unsigned char)~mask;
        ++free_frames;
    }
}

static int frame_is_used(pmm_u32 frame) {
    return (frame_bitmap[frame >> 3] & (unsigned char)(1U << (frame & 7U))) != 0U;
}

static void set_usable(pmm_u32 frame) {
    unsigned char mask = (unsigned char)(1U << (frame & 7U));
    unsigned char *slot = &usable_bitmap[frame >> 3];
    if ((*slot & mask) == 0U) {
        *slot |= mask;
        ++usable_frames;
    }
}

static int frame_is_usable(pmm_u32 frame) {
    return (usable_bitmap[frame >> 3] & (unsigned char)(1U << (frame & 7U))) != 0U;
}

int pmm_init(const pmm_region_t *regions, pmm_size_t region_count,
             pmm_u32 reserved_end) {
    pmm_u32 frame;
    pmm_u32 reserved_frame;
    pmm_size_t index;
    pmm_u64 highest = 0U;

    if (regions == 0 || region_count == 0U) return -1;
    for (index = 0U; index < PMM_BITMAP_BYTES; ++index) frame_bitmap[index] = 0xFFU;
    for (index = 0U; index < PMM_BITMAP_BYTES; ++index) usable_bitmap[index] = 0U;
    frame_limit = 0U;
    usable_frames = 0U;
    free_frames = 0U;
    allocation_hint = 0U;
    initialized = 0;

    for (index = 0U; index < region_count; ++index) {
        pmm_u64 end;
        if (regions[index].length == 0U) continue;
        end = regions[index].base + regions[index].length;
        if (end < regions[index].base) return -1;
        if (end > PMM_MAX_MEMORY_BYTES) end = PMM_MAX_MEMORY_BYTES;
        if (end > highest) highest = end;
    }
    frame_limit = (pmm_u32)(highest / PMM_PAGE_SIZE);
    if (frame_limit > PMM_MAX_FRAMES) frame_limit = PMM_MAX_FRAMES;
    if (frame_limit == 0U) return -1;

    for (index = 0U; index < region_count; ++index) {
        pmm_u64 start;
        pmm_u64 end;
        pmm_u64 usable_end;
        if (regions[index].type != 1U || regions[index].length == 0U) continue;
        start = regions[index].base;
        end = start + regions[index].length;
        if (end < start) continue;
        if (end > PMM_MAX_MEMORY_BYTES) end = PMM_MAX_MEMORY_BYTES;
        start = (start + PMM_PAGE_SIZE - 1U) & ~((pmm_u64)PMM_PAGE_SIZE - 1U);
        usable_end = end & ~((pmm_u64)PMM_PAGE_SIZE - 1U);
        for (; start < usable_end; start += PMM_PAGE_SIZE) {
            frame = (pmm_u32)(start / PMM_PAGE_SIZE);
            if (frame < frame_limit) {
                set_usable(frame);
                clear_frame(frame);
            }
        }
    }

    reserved_frame = reserved_end;
    if (reserved_frame < PMM_MIN_RESERVED_BYTES) reserved_frame = PMM_MIN_RESERVED_BYTES;
    reserved_frame = (reserved_frame + PMM_PAGE_SIZE - 1U) & ~(PMM_PAGE_SIZE - 1U);
    reserved_frame_limit = reserved_frame / PMM_PAGE_SIZE;
    for (frame = 0U; frame < frame_limit && frame * PMM_PAGE_SIZE < reserved_frame; ++frame)
        set_frame(frame);

    initialized = 1;
    return 0;
}

void *pmm_alloc_frame(void) {
    pmm_u32 checked;
    if (!initialized || free_frames == 0U) return 0;
    for (checked = 0U; checked < frame_limit; ++checked) {
        pmm_u32 frame = (allocation_hint + checked) % frame_limit;
        if (!frame_is_used(frame)) {
            set_frame(frame);
            allocation_hint = (frame + 1U) % frame_limit;
            return (void *)(frame * PMM_PAGE_SIZE);
        }
    }
    return 0;
}

int pmm_free_frame(pmm_u32 physical_address) {
    pmm_u32 frame;
    if (!initialized || (physical_address & (PMM_PAGE_SIZE - 1U)) != 0U) return -1;
    frame = physical_address / PMM_PAGE_SIZE;
    if (frame >= frame_limit || frame < reserved_frame_limit || !frame_is_usable(frame)) return -1;
    if (!frame_is_used(frame)) return -1;
    clear_frame(frame);
    if (frame < allocation_hint) allocation_hint = frame;
    return 0;
}

pmm_u32 pmm_total_frames(void) { return initialized ? usable_frames : 0U; }
pmm_u32 pmm_free_frames(void) { return initialized ? free_frames : 0U; }
pmm_u32 pmm_used_frames(void) { return initialized ? usable_frames - free_frames : 0U; }
int pmm_is_initialized(void) { return initialized; }
