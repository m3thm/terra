// clang-format off
// musl v1.2.5 src/math/acos.c @ 0784374d561435f7c787a555aeab8ede699ed298
// License: musl MIT or upstream notice below. See third_party/musl/COPYRIGHT.
// Terra port: namespace, binary64 non-FMA path, bit casts, explicit widths,
// hex constants, constexpr data, C++ syntax, no explicit FP flag or errno logic.
// /* origin: FreeBSD /usr/src/lib/msun/src/e_acos.c */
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
// /* acos(x)
//  * Method :
//  *      acos(x)  = pi/2 - asin(x)
//  *      acos(-x) = pi/2 + asin(x)
//  * For |x|<=0.5
//  *      acos(x) = pi/2 - (x + x*x^2*R(x^2))     (see asin.c)
//  * For x>0.5
//  *      acos(x) = pi/2 - (pi/2 - 2asin(sqrt((1-x)/2)))
//  *              = 2asin(sqrt((1-x)/2))
//  *              = 2s + 2s*z*R(z)        ...z=(1-x)/2, s=sqrt(z)
//  *              = 2f + (2c + 2s*z*R(z))
//  *     where f=hi part of s, and c = (z-f*f)/(s+f) is the correction term
//  *     for f so that f+c ~ sqrt(z).
//  * For x<-0.5
//  *      acos(x) = pi - 2asin(sqrt((1-|x|)/2))
//  *              = pi - 0.5*(s+s*z*R(z)), where z=(1-|x|)/2,s=sqrt(z)
//  *
//  * Special cases:
//  *      if x is NaN, return x itself;
//  *      if |x|>1, return NaN with invalid signal.
//  *
//  * Function needed: sqrt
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

double det_acos(double x)
{
	double z,w,s,c,df;
	uint32_t hx,ix;

	GET_HIGH_WORD(hx, x);
	ix = hx & 0x7fffffff;

	if (ix >= 0x3ff00000) {
		uint32_t lx;

		GET_LOW_WORD(lx,x);
		if (((ix-0x3ff00000) | lx) == 0) {

			if (hx >> 31)
				return 2*pio2_hi + 0x1p-120;
			return 0;
		}
		return canonical_nan_f64();
	}

	if (ix < 0x3fe00000) {
		if (ix <= 0x3c600000)
			return pio2_hi + 0x1p-120;
		return pio2_hi - (x - (pio2_lo-x*R(x*x)));
	}

	if (hx >> 31) {
		z = (0x1.0000000000000p+0+x)*0x1.0000000000000p-1;
		s = sqrt(z);
		w = R(z)*s-pio2_lo;
		return 2*(pio2_hi - (s+w));
	}

	z = (0x1.0000000000000p+0-x)*0x1.0000000000000p-1;
	s = sqrt(z);
	df = s;
	SET_LOW_WORD(df,0);
	c = (z-df*df)/(s+df);
	w = R(z)*s+c;
	return 2*(df+w);
}

}
// clang-format on
