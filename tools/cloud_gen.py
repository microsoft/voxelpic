import argparse
import math
import random
import struct
import sys
from typing import NamedTuple


Vec = NamedTuple("Vec", [("x", float), ("y", float), ("z", float)])


class Index(NamedTuple("Index", [("i", int), ("j", int), ("k", int)])):
    def __lt__(self, other: "Index"):
        if sys.byteorder == "little":
            return (self.k, self.j, self.i) < (other.k, other.j, other.i)

        return self < other

    def to_vec(self, side: int) -> Vec:
        x = (2 * self.i + 1) / side - 1
        y = (2 * self.j + 1) / side - 1
        z = (2 * self.k + 1) / side - 1
        assert -1 < x < 1
        assert -1 < y < 1
        assert -1 < z < 1
        return Vec(x, y, z)


class BoundingBox(NamedTuple("BoundingBox", [("i_min", int), ("k_min", int),
                                             ("i_max", int), ("k_max", int),
                                             ("side", int)])):
    def sample(self) -> Index:
        i = random.randint(self.i_min, self.i_max - 1)
        j = random.randint(0, self.side - 1)
        k = random.randint(self.k_min, self.k_max - 1)
        return Index(i, j, k)

    @staticmethod
    def random(side: int) -> "BoundingBox":
        i_range = random.randint(side // 2, side * 9 // 10)
        k_range = random.randint(side // 2, side * 9 // 10)
        i_min = random.randint(0, side - i_range)
        k_min = random.randint(0, side - k_range)
        return BoundingBox(i_min, k_min,
                           i_min + i_range, k_min + k_range, side)


class Color(NamedTuple("Color", [("red", int), ("green", int),
                                 ("blue", int)])):
    @staticmethod
    def random():
        return Color(random.randint(0, 255), random.randint(0, 255),
                     random.randint(0, 255))


Voxel = NamedTuple(
    "Voxel", [("index", Index), ("center", Vec), ("color", Color)])


def linspace(min_value, max_value, num_points):
    scale = (max_value - min_value) / (num_points - 1)
    return [min_value + (scale * x) for x in range(0, num_points)]


def generate_point_cloud(path: str, num_points, arms=3, noise=0.02, radius=.9):
    # Angles for spiral arms
    theta = linspace(0, 4 * math.pi, num_points)
    radii = linspace(0, radius, num_points)

    # Assign each point to an arm
    theta = [t + random.randint(0, arms) * (2 * math.pi / arms)
             for t in theta]

    with open(path, "wb") as file:
        file.write(struct.pack(">i", len(theta)))
        for t, r in zip(theta, radii):
            x = r * math.cos(t) + random.normalvariate(0, noise)
            y = r * math.sin(t) + random.normalvariate(0, noise)
            z = random.normalvariate(0, noise * 5)

            norm_r = r / radius
            red = int(255 * (1.0 - norm_r))
            green = int(255 * (1.0 - norm_r / 2))
            blue = 255
            file.write(struct.pack("fffBBB", x, y, z, red, green, blue))


if __name__ == "__main__":
    parser = argparse.ArgumentParser("Cloud generator")
    parser.add_argument("output_path", type=str)
    parser.add_argument("--seed", type=int, default=20080524)
    parser.add_argument("--size", type=int, default=20000)
    args = parser.parse_args()

    random.seed(args.seed)
    generate_point_cloud(args.output_path,  args.size)
