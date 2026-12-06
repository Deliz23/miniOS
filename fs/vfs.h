#ifndef MINIOS_VFS_H
#define MINIOS_VFS_H

typedef unsigned int vfs_size_t;

#define VFS_MAX_FILES 32U
#define VFS_NAME_MAX 32U
#define VFS_FILE_MAX_SIZE 1024U

typedef enum {
    VFS_OK = 0,
    VFS_ERR_INVALID = -1,
    VFS_ERR_NOT_FOUND = -2,
    VFS_ERR_EXISTS = -3,
    VFS_ERR_NO_SPACE = -4,
    VFS_ERR_TOO_LARGE = -5,
    VFS_ERR_NOT_INITIALIZED = -6
} vfs_status_t;

typedef void (*vfs_list_callback_t)(const char *name, vfs_size_t size, void *context);

void vfs_init(void);
int vfs_create(const char *path);
int vfs_write(const char *path, const char *data, vfs_size_t size);
int vfs_read(const char *path, char *buffer, vfs_size_t capacity, vfs_size_t *bytes_read);
int vfs_remove(const char *path);
int vfs_list(vfs_list_callback_t callback, void *context);
int vfs_size(const char *path, vfs_size_t *size);

#endif
