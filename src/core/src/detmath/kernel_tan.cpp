// clang-format off
// musl v1.2.5 src/math/__tan.c @ 0784374d561435f7c787a555aeab8ede699ed298
// License: musl MIT or upstream notice below. See third_party/musl/COPYRIGHT.
// Terra port: namespace, binary64 non-FMA path, bit casts, explicit widths,
// hex constants, constexpr data, C++ syntax, no explicit FP flag or errno logic.
// /* origin: FreeBSD /usr/src/lib/msun/src/k_tan.c */
// /*
//  * ====================================================
//  * Copyright 2004 Sun Microsystems, Inc.  All Rights Reserved.
//  *
//  * Permission to use, copy, modify, and distribute this
//  * software is freely granted, provided that this notice
//  * is preserved.
//  * ====================================================
//  */
// /* __tan( x, y, k )
//  * kernel tan function on ~[-pi/4, pi/4] (except on -0), pi/4 ~ 0.7854
//  * Input x is assumed to be bounded by ~pi/4 in magnitude.
//  * Input y is the tail of x.
//  * Input odd indicates whether tan (if odd = 0) or -1/tan (if odd = 1) is returned.
//  *
//  * Algorithm
//  *      1. Since tan(-x) = -tan(x), we need only to consider positive x.
//  *      2. Callers must return tan(-0) = -0 without calling here since our
//  *         odd polynomial is not evaluated in a way that preserves -0.
//  *         Callers may do the optimization tan(x) ~ x for tiny x.
//  *      3. tan(x) is approximated by a odd polynomial of degree 27 on
//  *         [0,0.67434]
//  *                               3             27
//  *              tan(x) ~ x + T1*x + ... + T13*x
//  *         where
//  *
//  *              |tan(x)         2     4            26   |     -59.2
//  *              |----- - (1+T1*x +T2*x +.... +T13*x    )| <= 2
//  *              |  x                                    |
//  *
//  *         Note: tan(x+y) = tan(x) + tan'(x)*y
//  *                        ~ tan(x) + (1+x*x)*y
//  *         Therefore, for better accuracy in computing tan(x+y), let
//  *                   3      2      2       2       2
//  *              r = x *(T2+x *(T3+x *(...+x *(T12+x *T13))))
//  *         then
//  *                                  3    2
//  *              tan(x+y) = x + (T1*x + (x *(r+y)+y))
//  *
//  *      4. For x in [0.67434,pi/4],  let y = pi/4 - x, then
//  *              tan(x) = tan(pi/4-y) = (1-tan(y))/(1+tan(y))
//  *                     = 1 - 2*(tan(y) - (tan(y)^2)/(1+tan(y)))
//  */
#include "port.h"
namespace terra::math::impl {

static constexpr double T[] = {
             0x1.5555555555563p-2,
             0x1.111111110fe7ap-3,
             0x1.ba1ba1bb341fep-5,
             0x1.664f48406d637p-6,
             0x1.226e3e96e8493p-7,
             0x1.d6d22c9560328p-9,
             0x1.7dbc8fee08315p-10,
             0x1.344d8f2f26501p-11,
             0x1.026f71a8d1068p-12,
             0x1.47e88a03792a6p-14,
             0x1.2b80f32f0a7e9p-14,
            -0x1.375cbdb605373p-16,
             0x1.b2a7074bf7ad4p-16,
},
pio4 =       0x1.921fb54442d18p-1,
pio4lo =     0x1.1a62633145c07p-55;

double kernel_tan(double x, double y, int odd)
{
	double z, r, v, w, s, a;
	double w0, a0;
	uint32_t hx;
	int big, sign=0;

	GET_HIGH_WORD(hx,x);
	big = (hx&0x7fffffff) >= 0x3FE59428;
	if (big) {
		sign = hx>>31;
		if (sign) {
			x = -x;
			y = -y;
		}
		x = (pio4 - x) + (pio4lo - y);
		y = 0x0.0p+0;
	}
	z = x * x;
	w = z * z;

	r = T[1] + w*(T[3] + w*(T[5] + w*(T[7] + w*(T[9] + w*T[11]))));
	v = z*(T[2] + w*(T[4] + w*(T[6] + w*(T[8] + w*(T[10] + w*T[12])))));
	s = z * x;
	r = y + z*(s*(r + v) + y) + s*T[0];
	w = x + r;
	if (big) {
		s = 1 - 2*odd;
		v = s - 0x1.0000000000000p+1 * (x + (r - w*w/(w + s)));
		return sign ? -v : v;
	}
	if (!odd)
		return w;

	w0 = w;
	SET_LOW_WORD(w0, 0);
	v = r - (w0 - x);
	a0 = a = -0x1.0000000000000p+0 / w;
	SET_LOW_WORD(a0, 0);
	return a0 + a*(0x1.0000000000000p+0 + a0*w0 + a0*v);
}

}
// clang-format on
