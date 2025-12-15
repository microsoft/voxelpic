import numpy as np
import voxelpic as vp


# TODO add some replica of the existing voxels and images tests
# but using numpy directly instead of creating test assets first


def test_roundtrip():
    positions = np.random.rand(1000, 4) * 2 - 1
    positions[:, 3] = 1
    positions = positions.astype(np.float32)

    colors = np.random.randint(0, 255, size=(1000, 4))
    colors[:, 3] = 255
    colors = colors.astype(np.uint8)

    expected_image = vp.encode(positions, colors)
    expected_cloud = vp.decode(expected_image)

    actual_image = np.zeros_like(expected_image)
    vp.encode(expected_cloud.positions, expected_cloud.colors, out_image=actual_image)

    np.testing.assert_array_equal(actual_image, expected_image)

    actual_cloud = vp.decode(actual_image, out_positions=positions, out_colors=colors)

    assert actual_cloud.count == expected_cloud.count
    np.testing.assert_array_almost_equal(actual_cloud.positions[:actual_cloud.count], expected_cloud.positions)
    np.testing.assert_array_equal(actual_cloud.colors[:actual_cloud.count], expected_cloud.colors)


if __name__ == "__main__":
    test_roundtrip()
