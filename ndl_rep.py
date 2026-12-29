"""Independent implementation (separate from Subsurface) of the repetitive-dive no-stop limit
under Buhlmann ZHL-16C (N2, compartment 1 = 5 min) with a single gradient factor.

Conventions (chosen to match the Subsurface desktop planner's defaults):
  air (fN2 0.79), water vapour 0.0627 bar, surface 1.013 bar, sea water
  (1 m = 0.10300*0.981 bar = 0.101043 bar), descent 18 m/min, ascent 9 m/min,
  bottom time includes the descent, no safety stop, surface intervals at 1.013 bar on air.
No-stop limit: the longest bottom time (1 s resolution) for which a direct ascent never
places the GF-modified tolerated ambient pressure of any compartment above ambient.
"""
import math
A = [1.1696,1.0,0.8618,0.7562,0.62,0.5043,0.441,0.4,0.375,0.35,0.3295,0.3065,0.2835,0.261,0.248,0.2327]
B = [0.5578,0.6514,0.7222,0.7825,0.8126,0.8434,0.8693,0.8910,0.9092,0.9222,0.9319,0.9403,0.9477,0.9544,0.9602,0.9653]
HT = [5.0,8.0,12.5,18.5,27.0,38.3,54.3,77.0,109.0,146.0,187.0,239.0,305.0,390.0,498.0,635.0]
K = [math.log(2)/h for h in HT]
FN2, WV, PS, BAR_PER_M = 0.79, 0.0627, 1.013, 0.10300*0.981
DESC, ASC = 18.0, 9.0   # m/min

def amb(d): return PS + d*BAR_PER_M
def insp(d): return (amb(d)-WV)*FN2

def seg(p, d0, d1, t):
    """Schreiner update over t min from depth d0 to d1 (linear)."""
    if t <= 0: return p[:]
    pi0, r = insp(d0), (insp(d1)-insp(d0))/t
    return [pi0 + r*(t-1/k) - (pi0 - x - r/k)*math.exp(-k*t) for x,k in zip(p,K)]

def surface(): return [insp(0)]*16  # equilibrium (Subsurface initialises with an N2 fraction of 0.781)

def dive(p, d, bt):
    """square dive to d m, bottom time bt min incl. descent, direct ascent; returns state at surface."""
    td = d/DESC
    p = seg(p, 0, d, td); p = seg(p, d, d, bt-td); return seg(p, d, 0, d/ASC)

def ok_ascent(p, d, gf, dt=1/60):
    """direct ascent from d at ASC; tolerated ambient (GF-modified) must stay <= ambient."""
    depth = d
    while True:
        P = amb(depth)
        for x,a,b in zip(p,A,B):
            if (x - a*gf)/(gf/b - gf + 1) > P + 1e-12: return False
        if depth <= 0: return True
        nd = max(0.0, depth - ASC*dt)
        p = seg(p, depth, nd, (depth-nd)/ASC); depth = nd

def ndl(p, d, gf):
    """longest bottom time (s, incl. descent) with a no-stop direct ascent."""
    td = d/DESC
    def fine(bt_s):
        bt = bt_s/60
        q = seg(seg(p,0,d,td), d, d, bt-td)
        return ok_ascent(q, d, gf)
    lo, hi = int(math.ceil(td*60)), 300*60
    if not fine(lo): return 0
    if fine(hi): raise ValueError("no-stop limit is 300 min or more: outside the range of this script")
    while hi-lo > 1:
        m = (lo+hi)//2
        lo, hi = (m, hi) if fine(m) else (lo, m)
    return lo

def day(prev, si):
    """prev = [(depth, bt_min), ...]; surface interval si min after each; state at start of next dive."""
    p = surface()
    for d,bt in prev:
        p = dive(p, d, bt); p = seg(p, 0, 0, si)
    return p
