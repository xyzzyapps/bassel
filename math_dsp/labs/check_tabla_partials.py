"""Measured tabla partials.

The Electronic Tabla thesis (Princeton Sound Lab) analyses recorded Dahina
strokes and reports the strong spectral peaks. Its two examples have
fundamentals near 129 Hz and 172 Hz, with peaks at near-integer multiples.
This lab takes those measured frequencies and computes how well each set fits
a harmonic ladder - the property the syahi is supposed to create, and the one
bassel's tabla presets target.

Run: python check_tabla_partials.py
"""
measured = {
    "Dahina stroke, f0 ~ 129 Hz": [129.0, 258.0, 387.0],
    "Dahina stroke, f0 ~ 172 Hz": [172.0, 344.0, 689.0, 1033.0, 1378.0],
}

print("  stroke                       multiple of f0          worst error %")
for name, freqs in measured.items():
    f0 = freqs[0]
    mult = [f / f0 for f in freqs]
    err = [100.0 * abs(m - round(m)) / round(m) for m in mult]
    shown = " ".join(f"{m:6.3f}" for m in mult)
    print(f"  {name:28s} {shown}   {max(err):8.3f}")

print()
print("Reading: the measured peaks sit within about half a percent of whole")
print("multiples of the fundamental, so the struck Dahina really is close to")
print("periodic - the harmonic ladder Raman explained. bassel's Tabla Dayan")
print("preset produces 1 : 2.00 : 3.05, the same ladder, and test_presets")
print("asserts the second partial lands near 2x.")
