"""k2emu's own input handling. Run: python tests/check_k2emu.py K2EMU ROMS SAVED_RAM"""
import pathlib, subprocess, sys

emu, roms, ram = (str(pathlib.Path(a).resolve()) for a in sys.argv[1:])


def run(*args):
    try:
        r = subprocess.run([emu, "--roms", roms, *args], capture_output=True, text=True, timeout=20)
        return r.returncode, r.stderr
    except subprocess.TimeoutExpired:
        return "still running after 20 s", ""


def program(n):
    return run("--ram-in", ram, "--run", "2500", "--midi", f"B000{n // 100:02X}B020{n // 100:02X}C0{n % 100:02X}",
               "--run", "1000", "--midi", "903C64", "--run", "200")


bad = 0
for what, (code, err), want, text in [
    *((f"--run {t}", run("--run", t), 2, "--run") for t in ("-5", "abc", "2s", "", "99999999999999999999")),
    ("--run 5", run("--run", "5"), 0, ""),
    ("--midi 9x", run("--midi", "9x"), 2, "hex"),
    ("program 126, a playback mode that isn't built", program(126), 0, "playback mode"),
]:
    if code != want or text not in err:
        bad += 1
        print(f"FAIL {what}: exit {code}, {err.strip()!r}")
code, err = program(98)
if code or err:
    bad += 1
    print(f"FAIL program 98: exit {code}, {err.strip()!r}")
print("k2emu:", f"{bad} failed" if bad else "all passed")
sys.exit(bad > 0)
