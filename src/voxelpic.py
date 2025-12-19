from typing import NamedTuple, Tuple

import numpy as np
import _voxelpic


DecodeResult = NamedTuple("DecodeResult", [("positions", np.ndarray), ("colors", np.ndarray), ("count", int)])


def encode(positions: np.ndarray, colors: np.ndarray, depth: int = 9, out_image: np.ndarray = None) -> np.ndarray:
    return _voxelpic.encode(positions, colors, depth, out_image)


def decode(image: np.ndarray, truncate: bool = False, out_positions: np.ndarray = None,
           out_colors: np.ndarray = None) -> DecodeResult:
    return DecodeResult(*_voxelpic.decode(image, truncate, out_positions, out_colors))


def image_shape(depth: int) -> Tuple[int, int]:
    return _voxelpic.image_shape(depth)
