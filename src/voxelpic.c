#include "voxelpic.h"
#include <math.h>
#include <string.h>

typedef voxelpicVec4 Vec;

typedef struct voxel_s {
  int_least16_t pos[3];
  int_least64_t index;
} Voxel;

typedef struct level_s {
  size_t level;
  float side_length;
  size_t num_voxels;
  Voxel *voxels;
  Vec *centers;
  Vec *colors;
} Level;

typedef struct bounding_box_s {
  Vec min;
  Vec max;
} BoundingBox;

typedef struct octree_s {
  size_t min_level;
  size_t num_levels;
  Level *levels;
  BoundingBox bounds;
} OcTree;

const size_t ALIGNMENT = 16; // SSE requires 16-byte alignment

#if defined(_MSC_VER)
#include <malloc.h>
#define aligned_malloc(size, align) _aligned_malloc(size, align)
#define aligned_free(ptr) _aligned_free(ptr)
#else
#include <stdlib.h>
#define aligned_malloc(size, align) aligned_alloc(align, size)
#define aligned_free(ptr) free(ptr)
#endif

void *alloc_simd_vector(size_t requested_size) {
  size_t size = requested_size;
  if (size % ALIGNMENT != 0) {
    size += ALIGNMENT - size % ALIGNMENT;
  }

  return aligned_malloc(ALIGNMENT, size);
}

voxelpicPointCloud *voxelpicPointCloudNew(size_t size) {
  voxelpicPointCloud *cloud = malloc(sizeof(voxelpicPointCloud));
  cloud->size = size;
  cloud->positions = (Vec *)alloc_simd_vector(size * sizeof(Vec));
  cloud->colors = (Vec *)alloc_simd_vector(size * sizeof(Vec));
  return cloud;
}

void voxelpicPointCloudFree(voxelpicPointCloud *cloud) {
  aligned_free(cloud->positions);
  aligned_free(cloud->colors);
  free(cloud);
}

typedef struct cloud_stats_s {
  Vec mean;
  Vec std;
} CloudStats;

inline void vec4_add(Vec *lhs, Vec *rhs, Vec *out) {
  for (size_t i = 0; i < 4; ++i) {
    out->values[i] = lhs->values[i] + rhs->values[i];
  }
}

inline void vec4_muladd(Vec *lhs, float rhs0, Vec *rhs1, Vec *out) {
  for (size_t i = 0; i < 4; ++i) {
    out->values[i] = lhs->values[i] + rhs0 * rhs1->values[i];
  }
}

inline void vec4_vecmuladd(Vec *lhs, Vec *rhs0, Vec *rhs1, Vec *out) {
  for (size_t i = 0; i < 4; ++i) {
    out->values[i] = lhs->values[i] + rhs0->values[i] * rhs1->values[i];
  }
}

inline void vec4_sub(Vec *lhs, Vec *rhs, Vec *out) {
  for (size_t i = 0; i < 4; ++i) {
    out->values[i] = lhs->values[i] - rhs->values[i];
  }
}

inline void vec4_mul(Vec *lhs, float rhs, Vec *out) {
  for (size_t i = 0; i < 4; ++i) {
    out->values[i] = lhs->values[i] * rhs;
  }
}

inline void vec4_vecmul(Vec *lhs, Vec *rhs, Vec *out) {
  for (size_t i = 0; i < 4; ++i) {
    out->values[i] = lhs->values[i] * rhs->values[i];
  }
}

inline void vec4_inv(Vec *v, Vec *out) {
  const float EPS = 1e-10f;
  for (size_t i = 0; i < 4; ++i) {
    out->values[i] = 1.0 / (v->values[i] + EPS);
  }
}

CloudStats compute_stats(Vec *vector, size_t size) {
  CloudStats stats;
  memset(stats.mean.values, 0, sizeof(float) * 4);
  memset(stats.std.values, 0, sizeof(float) * 4);

  if (size == 0) {
    return stats;
  }

  Vec delta, delta2;
  Vec *vec_ptr = vector;
  float scale = 0;
  for (size_t i = 0; i < size; ++i, ++vec_ptr) {
    scale = 1.0f / (i + 1);
    vec4_sub(vec_ptr, &stats.mean, &delta);
    vec4_muladd(&stats.mean, scale, &delta, &stats.mean);
    vec4_sub(vec_ptr, &stats.mean, &delta2);
    vec4_vecmuladd(&stats.std, &delta, &delta2, &stats.std);
  }

  vec4_mul(&stats.std, scale, &stats.std);
  for (size_t i = 0; i < 4; ++i) {
    stats.std.values[i] = sqrtf(stats.std.values[i]);
  }

  return stats;
}

