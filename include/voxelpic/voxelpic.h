#ifndef _VOXELPIC_H_
#define _VOXELPIC_H_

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
#define VPIC_ERROR 1
#define VPIC_INVALID_LEVEL 2
#define VPIC_BAD_POINTER 3
#define VPIC_TOO_SMALL 4
#define VPIC_OUT_OF_MEMORY 5
#define VPIC_OUT_OF_RANGE 6

int voxelpicVec4Compare(voxelpicVec4 *lhs, voxelpicVec4 *rhs);
int voxelpicVec3Compare(voxelpicVec4 *lhs, voxelpicVec4 *rhs);

voxelpicPointCloud *voxelpicPointCloudNew(size_t capacity);
void voxelpicPointCloudFree(voxelpicPointCloud *cloud);

voxelpicOcTree *voxelpicOcTreeNew(size_t min_level, size_t max_level);
voxelpicEnum voxelpicOcTreeBuild(voxelpicOcTree *,
                                 const voxelpicPointCloud *point_cloud);
void voxelpicOcTreeFree(voxelpicOcTree *octree);
size_t voxelpicOcTreeMinLevel(const voxelpicOcTree *octree);
size_t voxelpicOcTreeMaxLevel(const voxelpicOcTree *octree);
voxelpicEnum voxelpicOcTreeLevel(const voxelpicOcTree *octree, size_t index,
                                 voxelpicLevel **level);

voxelpicLevel *voxelpicLevelNew(size_t capacity);
void voxelpicLevelFree(voxelpicLevel *level);
voxelpicEnum voxelpicLevelSize(const voxelpicLevel *level, size_t *num_voxels);
voxelpicEnum voxelpicLevelToCloud(const voxelpicLevel *level,
                                  voxelpicPointCloud *cloud);
voxelpicEnum voxelpicLevelEncode(const voxelpicLevel *level,
                                 voxelpicImage *image);
voxelpicEnum voxelpicLevelDecode(const voxelpicImage *image,
                                 voxelpicLevel *level);
voxelpicEnum voxelpicLevelImageSize(size_t level, size_t *width,
                                    size_t *height);
voxelpicEnum voxelpicLevelSave(const voxelpicLevel *level, FILE *fp);
voxelpicEnum voxelpicLevelLoad(FILE *fp, voxelpicLevel *level);

voxelpicImage *voxelpicImageNew(size_t width, size_t height);
void voxelpicImageFree(voxelpicImage *image);

const char *voxelpicError(voxelpicEnum errorCode);

#define VPIC_MAX_ENCODE_VALUE 1273

typedef uint_least32_t voxelpicInt;

voxelpicEnum voxelpicValueToColor(const voxelpicInt *values, voxelpicInt *min,
                                  voxelpicInt *max, voxelpicColor *colors,
                                  size_t count);

voxelpicEnum voxelpicColorToValue(const voxelpicColor *colors, voxelpicInt min,
                                  voxelpicInt max, voxelpicInt *values,
                                  size_t count);

#endif