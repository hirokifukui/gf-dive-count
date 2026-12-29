"""Recompute the independent-implementation results and the last-dive scores used in the letter.
The Subsurface values are in subsurface/ss_out.txt. Run: python3 check_letter.py  (no dependencies)"""
from ndl_rep import *


def after(dives):
    """dives = [(depth m, bottom time min incl. descent, surface interval after it min), ...]"""
    p = surface()
    for d, bt, si in dives:
        p = seg(dive(p, d, bt), 0, 0, si)
    return p


def surface_gf(p):
    return max((x - PS) / (a + PS / b - PS) for x, a, b in zip(p, A, B))


def limit(p, gf):
    return ndl(p, 18, gf) / 60


# --- Table 1 -----------------------------------------------------------------
none = surface()
A60, B60 = after([(18, 50, 60)]), after([(18, 25, 60), (18, 25, 60)])
A120, B120 = after([(18, 50, 120)]), after([(18, 25, 60), (18, 25, 120)])
print("Limits for the next 18 m dive (min, incl. descent)")
for name, p, gf in [("none, GF 90", none, .90), ("A, 60 min, GF 70", A60, .70), ("B, 60 min, GF 60", B60, .60),
                    ("B, 60 min, GF 70", B60, .70), ("A, 120 min, GF 70", A120, .70),
                    ("B, 120 min, GF 60", B120, .60), ("B's second dive, GF 70", after([(18, 25, 60)]), .70)]:
    print(f"  {name:26s}{limit(p, gf):6.2f}")
print("GF on surfacing: A %.3f; B %.3f, %.3f" % (
    surface_gf(dive(none, 18, 50)), surface_gf(dive(none, 18, 25)),
    surface_gf(dive(after([(18, 25, 60)]), 18, 25))))
for t, a, b in (("60 min", A60, B60), ("120 min", A120, B120)):
    print(f"After {t}: A >= B in {sum(x >= y for x, y in zip(a, b))} of 16 compartments")

# --- Scoring of the 16 test cases (Fraedrich et al. 2026, Table 6) -------------
# case: (DCS observed, dives in the sequence, GF-High matched to the last dive)
CASES = {"V1": (1, 2, 75), "V2": (1, 2, 65), "V3": (1, 2, 78), "V4": (1, 3, 56), "T1": (1, 3, 68), "L1": (1, 3, 63),
         "B1": (1, 2, 108), "B2": (1, 3, 102), "V5": (0, 2, 57), "V6": (0, 2, 77), "H1": (0, 2, 93), "H2": (0, 2, 90),
         "H3": (0, 2, 95), "H4": (0, 3, 84), "H5": (0, 3, 80), "H6": (0, 3, 80)}


def score(rule):
    """A setting allows a case when it is at least the GF-High matched to the last dive."""
    allow = {k: rule(n) >= g for k, (_, n, g) in CASES.items()}
    return (sum(not allow[k] for k, c in CASES.items() if c[0]),
            sum(allow[k] for k, c in CASES.items() if not c[0]))


print("Test cases: DCS disallowed (of 8), no-DCS allowed (of 8)")
print("  90/70/60 ", score(lambda n: {2: 70, 3: 60}[n]))
print("  constant 60", score(lambda n: 60))
