import sys
import numpy as np
from setuptools import Extension, setup

is_windows = sys.platform == "win32"

if is_windows and "--compiler" not in " ".join(sys.argv):
    sys.argv.extend(["build_ext", "--compiler=mingw32"])

ext_modules = [
    Extension(
        name="cimg._cimg",
        sources=[
            "python/cimg_python.c",
            "src/cimg.c",
            "src/cimg_compress.c",
            "src/cimgb.c",
            "src/cimgb_compress.c",
        ],
        include_dirs=[
            np.get_include(),
            "src",
        ],
        libraries=["zstd"] if is_windows else ["zstd", "m"],
        extra_objects=["cimg/dlls/libzstd.dll"] if is_windows else [],
        extra_compile_args=["-O3", "-std=c23"],
        extra_link_args=["-static-libgcc"] if is_windows else [],
    )
]

setup(ext_modules=ext_modules)
