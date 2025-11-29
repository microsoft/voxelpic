#include "voxelpic.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef voxelpicVec4 Vec;
const Vec BOUNDS_MIN = {-1.0f, -1.0f, -1.0f, 1.0f};
const Vec BOUNDS_MAX = {1.0f, 1.0f, 1.0f, 1.0f};
const Vec VEC_ZERO = {0.0f, 0.0f, 0.0f, 0.0f};

typedef struct voxel_s {
  union {
    int_least16_t pos[4];
    int_least64_t index;
  };

  Vec position;
  Vec center;
  Vec color;
} Voxel;

typedef struct level_s {
  size_t level;
  int_least16_t side;
  size_t num_voxels;
  Voxel *voxels;
} Level;

typedef struct bounding_box_s {
  Vec min;
  Vec max;
} BoundingBox;

typedef struct octree_s {
  size_t min_level;
  size_t max_level;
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

  return aligned_malloc(size, ALIGNMENT);
}

int voxelpicVec4Compare(voxelpicVec4 *lhs, voxelpicVec4 *rhs) {
  for (size_t j = 0; j < 4; ++j) {
    if (lhs->values[j] < rhs->values[j]) {
      return -1;
    }
    if (lhs->values[j] > rhs->values[j]) {
      return 1;
    }
  }

  return 0;
}

int voxelpicVec3Compare(voxelpicVec4 *lhs, voxelpicVec4 *rhs) {
  for (size_t j = 0; j < 3; ++j) {
    if (lhs->values[j] < rhs->values[j]) {
      return -1;
    }

    if (lhs->values[j] > rhs->values[j]) {
      return 1;
    }
  }

  return 0;
}

voxelpicPointCloud *voxelpicPointCloudNew(size_t size) {
  voxelpicPointCloud *cloud = malloc(sizeof(voxelpicPointCloud));
  if (cloud == NULL) {
    return NULL;
  }

  cloud->capacity = size;
  cloud->size = 0;
  if (size == 0) {
    cloud->positions = NULL;
    cloud->colors = NULL;
    return cloud;
  }

  cloud->positions = (Vec *)alloc_simd_vector(size * sizeof(Vec));
  if (cloud->positions == NULL) {
    free(cloud);
    return NULL;
  }

  cloud->colors = (Vec *)alloc_simd_vector(size * sizeof(Vec));
  if (cloud->colors == NULL) {
    free(cloud->positions);
    free(cloud);
    return NULL;
  }

  return cloud;
}

void voxelpicPointCloudFree(voxelpicPointCloud *cloud) {
  if (cloud->positions) {
    aligned_free(cloud->positions);
  }

  if (cloud->colors) {
    aligned_free(cloud->colors);
  }

  free(cloud);
}

typedef struct cloud_stats_s {
  Vec mean;
  Vec std;
} CloudStats;

void vec4_add(const Vec *lhs, const Vec *rhs, Vec *out) {
  for (size_t i = 0; i < 4; ++i) {
    out->values[i] = lhs->values[i] + rhs->values[i];
  }
}

void vec4_muladd(const Vec *lhs, float rhs0, const Vec *rhs1, Vec *out) {
  for (size_t i = 0; i < 4; ++i) {
    out->values[i] = lhs->values[i] + rhs0 * rhs1->values[i];
  }
}

void vec4_vecmuladd(const Vec *lhs, const Vec *rhs0, const Vec *rhs1,
                    Vec *out) {
  for (size_t i = 0; i < 4; ++i) {
    out->values[i] = lhs->values[i] + rhs0->values[i] * rhs1->values[i];
  }
}

void vec4_sub(const Vec *lhs, Vec *rhs, Vec *out) {
  for (size_t i = 0; i < 4; ++i) {
    out->values[i] = lhs->values[i] - rhs->values[i];
  }
}

void vec4_mul(const Vec *lhs, float rhs, Vec *out) {
  for (size_t i = 0; i < 4; ++i) {
    out->values[i] = lhs->values[i] * rhs;
  }
}

void vec4_vecmul(const Vec *lhs, const Vec *rhs, Vec *out) {
  for (size_t i = 0; i < 4; ++i) {
    out->values[i] = lhs->values[i] * rhs->values[i];
  }
}

void vec4_inv(const Vec *v, Vec *out) {
  const float EPS = 1e-10f;
  for (size_t i = 0; i < 4; ++i) {
    out->values[i] = 1.0 / (v->values[i] + EPS);
  }
}

