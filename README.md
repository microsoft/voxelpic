# voxelpic

TODO
- Add Level I/O tests (update level tests to do this)
- Add Cloud I/O tests (update all tests to use the binary cloud and voxel formats)
- Add PNG support to vpic
- Add JPEG support to vpic
- Move all the explainer info over from the other README
- Add Python wrapper


    colors = np.concatenate(colors)
    positions = np.concatenate(positions)

    cloud_path = os.path.join(dataset_dir, "cloud.dat")
    with open(cloud_path, "wb") as file:
        file.write(struct.pack("i", len(positions)))
        for p, c in zip(positions, colors):
            file.write(struct.pack("fffBBB", *p, *c))


> **Trademarks** This project may contain trademarks or logos for projects, products, or services.
> Authorized use of Microsoft trademarks or logos is subject to and must follow Microsoft’s
> Trademark & Brand Guidelines. Use of Microsoft trademarks or logos in modified versions of this
> project must not cause confusion or imply Microsoft sponsorship. Any use of third-party 
> trademarks or logos are subject to those third-party’s policies.