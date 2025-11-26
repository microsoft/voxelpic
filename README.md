# voxelpic

Plan:
1. Write some C routines for the following:
  - Build octree
  - Encode voxels to array
  - Then, either:
    * return raw pixels
    * return PPM encoded pixels
    * return PNG encoded pixels
    * write PPM to file
    * write PNG to file
  - Decode image to voxels
    * raw pixels
    * PPM file/buffer
    * PNG file/buffer
2. OcTree is part of the API
  - Build (specify levels)
  - Get voxels for a level
  - Save
  - Load

Goal: can do this at framerate


> **Trademarks** This project may contain trademarks or logos for projects, products, or services.
> Authorized use of Microsoft trademarks or logos is subject to and must follow Microsoft’s
> Trademark & Brand Guidelines. Use of Microsoft trademarks or logos in modified versions of this
> project must not cause confusion or imply Microsoft sponsorship. Any use of third-party 
> trademarks or logos are subject to those third-party’s policies.