#include "vfs.h"

typedef struct {
    int used;
    char name[VFS_NAME_MAX];
    char data[VFS_FILE_MAX_SIZE];
    vfs_size_t size;
} vfs_file_t;

static vfs_file_t files[VFS_MAX_FILES];
static int initialized;

static vfs_size_t text_length(const char *text) {
    vfs_size_t length = 0U;
    if (text == 0) return 0U;
    while (text[length] != '\0') ++length;
    return length;
}

static const char *normalize_path(const char *path) {
    if (path == 0) return 0;
    while (*path == '/') ++path;
    if (*path == '\0' || *path == '.' || *path == ' ') return 0;
    return path;
}

static int valid_name(const char *path, vfs_size_t *length_out) {
    const char *name = normalize_path(path);
    vfs_size_t length;
    vfs_size_t index;
    if (name == 0) return 0;
    length = text_length(name);
    if (length == 0U || length >= VFS_NAME_MAX) return 0;
    for (index = 0U; index < length; ++index) {
        unsigned char c = (unsigned char)name[index];
        if (c < 32U || c == '/' || c == '\\') return 0;
    }
    if (length_out != 0) *length_out = length;
    return 1;
}

static int find_file(const char *name) {
    vfs_size_t index;
    for (index = 0U; index < VFS_MAX_FILES; ++index) {
        vfs_size_t position = 0U;
        if (!files[index].used) continue;
        while (files[index].name[position] != '\0' && name[position] != '\0' &&
               files[index].name[position] == name[position]) ++position;
        if (files[index].name[position] == '\0' && name[position] == '\0') return (int)index;
    }
    return -1;
}

void vfs_init(void) {
    vfs_size_t index;
    for (index = 0U; index < VFS_MAX_FILES; ++index) {
        files[index].used = 0;
        files[index].size = 0U;
        files[index].name[0] = '\0';
    }
    initialized = 1;
}

int vfs_create(const char *path) {
    const char *name = normalize_path(path);
    vfs_size_t name_length;
    vfs_size_t index;
    if (!initialized) return VFS_ERR_NOT_INITIALIZED;
    if (!valid_name(name, &name_length)) return VFS_ERR_INVALID;
    if (find_file(name) >= 0) return VFS_ERR_EXISTS;
    for (index = 0U; index < VFS_MAX_FILES; ++index) {
        if (!files[index].used) {
            vfs_size_t copy;
            for (copy = 0U; copy < name_length; ++copy) files[index].name[copy] = name[copy];
            files[index].name[name_length] = '\0';
            files[index].size = 0U;
            files[index].data[0] = '\0';
            files[index].used = 1;
            return VFS_OK;
        }
    }
    return VFS_ERR_NO_SPACE;
}

int vfs_write(const char *path, const char *data, vfs_size_t size) {
    const char *name = normalize_path(path);
    int slot;
    vfs_size_t index;
    if (!initialized) return VFS_ERR_NOT_INITIALIZED;
    if (!valid_name(name, 0) || (data == 0 && size != 0U)) return VFS_ERR_INVALID;
    if (size > VFS_FILE_MAX_SIZE) return VFS_ERR_TOO_LARGE;
    slot = find_file(name);
    if (slot < 0) return VFS_ERR_NOT_FOUND;
    for (index = 0U; index < size; ++index) files[slot].data[index] = data[index];
    if (size < VFS_FILE_MAX_SIZE) files[slot].data[size] = '\0';
    files[slot].size = size;
    return VFS_OK;
}

int vfs_read(const char *path, char *buffer, vfs_size_t capacity, vfs_size_t *bytes_read) {
    const char *name = normalize_path(path);
    int slot;
    vfs_size_t index;
    vfs_size_t amount;
    if (!initialized) return VFS_ERR_NOT_INITIALIZED;
    if (!valid_name(name, 0) || buffer == 0 || bytes_read == 0) return VFS_ERR_INVALID;
    slot = find_file(name);
    if (slot < 0) return VFS_ERR_NOT_FOUND;
    amount = files[slot].size < capacity ? files[slot].size : capacity;
    for (index = 0U; index < amount; ++index) buffer[index] = files[slot].data[index];
    *bytes_read = amount;
    return VFS_OK;
}

int vfs_remove(const char *path) {
    const char *name = normalize_path(path);
    int slot;
    vfs_size_t index;
    if (!initialized) return VFS_ERR_NOT_INITIALIZED;
    if (!valid_name(name, 0)) return VFS_ERR_INVALID;
    slot = find_file(name);
    if (slot < 0) return VFS_ERR_NOT_FOUND;
    for (index = 0U; index < VFS_FILE_MAX_SIZE; ++index) files[slot].data[index] = '\0';
    files[slot].name[0] = '\0';
    files[slot].size = 0U;
    files[slot].used = 0;
    return VFS_OK;
}

int vfs_list(vfs_list_callback_t callback, void *context) {
    vfs_size_t index;
    if (!initialized) return VFS_ERR_NOT_INITIALIZED;
    if (callback == 0) return VFS_ERR_INVALID;
    for (index = 0U; index < VFS_MAX_FILES; ++index)
        if (files[index].used) callback(files[index].name, files[index].size, context);
    return VFS_OK;
}

int vfs_size(const char *path, vfs_size_t *size) {
    const char *name = normalize_path(path);
    int slot;
    if (!initialized) return VFS_ERR_NOT_INITIALIZED;
    if (!valid_name(name, 0) || size == 0) return VFS_ERR_INVALID;
    slot = find_file(name);
    if (slot < 0) return VFS_ERR_NOT_FOUND;
    *size = files[slot].size;
    return VFS_OK;
}
