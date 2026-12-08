import sys, numpy as np
from PIL import Image
# Convert a JPEG to raw little-endian RGB565, like the JPEG decoder gives on the board.
im = Image.open(sys.argv[1]).convert("RGB")
a = np.asarray(im).astype(np.uint16)
v = ((a[:,:,0] >> 3) << 11) | ((a[:,:,1] >> 2) << 5) | (a[:,:,2] >> 3)
v.astype("<u2").tofile(sys.argv[2]); print(im.size[0], im.size[1])
