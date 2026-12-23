import sys

_old_dont_write = sys.dont_write_bytecode
sys.dont_write_bytecode = True

import os

_msys_bin = r"C:\msys64\ucrt64\bin"
if hasattr(os, "add_dll_directory") and os.path.isdir(_msys_bin):
    os.add_dll_directory(_msys_bin)

from ._cimg import *

sys.dont_write_bytecode = _old_dont_write
