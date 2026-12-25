// SPDX-License-Identifier: GPL-3.0-or-later
// Display-light BT.2446 Method C, fixed OBS preset. Included by C and GLSL.
// Units: absolute cd/m^2 in, normalized linear sRGB out. No transfer curve here.
// Crosstalk A = 0.7 I + 0.1 J. Only the Y row of XYZ * A is needed:
// holding xy fixed scales all channels equally, so A^-1 cancels A.
// With 0% highlight desaturation, 409 nit only affects the unused Lab path.
// 203 nit is below the HDR knee (58.5 / .26 = 225), so the reference-white
// solver in the reference filter hits its lower bound k3 = .0001.
#ifndef PV_SDR_C
#define PV_SDR_C
#ifdef PV_GLSL
#define PV_REAL float
#define PV_FN
#else
#define PV_REAL double
#define PV_FN static inline
#endif
PV_FN PV_REAL sdrScale(PV_REAL r, PV_REAL g, PV_REAL b) {
    PV_REAL y = 0.28389*r + 0.57460*g + 0.14151*b;
    if (y <= 225.0) return 0.0026;
    // Natural-log shoulder with the same slope as the linear section.
    PV_REAL relative = 1.0 + (y - 225.0) / 224.9775;
    return (0.585 + 0.5849415 * log(relative)) / y;
}
#undef PV_FN
#undef PV_REAL
#endif
