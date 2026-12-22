// clang-format off
// musl v1.2.5 src/math/asin.c @ 0784374d561435f7c787a555aeab8ede699ed298
// License: musl MIT or upstream notice below. See third_party/musl/COPYRIGHT.
// Terra port: namespace, binary64 non-FMA path, bit casts, explicit widths,
// hex constants, constexpr data, C++ syntax, no explicit FP flag or errno logic.
// /* origin: FreeBSD /usr/src/lib/msun/src/e_asin.c */
// /*
//  * ====================================================
//  * Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.
//  *
//  * Developed at SunSoft, a Sun Microsystems, Inc. business.
//  * Permission to use, copy, modify, and distribute this
//  * software is freely granted, provided that this notice
//  * is preserved.
//  * ====================================================
//  */
// /* asin(x)
//  * Method :
//  *      Since  asin(x) = x + x^3/6 + x^5*3/40 + x^7*15/336 + ...
//  *      we approximate asin(x) on [0,0.5] by
//  *              asin(x) = x + x*x^2*R(x^2)
//  *      where
//  *              R(x^2) is a rational approximation of (asin(x)-x)/x^3
//  *      and its remez error is bounded by
//  *              |(asin(x)-x)/x^3 - R(x^2)| < 2^(-58.75)
//  *
//  *      For x in [0.5,1]
//  *              asin(x) = pi/2-2*asin(sqrt((1-x)/2))
//  *      Let y = (1-x), z = y/2, s := sqrt(z), and pio2_hi+pio2_lo=pi/2;
//  *      then for x>0.98
//  *              asin(x) = pi/2 - 2*(s+s*z*R(z))
//  *                      = pio2_hi - (2*(s+s*z*R(z)) - pio2_lo)
//  *      For x<=0.98, let pio4_hi = pio2_hi/2, then
//  *              f = hi part of s;
//  *              c = sqrt(z) - f = (z-f*f)/(s+f)         ...f+c=sqrt(z)
//  *      and
//  *              asin(x) = pi/2 - 2*(s+s*z*R(z))
//  *                      = pio4_hi+(pio4-2s)-(2s*z*R(z)-pio2_lo)
//  *                      = pio4_hi+(pio4-2f)-(2s*z*R(z)-(pio2_lo+2c))
//  *
//  * Special cases:
//  *      if x is NaN, return x itself;
//  *      if |x|>1, return NaN with invalid signal.
//  *
//  */
#include "port.h"
namespace terra::math::impl {

static constexpr double
pio2_hi = 0x1.921fb54442d18p+0,
pio2_lo = 0x1.1a62633145c07p-54,

pS0 =  0x1.5555555555555p-3,
pS1 = -0x1.4d61203eb6f7dp-2,
pS2 =  0x1.9c1550e884455p-3,
pS3 = -0x1.48228b5688f3bp-5,
pS4 =  0x1.9efe07501b288p-11,
pS5 =  0x1.23de10dfdf709p-15,
qS1 = -0x1.33a271c8a2d4bp+1,
qS2 =  0x1.02ae59c598ac8p+1,
qS3 = -0x1.6066c1b8d0159p-1,
qS4 =  0x1.3b8c5b12e9282p-4;

static double R(double z)
{
	double p, q;
	p = z*(pS0+z*(pS1+z*(pS2+z*(pS3+z*(pS4+z*pS5)))));
	q = 0x1.0000000000000p+0+z*(qS1+z*(qS2+z*(qS3+z*qS4)));
	return p/q;
}

double det_asin(double x)
{
	double z,r,s;
	uint32_t hx,ix;

	GET_HIGH_WORD(hx, x);
	ix = hx & 0x7fffffff;

	if (ix >= 0x3ff00000) {
		uint32_t lx;
		GET_LOW_WORD(lx, x);
		if (((ix-0x3ff00000) | lx) == 0)

			return x*pio2_hi + 0x1p-120;
		return canonical_nan_f64();
	}

	if (ix < 0x3fe00000) {

		if (ix < 0x3e500000 && ix >= 0x00100000)
			return x;
		return x + x*R(x*x);
	}

	z = (1 - fabs(x))*0x1.0000000000000p-1;
	s = sqrt(z);
	r = R(z);
	if (ix >= 0x3fef3333) {
		x = pio2_hi-(2*(s+s*r)-pio2_lo);
	} else {
		double f,c;

		f = s;
		SET_LOW_WORD(f,0);
		c = (z-f*f)/(s+f);
		x = 0x1.0000000000000p-1*pio2_hi - (2*s*r - (pio2_lo-2*c) - (0x1.0000000000000p-1*pio2_hi-2*f));
	}
	if (hx >> 31)
		return -x;
	return x;
}

}
// clang-format on
