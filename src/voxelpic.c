#include "voxelpic.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef voxelpicVec4 Vec;
const Vec BOUNDS_MIN = {-1.0f, -1.0f, -1.0f, 1.0f};
const Vec BOUNDS_MAX = {1.0f, 1.0f, 1.0f, 1.0f};
const Vec VEC_ZERO = {0.0f, 0.0f, 0.0f, 0.0f};

typedef struct voxel_s {
  union {
    uint_least16_t pos[4];
    uint_least64_t index;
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

static void *alloc_simd_vector(size_t requested_size) {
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

static inline void vec4_add(const Vec *lhs, const Vec *rhs, Vec *out) {
  for (size_t i = 0; i < 4; ++i) {
    out->values[i] = lhs->values[i] + rhs->values[i];
  }
}

static inline void vec4_muladd(const Vec *lhs, float rhs0, const Vec *rhs1,
                               Vec *out) {
  for (size_t i = 0; i < 4; ++i) {
    out->values[i] = lhs->values[i] + rhs0 * rhs1->values[i];
  }
}

static inline void vec4_vecmuladd(const Vec *lhs, const Vec *rhs0,
                                  const Vec *rhs1, Vec *out) {
  for (size_t i = 0; i < 4; ++i) {
    out->values[i] = lhs->values[i] + rhs0->values[i] * rhs1->values[i];
  }
}

static inline void vec4_sub(const Vec *lhs, Vec *rhs, Vec *out) {
  for (size_t i = 0; i < 4; ++i) {
    out->values[i] = lhs->values[i] - rhs->values[i];
  }
}

static inline void vec4_mul(const Vec *lhs, float rhs, Vec *out) {
  for (size_t i = 0; i < 4; ++i) {
    out->values[i] = lhs->values[i] * rhs;
  }
}

static inline void vec4_vecmul(const Vec *lhs, const Vec *rhs, Vec *out) {
  for (size_t i = 0; i < 4; ++i) {
    out->values[i] = lhs->values[i] * rhs->values[i];
  }
}

static inline void vec4_inv(const Vec *v, Vec *out) {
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

static int compare_voxels(const void *lhs_opaque, const void *rhs_opaque) {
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
  ++src_ptr;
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

  src_ptr--;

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
                                 const voxelpicPointCloud *point_cloud) {
  OcTree *octree = (OcTree *)octree_opaque;
  size_t cloud_size = point_cloud->size;
  size_t cloud_bytes = sizeof(Vec) * cloud_size;
  voxelpicEnum ret = VPIC_OK;

  Vec *positions = alloc_simd_vector(cloud_bytes);
  if (positions == NULL) {
    ret = VPIC_OUT_OF_MEMORY;
    goto end;
  }

  memcpy(positions, point_cloud->positions, cloud_bytes);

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
    free(voxels);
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

voxelpicEnum voxelpicOcTreeLevel(const voxelpicOcTree *octree_opaque,
                                 size_t index, voxelpicLevel **level) {
  OcTree *octree = (OcTree *)octree_opaque;
  if (index < octree->min_level) {
    return VPIC_INVALID_LEVEL;
  }

  index -= octree->min_level;
  if (index >= octree->num_levels) {
    return VPIC_INVALID_LEVEL;
  }

  *level = octree->levels + index;
  return VPIC_OK;
}

voxelpicEnum voxelpicOcTreeLevelSize(const voxelpicLevel *level_opaque,
                                     size_t *num_voxels) {
  const Level *level = (const Level *)level_opaque;
  *num_voxels = level->num_voxels;
  return VPIC_OK;
}

voxelpicEnum voxelpicLevelToCloud(const voxelpicLevel *level_opaque,
                                  voxelpicPointCloud *cloud) {
  const Level *level = (const Level *)level_opaque;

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

typedef voxelpicPixel Pixel;

// https://dev.intelrealsense.com/docs/depth-image-compression-by-colorization-for-intel-realsense-depth-cameras
// however the equations in ^ are wrong. The equations below are correct

// we artificially limit the range to avoid errors at the wraparound
const int_least32_t ENC_RANGE = 1274;
const int_least32_t ENC_MIN = 128;
const int_least32_t ENC_MAX = 1402;

static inline void value_to_color(int_least32_t value, int_least32_t min,
                                  int_least32_t range, Pixel *pixel) {
  assert(value >= min && value < min + range);
  const int_least32_t rem = ENC_RANGE % range ? 1 : 0;
  const int_least32_t d_normal =
      (value - min) * ENC_RANGE / range + ENC_MIN + rem;

  if (d_normal <= 255) {
    pixel->r = 255;
    pixel->g = (uint_least8_t)d_normal;
    pixel->b = 0;
  } else if (d_normal <= 510) {
    pixel->r = (uint_least8_t)(510 - d_normal);
    pixel->g = 255;
    pixel->b = 0;
  } else if (d_normal <= 765) {
    pixel->r = 0;
    pixel->g = 255;
    pixel->b = (uint_least8_t)(d_normal - 510);
  } else if (d_normal <= 1020) {
    pixel->r = 0;
    pixel->g = (uint_least8_t)(1020 - d_normal);
    pixel->b = 255;
  } else if (d_normal <= 1275) {
    pixel->r = (uint_least8_t)(d_normal - 1020);
    pixel->g = 0;
    pixel->b = 255;
  } else {
    pixel->r = 255;
    pixel->g = 0;
    pixel->b = (uint_least8_t)(1530 - d_normal);
  }
}

#define ABS(x) ((x) < 0 ? -(x) : (x))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

static inline void color_to_value(Pixel pixel, int_least32_t min,
                                  int_least32_t range, voxelpicInt *value) {
  const int_least32_t r = pixel.r;
  const int_least32_t g = pixel.g;
  const int_least32_t b = pixel.b;
  const int_least32_t rg = r < g ? g - r : r - g;
  const int_least32_t rb = r < b ? b - r : r - b;
  const int_least32_t gb = g < b ? b - g : g - b;
  int_least32_t d_normal = 0;
  if (!(r < g || r < b || gb >= 128)) {
    if (g >= b) {
      d_normal = gb;
    } else {
      d_normal = 1529 - gb;
    }
  } else if (!(g < r || g < b || rb >= 128)) {
    d_normal = 510 + b - r;
  } else if (!(b < r || b < g || rg >= 128)) {
    d_normal = 1020 + r - g;
  } else if (!(b > r || b > g || rg >= 128)) {
    d_normal = 255 + g - r;
  } else if (!(r > g || r > b || gb >= 128)) {
    d_normal = 765 + b - g;
  } else if (!(g > r || g > b || rb >= 128)) {
    d_normal = 1275 + r - b;
  } else {
    d_normal = 0;
  }

  assert(0 <= d_normal && d_normal <= 1529);
  d_normal = MAX(MIN(d_normal, ENC_MAX), ENC_MIN);
  d_normal = ((d_normal - ENC_MIN) * range) / ENC_RANGE + min;
  *value = (voxelpicInt)d_normal;
}

voxelpicEnum voxelpicValueToColor(const voxelpicInt *values, voxelpicInt *min,
                                  voxelpicInt *max, Pixel *pixels,
                                  size_t count) {
  if (values == NULL) {
    return VPIC_BAD_POINTER;
  }

  if (pixels == NULL) {
    return VPIC_BAD_POINTER;
  }

  const voxelpicInt *value_ptr = values;
  if (*min == *max) {
    // compute min and max
    for (size_t i = 0; i < count; ++i, ++value_ptr) {
      *min = MIN(*min, *value_ptr);
      *max = MAX(*max, *value_ptr);
    }

    *max += 1;
    value_ptr = values;
  }

  if (*max - *min > ENC_RANGE) {
    return VPIC_OUT_OF_RANGE;
  }

  const voxelpicInt range = *max - *min;

  Pixel *pixel_ptr = pixels;
  for (size_t i = 0; i < count; ++i, ++value_ptr, ++pixel_ptr) {
    value_to_color(*value_ptr, *min, range, pixel_ptr);
  }

  return VPIC_OK;
}

voxelpicEnum voxelpicColorToValue(const voxelpicPixel *pixels, voxelpicInt min,
                                  voxelpicInt max, voxelpicInt *values,
                                  size_t count) {
  if (values == NULL) {
    return VPIC_BAD_POINTER;
  }

  if (pixels == NULL) {
    return VPIC_BAD_POINTER;
  }

  voxelpicInt *value_ptr = values;
  const Pixel *pixel_ptr = pixels;
  const voxelpicInt range = max - min;
  for (size_t i = 0; i < count; ++i, ++value_ptr, ++pixel_ptr) {
    color_to_value(*pixel_ptr, min, range, value_ptr);
  }

  return VPIC_OK;
}

const size_t PIXELS_PER_BLOCK = 1;
const size_t BB_RESOLUTION = 128;

voxelpicEnum voxelpicLevelImageSize(size_t level, size_t *width,
                                    size_t *height) {
  if (level < 6) {
    return VPIC_INVALID_LEVEL;
  }

  size_t scale = 1 << (level - 6);
  *height = ((135 * PIXELS_PER_BLOCK) * scale);
  *width = (16 * *height) / 9;
  return VPIC_OK;
}

voxelpicImage *voxelpicImageNew(size_t width, size_t height) {
  voxelpicImage *image = malloc(sizeof(voxelpicImage));
  if (image == NULL) {
    return NULL;
  }

  image->width = width;
  image->height = height;
  image->pixels = malloc(width * height * sizeof(Pixel));
  if (image->pixels == NULL) {
    free(image);
    return NULL;
  }

  return image;
}

void voxelpicImageFree(voxelpicImage *image) {
  free(image->pixels);
  free(image);
}

static inline void fit_down(uint_least16_t *value, const uint_least16_t res) {
  const uint_least16_t rem = *value % res;
  if (rem == 0) {
    return;
  }

  *value = *value - rem;
}

static inline void fit_up(uint_least16_t *value, const uint_least16_t res) {
  const uint_least16_t rem = *value % res;
  if (rem == 0) {
    return;
  }

  *value = *value + res - rem;
}

static inline void center(int_least16_t min, int_least16_t max,
                          int_least16_t size, int_least16_t max_size,
                          int_least16_t *cmin, int_least16_t *cmax) {
  *cmin = (max - min - size) / 2 + min;
  *cmin = MIN(MAX(*cmin, 0), max_size - size);
  *cmax = *cmin + size;
}

voxelpicEnum voxelpicLevelEncode(const voxelpicLevel *level_opaque,
                                 voxelpicImage *image) {
  const uint_least32_t EMPTY = 0xFFFFFFFF;
  const Level *level = (const Level *)level_opaque;
  const size_t side = 1 << level->level;
  const size_t wide = (image->width / PIXELS_PER_BLOCK) / 4;
  const Voxel *voxel_ptr = level->voxels;

  uint_least16_t i_min, k_min, i_max, k_max;
  i_min = k_min = side;
  i_max = k_max = 0;
  for (size_t v = 0; v < level->num_voxels; ++v, ++voxel_ptr) {
    const uint_least16_t i = voxel_ptr->pos[0];
    const uint_least16_t k = voxel_ptr->pos[2];
    i_min = MIN(i_min, i);
    i_max = MAX(i_max, i + 1);
    k_min = MIN(k_min, k);
    k_max = MAX(k_max, k + 1);
  }

  const size_t res = side / BB_RESOLUTION;
  fit_down(&i_min, res);
  fit_up(&i_max, res);
  fit_down(&k_min, res);
  fit_up(&k_max, res);

  int_least16_t x_left, x_right, z_left, z_right;
  center(i_min, i_max, wide, side, &z_left, &z_right);
  center(k_min, k_max, wide, side, &x_left, &x_right);

  const size_t scan = image->width;
  const size_t cell_scan_right = 2 * wide;

  Pixel *depth_ptr = image->pixels;
  Pixel *color_ptr = image->pixels + scan * side;
  for (size_t r = 0; r < side; ++r) {
    for (size_t c = 0; c < scan; ++c, ++depth_ptr, ++color_ptr) {
      depth_ptr->value = EMPTY;
      color_ptr->value = 0;
    }
  }

  voxel_ptr = level->voxels;
  for (size_t v = 0; v < level->num_voxels; ++v, ++voxel_ptr) {
    const uint_least32_t i = voxel_ptr->pos[0];
    const uint_least32_t j = voxel_ptr->pos[1];
    const uint_least32_t k = voxel_ptr->pos[2];
    const uint_least8_t red = (uint_least8_t)(255 * voxel_ptr->color.r);
    const uint_least8_t green = (uint_least8_t)(255 * voxel_ptr->color.g);
    const uint_least8_t blue = (uint_least8_t)(255 * voxel_ptr->color.b);
    const Pixel color = {red, green, blue, 255};

    assert(i >= i_min && i < i_max);
    assert(j >= 0 && j < side);
    assert(k >= k_min && k < k_max);

    const size_t z_col = i - z_left;
    const size_t row = j;
    const size_t x_col = k - x_left;

    assert(z_col >= 0 && z_col < wide);
    assert(x_col >= 0 && x_col < wide);

    Pixel *depth_ptr = image->pixels + row * scan;
    Pixel *color_ptr = image->pixels + (row + side) * scan;
    Pixel *x_depth_0 = depth_ptr + x_col;
    Pixel *x_color_0 = color_ptr + x_col;

    if (x_depth_0->value == EMPTY || i < x_depth_0->value) {
      x_depth_0->value = i;
      *x_color_0 = color;
    } else {
      assert(x_depth_0->value >= i_min && x_depth_0->value < i_max);
    }

    Pixel *x_depth_1 = x_depth_0 + cell_scan_right;
    Pixel *x_color_1 = x_color_0 + cell_scan_right;

    if (x_depth_1->value == EMPTY || i > x_depth_1->value) {
      x_depth_1->value = i;
      *x_color_1 = color;
    } else {
      assert(x_depth_1->value >= i_min && x_depth_1->value < i_max);
    }

    Pixel *z_depth_0 = depth_ptr + wide + z_col;
    Pixel *z_color_0 = color_ptr + wide + z_col;

    if (z_depth_0->value == EMPTY || k < z_depth_0->value) {
      z_depth_0->value = k;
      *z_color_0 = color;
    } else {
      assert(z_depth_0->value >= k_min && z_depth_0->value < k_max);
    }

    Pixel *z_depth_1 = z_depth_0 + cell_scan_right;
    Pixel *z_color_1 = z_color_0 + cell_scan_right;

    if (z_depth_1->value == EMPTY || k > z_depth_1->value) {
      z_depth_1->value = k;
      *z_color_1 = color;
    } else {
      assert(z_depth_1->value >= k_min && z_depth_1->value < k_max);
    }
  }

  Pixel *row_ptr = image->pixels;
  for (size_t r = 0; r < side; ++r, row_ptr += scan) {
    Pixel *x0_ptr = row_ptr;
    Pixel *z0_ptr = x0_ptr + wide;
    Pixel *x1_ptr = z0_ptr + wide;
    Pixel *z1_ptr = x1_ptr + wide;
    for (size_t c = 0; c < wide; ++c, ++x0_ptr, ++x1_ptr, ++z0_ptr, ++z1_ptr) {
      if (x0_ptr->value == EMPTY) {
        x0_ptr->value = 0;
      } else {
        value_to_color(x0_ptr->value, i_min, i_max, x0_ptr);
      }

      if (x1_ptr->value == EMPTY) {
        x1_ptr->value = 0;
      } else {
        value_to_color(x1_ptr->value, i_min, i_max, x1_ptr);
      }

      if (z0_ptr->value == EMPTY) {
        z0_ptr->value = 0;
      } else {
        value_to_color(z0_ptr->value, k_min, k_max, z0_ptr);
      }

      if (z1_ptr->value == EMPTY) {
        z1_ptr->value = 0;
      } else {
        value_to_color(z1_ptr->value, k_min, k_max, z1_ptr);
      }
    }
  }

  Pixel bb_color[4];
  value_to_color(i_min / res, 0, BB_RESOLUTION, bb_color);
  value_to_color(k_min / res, 0, BB_RESOLUTION, bb_color + 1);
  value_to_color(i_max / res, 0, BB_RESOLUTION, bb_color + 2);
  value_to_color(k_max / res, 0, BB_RESOLUTION, bb_color + 3);

  const size_t info_start = side * PIXELS_PER_BLOCK * 2;
  row_ptr = image->pixels + info_start * scan;
  for (size_t r = info_start; r < image->height; ++r, row_ptr += scan) {
    Pixel *x0_ptr = row_ptr;
    Pixel *z0_ptr = x0_ptr + wide;
    Pixel *x1_ptr = z0_ptr + wide;
    Pixel *z1_ptr = x1_ptr + wide;
    for (size_t c = 0; c < wide; ++c, ++x0_ptr, ++z0_ptr, ++x1_ptr, ++z1_ptr) {
      *x0_ptr = bb_color[0];
      *z0_ptr = bb_color[1];
      *x1_ptr = bb_color[2];
      *z1_ptr = bb_color[3];
    }
  }

  return VPIC_OK;
}
