#ifndef _VOXELPIC_H_
#define _VOXELPIC_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef union voxelpic_vec4_s {
  float values[4];
  struct {
    float x;
    float y;
    float z;
    float w;
  };
  struct {
    float r;
    float g;
    float b;
    float a;
  };
} voxelpicVec4;

typedef struct voxelpic_pointcloud_s {
  size_t size;
  size_t capacity;
  voxelpicVec4 *positions;
  voxelpicVec4 *colors;
} voxelpicPointCloud;

typedef union pixel_s {
  struct {
    uint_least8_t r;
    uint_least8_t g;
    uint_least8_t b;
    uint_least8_t a;
  };
  uint_least32_t value;
} voxelpicPixel;

typedef void voxelpicOcTree;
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

voxelpicPointCloud *voxelpicPointCloudNew(size_t size);
void voxelpicPointCloudFree(voxelpicPointCloud *cloud);

voxelpicOcTree *voxelpicOcTreeNew(size_t min_level, size_t max_level);
voxelpicEnum voxelpicOcTreeBuild(voxelpicOcTree *,
                                 const voxelpicPointCloud *point_cloud,
                                 bool normalize_cloud);
void voxelpicOcTreeFree(voxelpicOcTree *octree);
size_t voxelpicOcTreeMinLevel(const voxelpicOcTree *octree);
size_t voxelpicOcTreeMaxLevel(const voxelpicOcTree *octree);
voxelpicEnum voxelpicOcTreeLevelSize(const voxelpicOcTree *octree, size_t level,
                                     size_t *num_voxels);
voxelpicEnum voxelpicOcTreeLevelToCloud(const voxelpicOcTree *octree,
                                        size_t level,
                                        voxelpicPointCloud *cloud);

const char *voxelpicError(voxelpicEnum errorCode);

#define VPIC_MAX_ENCODE_VALUE 1273

voxelpicEnum voxelpicValueToColor(const int_least16_t *values,
                                  int_least16_t *min, int_least16_t *max,
                                  voxelpicPixel *pixels, size_t count);

voxelpicEnum voxelpicColorToValue(const voxelpicPixel *pixels,
                                  int_least16_t min, int_least16_t max,
                                  int_least16_t *values, size_t count);

#endif