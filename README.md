# Repetitive dives and gradient factors: code and outputs

Code and outputs for a letter on Fraedrich et al., *Validation and testing of selected decompression models for
repetitive dives*, Diving Hyperb Med 2026;56:400-407, doi 10.28920/dhm56.4.400-407.

The letter compares no-stop limits under a gradient-factor rule set by dive number (GF-High 90/70/60 for dives 1/2/3)
for two divers: A, 18 m for 50 min once; B, 18 m for 25 min twice.

Archived at Zenodo: https://doi.org/10.5281/zenodo.25741915

## Check the numbers (no dependencies)

    python3 check_letter.py

This recomputes Table 1 with the independent implementation, compares the 16 compartments and scores the 16 test cases.
Table 1 itself reports the Subsurface values (`subsurface/ss_out.txt`); the two agree to within 0.2 min.
The expected output is `check_letter.out`.

The scores compare each GF setting with the GF-High that Fraedrich et al. matched to the last dive (their Table 6).
They do not re-simulate the profiles or assess whether the earlier dives would be allowed.

## Files

- `ndl_rep.py`: independent implementation of the ZHL-16C no-stop limit with a single gradient factor
- `check_letter.py`, `check_letter.out`: check of the numbers in the letter
- `subsurface/rep_drv.cpp`: driver for the Subsurface planner; Subsurface itself carries the tissue state between dives
- `subsurface/input.txt`, `subsurface/ss_out.txt`: input lines and output

## Rebuild the Subsurface results

The driver links against Subsurface source commit 22804ae12bb0789043c19654757fac32bee16cd0. Its core objects are built by
a script in https://github.com/hirokifukui/gf-state-anchors (tag v1.0.0, doi 10.5281/zenodo.25033676).
Required: git, g++ with C++20, pkg-config, and the development files of Qt5Core, Qt5Gui, libxml2, libxslt and libgit2
(tested on Ubuntu 24.04).

    R=/absolute/path/to/this/archive
    git clone --branch v1.0.0 --depth 1 https://github.com/hirokifukui/gf-state-anchors.git
    cd gf-state-anchors/drivers
    bash build_all.sh subsurface
    B=build/subsurface
    F="-std=c++20 -O2 -fPIC $(pkg-config --cflags Qt5Core Qt5Gui libxml-2.0 libxslt libgit2)"
    g++ $F -I$B/shim -Iup/libdc/include -Iup/ss/core -Iup/ss -c "$R/subsurface/rep_drv.cpp" -o rep.o
    g++ -o rep_drv rep.o $(ls $B/obj/*.o | grep -vE "driver|nofloor") $(pkg-config --libs Qt5Core Qt5Gui)
    SS_SIB=60 SS_TISSUE=1 ./rep_drv < "$R/subsurface/input.txt"

Input line: `GF_low GF_high n  depth time GF_high ...  surface_interval depth`; GF_low = -1 means GF_low = GF_high.
`n` is the number of earlier dives. Depths are in metres; dive times are whole minutes and include descent; surface
intervals are in minutes.
`SS_SIB` sets the interval between earlier dives when it differs from the last one (60 for B in the 120-min row).
Settings: air, sea water, 1,013 mbar at the surface, descent 18 m/min, ascent 9 m/min, no safety stop.

## Licence

MIT (`LICENSE`) for the independent implementation, scripts and outputs. `subsurface/rep_drv.cpp` links against
Subsurface and is offered under GPL-2.0-only (`subsurface/LICENSE`).
