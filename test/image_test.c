#include "stdio.h"

#include "voxelpic/voxelpic.h"

int read_test_file(const char *path, size_t *level, voxelpicPointCloud **input) {
  FILE *fp;

  fp = fopen(path, "r");
  if (fp == NULL) {
    perror("Invalid file path");
    return 1;
  }

  int ret = fscanf(fp, "%zu\n", level);
  if (ret < 1) {
    fclose(fp);
    perror("Test file format error");
    return 1;
  }

  size_t num_positions = 0;
  ret = fscanf(fp, "%zu\n", &num_positions);
  if (ret < 1) {
    fclose(fp);
    perror("Test file format error");
    return 1;
  }

  // load the level directly from a level file

  voxelpicPointCloud *cloud = voxelpicPointCloudNew((size_t)num_positions);
  if (cloud == NULL) {
    fclose(fp);
    return VPIC_OUT_OF_MEMORY;
  }

  *input = cloud;
  cloud->size = num_positions;
  voxelpicVec4 *pos_ptr = cloud->positions;
  voxelpicVec4 *clr_ptr = cloud->colors;
  for (size_t i = 0; i < num_positions; ++i, ++pos_ptr, ++clr_ptr) {
    pos_ptr->w = 1;
    clr_ptr->a = 1;
    ret = fscanf(fp, "%f %f %f %f %f %f\n", &pos_ptr->x, &pos_ptr->y,
                 &pos_ptr->z, &clr_ptr->r, &clr_ptr->g, &clr_ptr->b);
    if (ret < 6) {
      fclose(fp);
      voxelpicPointCloudFree(*input);
      *input = NULL;
      perror("Test file format error");
      return 1;
    }
  }

  fclose(fp);

  return 0;
}

int main(int argc, char *argv[])
{
    voxelpicEnum ret;
    size_t level_index;
    voxelpicPointCloud *input;
    read_test_file(argv[1], &level_index, &input);

    voxelpicOcTree *octree = voxelpicOcTreeNew(4, level_index);
    if(octree == NULL){
        ret = VPIC_OUT_OF_MEMORY;
        goto error;
    }

    ret = voxelpicOcTreeBuild(octree, input);

    if(ret){
      goto error;
    }

    voxelpicLevel *level;
    ret = voxelpicOcTreeLevel(octree, level_index, &level);

    if(ret){
        goto error;
    }

    size_t width, height;
    ret = voxelpicLevelImageSize(level_index, &width, &height);

    if(ret){
        goto error;
    }

    voxelpicImage *image = voxelpicImageNew(width, height);
    if(image == NULL){
        ret = VPIC_OUT_OF_MEMORY;
        goto error;
    }

    ret = voxelpicLevelEncode(level, image);
    
    if(ret){
        goto error;
    }

    FILE *fp;

    fp = fopen(argv[2], "w");
    if(fp == NULL){
      perror("Bad path");
      ret = VPIC_ERROR;
      goto end;
    }

    ret = fprintf(fp, "P6\n%zu %zu\n255\n", image->width, image->height);
    if(ret < 0){
      perror("Error writing header");
      fclose(fp);
      goto end;
    }

    voxelpicPixel *pixel_ptr = image->pixels;
    for(size_t r=0; r<image->height; ++r)
    {
      for(size_t c=0; c<image->width; ++c, ++pixel_ptr)
      {
        ret = fwrite((void *)pixel_ptr, sizeof(pixel_ptr->r), 3, fp);
        if(ret < 0){
          perror("Error writing pixels");
          fclose(fp);
          goto end;
        }
      }
    }

    fclose(fp);

    goto end;

error:
  perror(voxelpicError(ret));
  perror("\n");

end:
  if (octree) {
    voxelpicOcTreeFree(octree);
    octree = NULL;
  }

  if (input) {
    voxelpicPointCloudFree(input);
    input = NULL;
  }

  if (image) {
    voxelpicImageFree(image);
    image = NULL;
  }

  return ret;
}