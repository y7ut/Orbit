"""Compare opaque centres, excluding dynamic paper, antialiasing and seams."""
from pathlib import Path
import sys

def quadrants(path):
    raw = Path(path).read_bytes()
    assert len(raw) == 360 * 360 * 4, path
    for x in (86, 190):
        for y in (78, 182):
            yield b"".join(raw[(360*j+x)*4:(360*j+x+84)*4] for j in range(y, y+84))

if __name__ == "__main__":
    base, cold, settled = (list(quadrants(path)) for path in sys.argv[1:])
    assert len(set(cold)) == 4, "expected four distinct album covers"
    assert cold == settled, "cover changed after reversal"
    for old, new in zip(base, settled):
        error = sum(abs(a-b) for a, b in zip(old, new)) / (84*84*3)
        print(f"mean channel difference {error:.3f}")
        assert error < 2, "unexpected artwork or order"
    print("PASS all four quadrants after reversal")
