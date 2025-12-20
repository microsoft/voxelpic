import os
import struct
from typing import NamedTuple, Tuple

import numpy as np
import _voxelpic

try:
    import scenepic as sp
except ImportError:
    print("Unable to import scenepic. Visualisation methods will not work.")


def image_shape(depth: int) -> Tuple[int, int]:
    return _voxelpic.image_shape(depth)


def voxel_size(depth: int) -> float:
    return _voxelpic.voxel_size(depth)


class PointCloud(NamedTuple("PointCloud", [("positions", np.ndarray), ("colors", np.ndarray)])):
    def to3(self) -> "PointCloud":
        if self.positions.shape[1] == 3:
            return self

        positions = np.ascontiguousarray(self.positions[:, :3])    
        colors = np.ascontiguousarray(self.colors[:, :3])
        return PointCloud(positions, colors)

    def to4(self) -> "PointCloud":
        if self.positions.shape[1] == 4:
            return self

        size = len(self.positions)
        positions = np.empty((size, 4), np.float32)
        colors = np.empty((size, 4), np.uint8)
        positions[:, 3] = self.positions
        positions[3] = 1
        colors[:, :3] = self.colors
        colors[:, 3] = 255
        return PointCloud(positions, colors)

    @staticmethod
    def load(path: str) -> "PointCloud":
        with open(path, "rb") as file:
            struct_size = struct.calcsize(">i")
            binary_data = file.read(struct_size)
            num_points = struct.unpack(">i", binary_data)[0]
            positions = np.empty((num_points, 4), np.float32)
            colors = np.empty((num_points, 4), np.uint8)
            struct_size = struct.calcsize("fffBBB")
            binary_data = file.read(struct_size * num_points)
            for p in range(num_points):
                x, y, z, r, g, b = struct.unpack_from(
                    "fffBBB", binary_data, p * struct_size)
                positions[p, :3] = x, y, z
                positions[p, 3] = 1
                colors[p, :3] = r, g, b
                colors[p, 3] = 255

            return PointCloud(positions, colors)

    def save(self, path: str):
        dirname = os.path.dirname(path)
        if not os.path.exists(dirname):
            os.makedirs(dirname)

        with open(path, "wb") as file:
            file.write(struct.pack(">i", len(self.positions)))
            for p, c in zip(self.positions, self.colors):
                x, y, z = p[:3]
                r, g, b = c[:3]
                file.write(struct.pack("fffBBB", x, y, z, r, g, b))


class DecodeResult(NamedTuple("DecodeResult", [("positions", np.ndarray), ("colors", np.ndarray),
                                               ("count", int), ("depth", int)])):
    @property
    def cloud(self) -> PointCloud:
        return PointCloud(self.positions, self.colors)

    def to_scenepic_mesh(self, scene: sp.Scene, layer_id="voxels") -> sp.Mesh:
        mesh = scene.create_mesh(layer_id=layer_id)
        size = voxel_size(self.depth)
        mesh.add_cube(sp.Colors.White, transform=sp.Transforms.scale(size))
        cloud = self.cloud.to3()
        mesh.enable_instancing(cloud.positions, colors=cloud.colors.astype(np.float32) / 255)
        return mesh


def encode(cloud: PointCloud, depth: int = 9, out_image: np.ndarray = None) -> np.ndarray:
    cloud = cloud.to4()
    return _voxelpic.encode(cloud.positions, cloud.colors, depth, out_image)


def decode(image: np.ndarray, truncate: bool = False, out_positions: np.ndarray = None,
           out_colors: np.ndarray = None) -> DecodeResult:
    return DecodeResult(*_voxelpic.decode(image, truncate, out_positions, out_colors))
