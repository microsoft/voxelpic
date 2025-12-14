#ifndef _VOXELPIC_H_
#define _VOXELPIC_H_

#include "version.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef union voxelpic_vec4_s {
  float values[4];
  struct {
    float x;
    float y;
    float z;
    float w;
  };
} voxelpicVec4;

typedef union voxelpic_color_s {
  struct {
    uint_least8_t r;
    uint_least8_t g;
    uint_least8_t b;
    uint_least8_t a;
  };
  uint_least32_t value;
} voxelpicColor;

typedef struct voxelpic_pointcloud_s {
  size_t size;
  size_t capacity;
  voxelpicVec4 *positions;
  voxelpicColor *colors;
} voxelpicPointCloud;

typedef struct voxelpic_image_s {
  size_t width;
  size_t height;
  voxelpicColor *pixels;
} voxelpicImage;

typedef void voxelpicOcTree;
typedef void voxelpicLevel;
typedef uint_least32_t voxelpicEnum;

#define VPIC_OK 0
#define VPIC_ERROR 1001
#define VPIC_INVALID_LEVEL 1002
#define VPIC_BAD_POINTER 1003
#define VPIC_TOO_SMALL 1004
#define VPIC_OUT_OF_MEMORY 1005
#define VPIC_OUT_OF_RANGE 1006
#define VPIC_IO_ERROR 1007
#define VPIC_UNINITIALIZED 1008

#define VPIC_BUILD_INFO                                                        \
  (VOXELPIC_VERSION " (" VOXELPIC_BUILD_NAME ", " VOXELPIC_BUILD_DATE          \
                    ") " VOXELPIC_BUILD_TOOLCHAIN " on " VOXELPIC_PLATFORM)

#ifdef WIN32
#ifdef VOXELPIC_SHARED
/// @brief Macro for exporting functions from a DLL on Windows
#define VPIC_API(x) __declspec(dllexport) x __cdecl
#else
#define VPIC_API(x) __declspec(dllimport) x __cdecl
#endif
#else
/// @brief Macro for exporting functions from a shared library on other
/// platforms
#define VPIC_API(x) x
#endif

#ifdef __cplusplus
extern "C" {
#endif
VPIC_API(int) voxelpicVec4Compare(voxelpicVec4 *lhs, voxelpicVec4 *rhs);
VPIC_API(int) voxelpicVec3Compare(voxelpicVec4 *lhs, voxelpicVec4 *rhs);

VPIC_API(voxelpicPointCloud) * voxelpicPointCloudNew(size_t capacity);
VPIC_API(void) voxelpicPointCloudFree(voxelpicPointCloud *cloud);
VPIC_API(voxelpicEnum)
voxelpicPointCloudSave(const voxelpicPointCloud *cloud, const char *path);
VPIC_API(voxelpicEnum)
voxelpicPointCloudLoad(const char *path, voxelpicPointCloud *cloud);

VPIC_API(voxelpicOcTree *)
voxelpicOcTreeNew(size_t min_level, size_t max_level);
VPIC_API(voxelpicEnum)
voxelpicOcTreeBuild(voxelpicOcTree *, const voxelpicPointCloud *point_cloud);
VPIC_API(void) voxelpicOcTreeFree(voxelpicOcTree *octree);
VPIC_API(size_t) voxelpicOcTreeMinLevel(const voxelpicOcTree *octree);
VPIC_API(size_t) voxelpicOcTreeMaxLevel(const voxelpicOcTree *octree);
VPIC_API(voxelpicEnum)
voxelpicOcTreeLevel(const voxelpicOcTree *octree, size_t index,
                    voxelpicLevel **level);

VPIC_API(voxelpicLevel *) voxelpicLevelNew(size_t capacity);
VPIC_API(void) voxelpicLevelFree(voxelpicLevel *level);
VPIC_API(size_t)
voxelpicLevelSize(const voxelpicLevel *level);
VPIC_API(size_t)
voxelpicLevelDepth(const voxelpicLevel *level);
VPIC_API(voxelpicEnum)
voxelpicLevelToCloud(const voxelpicLevel *level, voxelpicPointCloud *cloud);
VPIC_API(voxelpicEnum)
voxelpicLevelEncode(const voxelpicLevel *level, voxelpicImage *image);
VPIC_API(voxelpicEnum)
voxelpicLevelDecode(const voxelpicImage *image, voxelpicLevel *level);
VPIC_API(voxelpicEnum)
voxelpicLevelImageSize(const voxelpicLevel *image, size_t *width,
                       size_t *height);
VPIC_API(voxelpicEnum)
voxelpicLevelSave(const voxelpicLevel *level, const char *path);
VPIC_API(voxelpicEnum)
voxelpicLevelLoad(const char *path, voxelpicLevel *level);

VPIC_API(voxelpicImage *) voxelpicImageNew(size_t width, size_t height);
VPIC_API(void) voxelpicImageFree(voxelpicImage *image);

VPIC_API(const char *) voxelpicError(voxelpicEnum errorCode);

#define VPIC_MAX_ENCODE_VALUE 1273

typedef uint_least32_t voxelpicInt;

VPIC_API(voxelpicEnum)
voxelpicValueToColor(const voxelpicInt *values, voxelpicInt *min,
                     voxelpicInt *max, voxelpicColor *colors, size_t count);

VPIC_API(voxelpicEnum)
voxelpicColorToValue(const voxelpicColor *colors, voxelpicInt min,
                     voxelpicInt max, voxelpicInt *values, size_t count);

#ifdef __cplusplus
}
#endif

#endif