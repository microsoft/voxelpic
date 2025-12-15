from typing import NamedTuple

import numpy as np

DecodeResult = NamedTuple("DecodeResult", [("positions", np.ndarray), ("colors", np.ndarray), ("count", int)])


def encode(positions: np.ndarray, colors: np.ndarray, depth: int = 9, out_image: np.ndarray = None) -> np.ndarray: ...


def decode(image: np.ndarray, trucate: bool = False, out_positions: np.ndarray = None,
           out_colors: np.ndarray = None) -> DecodeResult: ...
