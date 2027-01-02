#ifndef PV_CORE_H
#define PV_CORE_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32)
#  if defined(PV_CORE_EXPORTS)
#    define PV_CORE_API __declspec(dllexport)
#  else
#    define PV_CORE_API __declspec(dllimport)
#  endif
#else
#  define PV_CORE_API
#endif

typedef enum PvStatus {
    PV_STATUS_OK = 0,
    PV_STATUS_INVALID_ARGUMENT = 1,
    PV_STATUS_FILE_NOT_FOUND = 2,
    PV_STATUS_IO_ERROR = 3,
    PV_STATUS_UNSUPPORTED_FORMAT = 4,
    PV_STATUS_CORRUPT_FILE = 5,
    PV_STATUS_FILE_TOO_LARGE = 6,
    PV_STATUS_PLANNED_FORMAT = 7
} PvStatus;

typedef enum PvModelFormat {
    PV_FORMAT_UNKNOWN = 0,
    PV_FORMAT_GLB = 1,
    PV_FORMAT_GLTF = 2,
    PV_FORMAT_OBJ = 3,
    PV_FORMAT_STL_BINARY = 4,
    PV_FORMAT_STL_ASCII = 5,
    PV_FORMAT_FBX = 6,
    PV_FORMAT_PLY = 7,
    PV_FORMAT_ASSIMP = 8,
    PV_FORMAT_BLENDER = 9
} PvModelFormat;

typedef struct PvFileProbe {
    PvStatus status;
    PvModelFormat format;
    uint64_t file_size_bytes;
    uint32_t expected_triangles_hint; /* Non-zero for binary STL header hint */
    uint8_t is_supported;             /* 1 if loader is implemented, 0 otherwise */
    char *canonical_path;             /* UTF-8, free with pv_string_free */
    char *format_label;               /* UTF-8, free with pv_string_free */
    char *message;                    /* UTF-8, free with pv_string_free */
} PvFileProbe;

/* Returns static version string (do NOT free). */
PV_CORE_API const char *pv_core_version(void);

/* Probes a UTF-8 file path: validates existence, size, format via magic bytes + extension,
 * and header sanity (GLB magic/version/length, binary STL triangle count). */
PV_CORE_API PvFileProbe pv_probe_file(const char *utf8_path);

/* Frees fields owned by PvFileProbe. Safe to call multiple times or on zeroed struct. */
PV_CORE_API void pv_file_probe_free(PvFileProbe *probe);

/* Frees a UTF-8 string allocated by pv_core. Safe to pass NULL. */
PV_CORE_API void pv_string_free(char *ptr);

/* Monotonic lifecycle generation counter for cancelling stale async loads. */
PV_CORE_API uint64_t pv_generation_next(void);
PV_CORE_API uint64_t pv_generation_current(void);

/* In-memory recent files ring (max 10, deduplicated, most-recent first). */
PV_CORE_API void pv_recent_add(const char *utf8_path);
PV_CORE_API void pv_recent_clear(void);
PV_CORE_API size_t pv_recent_count(void);
PV_CORE_API char *pv_recent_get(size_t index); /* UTF-8, free with pv_string_free */

/* Human-readable file size formatter (e.g., "1.42 MB"). Free with pv_string_free. */
PV_CORE_API char *pv_format_bytes(uint64_t bytes);

/* Resolves a relative asset/texture path against a model directory.
 * Prevents empty output and normalizes separators. Free with pv_string_free. */
PV_CORE_API char *pv_resolve_relative_path(const char *base_dir_utf8, const char *rel_utf8);

typedef enum PvMeshFormat {
    PV_MESH_OBJ = 0,
    PV_MESH_STL = 1,
    PV_MESH_PLY = 2
} PvMeshFormat;

/* A parsed triangle mesh. The arrays belong to pv_core until pv_mesh_free.
 * UVs follow glTF (v = 0 at the top). */
typedef struct PvMesh {
    const float *positions;  /* 3 per vertex */
    const float *normals;    /* 3 per vertex */
    const float *uvs;        /* 2 per vertex */
    const uint32_t *indices; /* 3 per triangle */
    size_t vertex_count;
    size_t index_count;
    uint8_t has_normals;
    uint8_t has_uvs;
    char *error;             /* UTF-8, NULL on success */
    void *owner;
} PvMesh;

/* Reads an OBJ, STL or PLY file given as a UTF-8 path. */
PV_CORE_API PvMesh pv_mesh_read(const char *utf8_path, int format);
PV_CORE_API void pv_mesh_free(PvMesh *mesh);

#ifdef __cplusplus
}
#endif

#endif /* PV_CORE_H */
