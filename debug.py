import numpy as np
import voxelpic as vp


positions = np.random.rand(1000, 4) * 2 - 1
positions[:, 3] = 1
positions = positions.astype(np.float32)

colors = np.random.randint(0, 255, size=(1000, 4))
colors[:, 3] = 255
colors = colors.astype(np.uint8)

expected_image = vp.encode(positions, colors)
expected_pos, expected_clr, expected_count = vp.decode(expected_image)

actual_image = np.zeros_like(expected_image)
vp.encode(expected_pos, expected_clr, out_image=actual_image)

np.testing.assert_array_equal(actual_image, expected_image)

actual_pos, actual_clr, actual_count = vp.decode(actual_image, out_positions=positions, out_colors=colors)

assert actual_count == expected_count
np.testing.assert_array_almost_equal(actual_pos[:actual_count], expected_pos)
np.testing.assert_array_equal(actual_clr[:actual_count], expected_clr)