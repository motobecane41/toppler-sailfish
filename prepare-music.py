"""Decode the original mono soundtrack on the build host with libsndfile."""
import ctypes as c
from pathlib import Path
import sys
import wave

base = Path(__file__).resolve().parent / "toppler"
lib = c.CDLL("libsndfile.so.1")
lib.sf_open.restype = c.c_void_p
lib.sf_readf_short.restype = c.c_int64
info = (c.c_int64 * 4)()
src = c.c_void_p(lib.sf_open(bytes(base / "toppler.ogg"), 0x10, info))
if not src:
    raise RuntimeError("Cannot open toppler.ogg")
try:
    rate, channels = (c.c_int * 2).from_buffer(info, 8)
    if (rate, channels, sys.byteorder) != (22050, 1, "little"):
        raise ValueError("Expected 22050 Hz mono and a little-endian host")
    samples = (c.c_short * info[0])()
    if lib.sf_readf_short(src, samples, c.c_int64(info[0])) != info[0]:
        raise IOError("Incomplete soundtrack")
    with wave.open(str(base / "toppler.wav"), "wb") as out:
        out.setparams((1, 2, rate, 0, "NONE", "NONE"))
        out.writeframes(bytes(samples))
finally:
    lib.sf_close(src)
