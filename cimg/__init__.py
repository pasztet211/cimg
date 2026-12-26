import os
import sys

_old_dont_write = sys.dont_write_bytecode
sys.dont_write_bytecode = True

_dll_dir = os.path.join(os.path.dirname(os.path.abspath(__file__)), "dlls")
_dll_handle = None

if hasattr(os, "add_dll_directory") and os.path.isdir(_dll_dir):
    _dll_handle = os.add_dll_directory(_dll_dir)

from ._cimg import *

sys.dont_write_bytecode = _old_dont_write
