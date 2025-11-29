import argparse
from typing import NamedTuple

import numpy as np
import scenepic as sp


PointCloud = NamedTuple(
    "PointCloud", [("positions", np.ndarray), ("colors", np.ndarray)])
TestData = NamedTuple(
    "TestData", [("level", int), ("input", PointCloud),
                 ("output", PointCloud)])


def load_data(path: str):
    with open(path) as file:
        level = int(file.readline())
        num_points = int(file.readline())
        positions = []
        colors = []
        for _ in range(num_points):
            parts = file.readline().split()
            positions.append([float(x) for x in parts[:3]])
            colors.append([float(x) for x in parts[3:]])

        cloud_in = PointCloud(np.array(positions, np.float32),
                              np.array(colors, np.float32))

        num_points = int(file.readline())
        positions = []
        colors = []
        for _ in range(num_points):
            parts = file.readline().split()
            positions.append([float(x) for x in parts[:3]])
            colors.append([float(x) for x in parts[3:]])

        cloud_out = PointCloud(
            np.array(positions, np.float32), np.array(colors, np.float32))
        return TestData(level, cloud_in, cloud_out)


def main():
    parser = argparse.ArgumentParser("Show Voxel data")
    parser.add_argument("test_path", type=str)
    parser.add_argument("output_path", type=str)
    args = parser.parse_args()

    data = load_data(args.test_path)

    scene = sp.Scene()
    points_mesh = scene.create_mesh("points", layer_id="points")
    points_mesh.add_sphere(sp.Colors.White, sp.Transforms.scale(0.01))
    points_mesh.enable_instancing(
        data.input.positions, colors=data.input.colors)

    voxels_mesh = scene.create_mesh("voxels", layer_id="voxels")
    voxels_mesh.add_cube(sp.Colors.White, sp.Transforms.scale(
        2 ** (-data.level)), fill_triangles=False, add_wireframe=True)
    voxels_mesh.enable_instancing(
        data.output.positions, colors=data.output.colors)

    canvas = scene.create_canvas_3d(width=800, height=800)
    canvas.create_frame(meshes=[points_mesh, voxels_mesh])

    scene.save_as_html(args.output_path, "Voxel Data")


if __name__ == "__main__":
    main()
