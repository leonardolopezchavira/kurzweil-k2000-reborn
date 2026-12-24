"""Collect the five ROM files the emulator needs: python get_roms.py <research roms folder> [out folder]"""
import hashlib, pathlib, sys, zipfile

src = pathlib.Path(sys.argv[1])
out = pathlib.Path(sys.argv[2]) if len(sys.argv) > 2 else pathlib.Path(__file__).parent.parent / "roms"


def one(pattern):
    found = list(src.glob(pattern))
    if len(found) != 1:
        sys.exit(f"{len(found)} files match {src / pattern}, need exactly 1")
    return found[0].read_bytes()


def check(name, hi, lo, md5):
    image = bytearray(len(hi) + len(lo))
    image[0::2], image[1::2] = hi, lo
    got = hashlib.md5(image).hexdigest()
    if not got.startswith(md5):
        sys.exit(f"{name}: MD5 is {got}, expected {md5}...")


zipped = src / "Kurzweil_K2000_v1.0_Calvin.zip"
if not zipped.is_file():
    sys.exit(f"missing {zipped}")
with zipfile.ZipFile(zipped) as z:
    eng_hi, eng_lo = z.read("V1.0_HI.BIN"), z.read("V1.0_LO.BIN")
su_hi, su_lo = one("k2000/*su_hi*v12ts*"), one("k2000/*su_lo*v12ts*")
font = one("lm24014w_0101.bin")
check("engine ROM", eng_hi, eng_lo, "a74c772b")
check("setup ROM", su_hi, su_lo, "25c69a33")
if len(font) != 1024:
    sys.exit("lm24014w_0101.bin is not 1024 bytes")

out.mkdir(parents=True, exist_ok=True)
for name, data in {"eng_hi": eng_hi, "eng_lo": eng_lo, "su_hi": su_hi, "su_lo": su_lo, "lcd_font": font}.items():
    (out / f"{name}.bin").write_bytes(data)
    print(f"{name}.bin {len(data)}")