static CloudStats compute_stats(const Vec *vector, size_t size) {
  CloudStats stats;
  memset(stats.mean.values, 0, sizeof(float) * 4);
  memset(stats.std.values, 0, sizeof(float) * 4);

  if (size == 0) {
    return stats;
  }

  Vec delta, delta2;
  const Vec *vec_ptr = vector;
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

int compare_voxels(const void *lhs_opaque, const void *rhs_opaque) {
  Voxel *lhs = (Voxel *)lhs_opaque;
  Voxel *rhs = (Voxel *)rhs_opaque;
  if (lhs->index < rhs->index) {
    return -1;
  }

  if (lhs->index > rhs->index) {
    return 1;
  }

  return 0;
}

voxelpicEnum build_level(Level *level, Voxel *voxels, size_t size) {
  qsort(voxels, size, sizeof(Voxel), compare_voxels);

  // count the unique values
  size_t num_voxels = 1;
  Voxel *src_ptr = voxels;
  int64_t last = src_ptr->index;
  ++src_ptr;
  for (size_t i = 1; i < size; ++i, ++src_ptr) {
    if (src_ptr->index != last) {
      num_voxels += 1;
      last = src_ptr->index;
    }
  }

  level->num_voxels = num_voxels;
  level->voxels = malloc(num_voxels * sizeof(Voxel));
  if (level->voxels == NULL) {
    return VPIC_OUT_OF_MEMORY;
  }

  src_ptr = voxels;
  Voxel *dst_ptr = level->voxels;

  dst_ptr->position = VEC_ZERO;
  dst_ptr->index = src_ptr->index;
  dst_ptr->center = src_ptr->center;
  dst_ptr->color = src_ptr->color;
  size_t count = 1;
  last = src_ptr->index;
  Vec delta = VEC_ZERO;
  for (size_t i = 1; i < size; ++i, ++src_ptr) {
    if (src_ptr->index != last) {
      ++dst_ptr;
      count = 1;

      dst_ptr->position = VEC_ZERO;
      dst_ptr->index = src_ptr->index;
      dst_ptr->center = src_ptr->center;
      dst_ptr->color = src_ptr->color;
      last = src_ptr->index;
      continue;
    }

    count += 1;
    vec4_sub(&src_ptr->color, &dst_ptr->color, &delta);
    vec4_muladd(&dst_ptr->color, 1.0 / count, &delta, &dst_ptr->color);
  }

  return VPIC_OK;
}

voxelpicOcTree *voxelpicOcTreeNew(size_t min_level, size_t max_level) {
  OcTree *octree = malloc(sizeof(OcTree));
  if (octree == NULL) {
    return NULL;
  }

  octree->min_level = min_level;
  octree->max_level = max_level;
  octree->num_levels = max_level - min_level + 1;
  octree->levels = malloc(sizeof(Level) * octree->num_levels);
  if (octree->levels == NULL) {
    free(octree);
    return NULL;
  }

  octree->bounds.min = BOUNDS_MIN;
  octree->bounds.max = BOUNDS_MAX;
  return octree;
}

voxelpicEnum voxelpicOcTreeBuild(voxelpicOcTree *octree_opaque,
                                 const voxelpicPointCloud *point_cloud,
                                 bool normalize_cloud) {
  OcTree *octree = (OcTree *)octree_opaque;
  size_t cloud_size = point_cloud->size;
  size_t cloud_bytes = sizeof(Vec) * cloud_size;
  voxelpicEnum ret = VPIC_OK;

  Vec *positions = alloc_simd_vector(cloud_bytes);
  if (positions == NULL) {
    ret = VPIC_OUT_OF_MEMORY;
    goto end;
  }

  if (normalize_cloud) {
    CloudStats stats = compute_stats(point_cloud->positions, cloud_size);
    Vec scale;
    vec4_mul(&stats.std, 3, &octree->bounds.max);
    vec4_inv(&octree->bounds.max, &scale);
    vec4_add(&octree->bounds.max, &stats.mean, &octree->bounds.max);
    vec4_mul(&stats.std, -3, &octree->bounds.min);
    vec4_add(&octree->bounds.min, &stats.mean, &octree->bounds.min);

    Vec *src_ptr = point_cloud->positions;
    Vec *dst_ptr = positions;
    for (size_t i = 0; i < cloud_size; ++i, ++src_ptr, ++dst_ptr) {
      vec4_sub(src_ptr, &stats.mean, dst_ptr);
      vec4_vecmul(dst_ptr, &scale, dst_ptr);
    }
  } else {
    memcpy(positions, point_cloud->positions, cloud_bytes);
  }

  Voxel *voxels = malloc(sizeof(Voxel) * cloud_size);
  if (voxels == NULL) {
    ret = VPIC_OUT_OF_MEMORY;
    goto end;
  }

  Vec *position_ptr = positions;
  Vec *color_ptr = point_cloud->colors;
  Voxel *voxel_ptr = voxels;
  for (size_t i = 0; i < cloud_size;
       ++i, ++position_ptr, ++color_ptr, ++voxel_ptr) {
    voxel_ptr->index = 0;
    voxel_ptr->position = *position_ptr;
    voxel_ptr->color = *color_ptr;
    voxel_ptr->center = VEC_ZERO;
  }

  float scale = 0.5f;
  int_least16_t side = 1;
  for (size_t level = 0; level < octree->max_level + 1;
       ++level, scale *= 0.5f, side *= 2) {
    if (level >= octree->min_level) {
      Level *level_ptr = octree->levels + level - octree->min_level;
      level_ptr->level = level;
      level_ptr->side = side;
      ret = build_level(level_ptr, voxels, cloud_size);
      if (ret) {
        goto end;
      }
    }

    Voxel *voxel_ptr = voxels;
    for (size_t i = 0; i < cloud_size; ++i, ++voxel_ptr) {
      for (size_t j = 0; j < 3; ++j) {
        if (voxel_ptr->position.values[j] > voxel_ptr->center.values[j]) {
          voxel_ptr->pos[j] = (voxel_ptr->pos[j] * 2) + 1;
          voxel_ptr->center.values[j] += scale;
        } else {
          voxel_ptr->pos[j] = voxel_ptr->pos[j] * 2;
          voxel_ptr->center.values[j] -= scale;
        }
      }
    }
  }

end:
  if (positions) {
    aligned_free(positions);
  }

  if (voxels) {
    aligned_free(voxels);
  }

  return ret;
}

void voxelpicOcTreeFree(voxelpicOcTree *octree_opaque) {
  OcTree *octree = (OcTree *)octree_opaque;
  if (octree->levels) {
    for (size_t i = 0; i < octree->num_levels; ++i) {
      if (octree->levels[i].voxels) {
        free(octree->levels[i].voxels);
      }
    }

    free(octree->levels);
  }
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
  const OcTree *octree = (OcTree *)octree_opaque;
  if (level_index < octree->min_level) {
    return VPIC_INVALID_LEVEL;
  }

  size_t index = level_index - octree->min_level;
  if (index >= octree->num_levels) {
    return VPIC_INVALID_LEVEL;
  }

  const Level *level = octree->levels + index;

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
    cloud->positions = alloc_simd_vector(level->num_voxels * sizeof(Vec));
    if (cloud->positions == NULL) {
      return VPIC_OUT_OF_MEMORY;
    }

    cloud->colors = alloc_simd_vector(level->num_voxels * sizeof(Vec));
    if (cloud->colors == NULL) {
      aligned_free(cloud->positions);
      return VPIC_OUT_OF_MEMORY;
    }
  }

  cloud->size = level->num_voxels;
  const Voxel *voxel_ptr = level->voxels;
  Vec *position_ptr = cloud->positions;
  Vec *color_ptr = cloud->colors;
  for (size_t i = 0; i < level->num_voxels;
       ++i, ++voxel_ptr, ++position_ptr, ++color_ptr) {
    *position_ptr = voxel_ptr->center;
    *color_ptr = voxel_ptr->color;
  }

  return VPIC_OK;
}

const char *voxelpicError(voxelpicEnum errorCode) {
  switch (errorCode) {
  case VPIC_OK:
    return "OK";

  case VPIC_ERROR:
    return "Unspecified error";

  case VPIC_TOO_SMALL:
    return "Point cloud was too small";

  case VPIC_BAD_POINTER:
    return "Bad pointer";

  case VPIC_INVALID_LEVEL:
    return "Level does not exist";

  case VPIC_OUT_OF_MEMORY:
    return "Out of memory";
  }

  return "Invalid error code";
}