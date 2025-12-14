from setuptools import Extension, setup

setup(
    ext_modules=[
        Extension(
            name="boc",
            sources=["src/voxelpicpy.c", "src/voxelpic.c"],
        ),
    ]
)