const voxelpicVec4 BOUNDS_MIN = {-1, -1, -1, 1};
const voxelpicVec4 BOUNDS_MAX = {1, 1, 1, 1};

voxelpicOcTree *voxelpicOcTreeNew(const voxelpicPointCloud *point_cloud,
                                  size_t min_level, size_t max_level,
                                  bool normalize_cloud) {
  OcTree *octree = malloc(sizeof(OcTree));
  octree->num_levels = max_level - min_level + 1;
  octree->levels = malloc(sizeof(Level) * octree->num_levels);
  octree->bounds.min = BOUNDS_MIN;
  octree->bounds.max = BOUNDS_MAX;

  voxelpicVec4 *positions =
      alloc_simd_vector(sizeof(voxelpicVec4) * point_cloud->size);
  if (normalize_cloud) {
    CloudStats stats = compute_stats(point_cloud->positions, point_cloud->size);
    Vec *src_ptr = point_cloud->positions;
    Vec *dst_ptr = positions;
    vec4_mul(&stats.std, 3, &octree->bounds.max);
    vec4_mul(&stats.std, -3, &octree->bounds.min);
    Vec scale;
    vec4_inv(&octree->bounds.max, &scale);
    for (size_t i = 0; i < point_cloud->size; ++i, ++src_ptr, ++dst_ptr) {
      vec4_sub(src_ptr, &stats.mean, dst_ptr);
      vec4_vecmul(dst_ptr, &scale, dst_ptr);
    }
  } else {
    memcpy(positions, point_cloud->positions, sizeof(Vec) * point_cloud->size);
  }

  // num_positions = len(positions)
  // centroid = positions.mean(0)
  // positions -= centroid
  // voxels = np.zeros((num_positions, 3), np.int64)
  // centers = np.zeros((num_positions, 3), np.float32)
  // levels = []
  // for level in range(0, max_level + 1):
  //     if level >= min_level:
  //         levels.append(Level.build(level, voxels, colors))

  //     test = positions > centers
  //     voxels = voxels * 2
  //     voxels[test] += 1
  //     scale = 2 ** (-level - 1)
  //     delta = np.where(test, scale, -scale)
  //     centers += delta

  return (voxelpicOcTree *)octree;
}

void voxelpicOcTreeFree(voxelpicOcTree *octree_opaque) {
  OcTree *octree = (OcTree *)octree_opaque;
  free(octree->levels);
  free(octree);
}

size_t voxelpicOcTreeMinLevel(const voxelpicOcTree *octree_opaque) {
  OcTree *octree = (OcTree *)octree_opaque;
  return octree->min_level;
}

size_t voxelpicOcTreeMaxLevel(const voxelpicOcTree *octree_opaque) {
  OcTree *octree = (OcTree *)octree_opaque;
  return octree->min_level + octree->num_levels;
}

voxelpicEnum voxelpicOcTreeLevelSize(const voxelpicOcTree *octree_opaque,
                                     size_t level, size_t *num_voxels) {
  OcTree *octree = (OcTree *)octree_opaque;
  if (level < octree->min_level) {
    return VPIC_INVALID_LEVEL;
  }

  size_t index = octree->min_level;
  if (index >= octree->num_levels) {
    return VPIC_INVALID_LEVEL;
  }

  *num_voxels = octree->levels[index].num_voxels;
  return VPIC_OK;
}

voxelpicEnum voxelpicOcTreeLevelToCloud(const voxelpicOcTree *octree_opaque,
                                        size_t level_index,
                                        voxelpicPointCloud *cloud) {
  OcTree *octree = (OcTree *)octree_opaque;
  if (level_index < octree->min_level) {
    return VPIC_INVALID_LEVEL;
  }

  size_t index = level_index - octree->min_level;
  if (index >= octree->num_levels) {
    return VPIC_INVALID_LEVEL;
  }

  Level *level = octree->levels + index;

  if (cloud == NULL) {
    return VPIC_BAD_POINTER;
  }

  if (cloud->capacity != 0) {
    if (cloud->positions == NULL) {
      return VPIC_BAD_POINTER;
    }

    if (cloud->colors == NULL) {
      return VPIC_BAD_POINTER;
    }

    if (cloud->capacity < level->num_voxels) {
      return VPIC_TOO_SMALL;
    }
  } else {
    cloud->capacity = level->num_voxels;
    cloud->positions = malloc(level->num_voxels * sizeof(Vec));
    cloud->colors = malloc(level->num_voxels * sizeof(Vec));
  }

  cloud->size = level->num_voxels;
  memcpy(cloud->positions, level->centers, level->num_voxels * sizeof(Vec));
  memcpy(cloud->colors, level->colors, level->num_voxels * sizeof(Vec));
  return VPIC_OK;
}
