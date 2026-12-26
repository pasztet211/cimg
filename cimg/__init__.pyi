import numpy as np
from pygame import Surface
from PIL import Image

class cimg:
    filename: str
    width: int
    height: int
    type: str
    pixel_arr: np.ndarray
    channels: int

    def __init__(self, filename: str) -> None: ...
    def uni(self) -> str: ...

class cimgb:
    filename: str
    width: int
    height: int
    type: str
    pixel_arr: np.ndarray
    channels: int

    def __init__(self, filename: str) -> None: ...
    def bytes(self) -> bytes: ...

def pyg(image: cimg | cimgb) -> Surface: ...
def pil(image: cimg | cimgb) -> Image.Image: ...
def csv(image: cimg | cimgb) -> str: ...