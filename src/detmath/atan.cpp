// clang-format off
// musl v1.2.5 src/math/atan.c @ 0784374d561435f7c787a555aeab8ede699ed298
// License: musl MIT or upstream notice below. See third_party/musl/COPYRIGHT.
// Terra port: namespace, binary64 non-FMA path, bit casts, explicit widths,
// hex constants, constexpr data, C++ syntax, no explicit FP flag or errno logic.
// /* origin: FreeBSD /usr/src/lib/msun/src/s_atan.c */
// /*
//  * ====================================================
//  * Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.
//  *
//  * Developed at SunPro, a Sun Microsystems, Inc. business.
//  * Permission to use, copy, modify, and distribute this
//  * software is freely granted, provided that this notice
//  * is preserved.
//  * ====================================================
//  */
// /* atan(x)
//  * Method
//  *   1. Reduce x to positive by atan(x) = -atan(-x).
//  *   2. According to the integer k=4t+0.25 chopped, t=x, the argument
//  *      is further reduced to one of the following intervals and the
//  *      arctangent of t is evaluated by the corresponding formula:
//  *
//  *      [0,7/16]      atan(x) = t-t^3*(a1+t^2*(a2+...(a10+t^2*a11)...)
//  *      [7/16,11/16]  atan(x) = atan(1/2) + atan( (t-0.5)/(1+t/2) )
//  *      [11/16.19/16] atan(x) = atan( 1 ) + atan( (t-1)/(1+t) )
//  *      [19/16,39/16] atan(x) = atan(3/2) + atan( (t-1.5)/(1+1.5t) )
//  *      [39/16,INF]   atan(x) = atan(INF) + atan( -1/t )
//  *
//  * Constants:
//  * The hexadecimal values are the intended ones for the following
//  * constants. The decimal values may be used, provided that the
//  * compiler will convert from decimal to binary accurately enough
//  * to produce the hexadecimal values shown.
//  */
#include "port.h"
namespace terra::math::impl {

static constexpr double atanhi[] = {
  0x1.dac670561bb4fp-2,
  0x1.921fb54442d18p-1,
  0x1.f730bd281f69bp-1,
  0x1.921fb54442d18p+0,
};

static constexpr double atanlo[] = {
  0x1.a2b7f222f65e2p-56,
  0x1.1a62633145c07p-55,
  0x1.007887af0cbbdp-56,
  0x1.1a62633145c07p-54,
};

static constexpr double aT[] = {
  0x1.555555555550dp-2,
 -0x1.999999998ebc4p-3,
  0x1.24924920083ffp-3,
 -0x1.c71c6fe231671p-4,
  0x1.745cdc54c206ep-4,
 -0x1.3b0f2af749a6dp-4,
  0x1.10d66a0d03d51p-4,
 -0x1.dde2d52defd9ap-5,
  0x1.97b4b24760debp-5,
 -0x1.2b4442c6a6c2fp-5,
  0x1.0ad3ae322da11p-6,
};

double det_atan(double x)
{
	double w,s1,s2,z;
	uint32_t ix,sign;
	int id;

	GET_HIGH_WORD(ix, x);
	sign = ix >> 31;
	ix &= 0x7fffffff;
	if (ix >= 0x44100000) {
		if (isnan(x))
			return x;
		z = atanhi[3] + 0x1p-120;
		return sign ? -z : z;
	}
	if (ix < 0x3fdc0000) {
		if (ix < 0x3e400000) {

			return x;
		}
		id = -1;
	} else {
		x = fabs(x);
		if (ix < 0x3ff30000) {
			if (ix < 0x3fe60000) {
				id = 0;
				x = (0x1.0000000000000p+1*x-0x1.0000000000000p+0)/(0x1.0000000000000p+1+x);
			} else {
				id = 1;
				x = (x-0x1.0000000000000p+0)/(x+0x1.0000000000000p+0);
			}
		} else {
			if (ix < 0x40038000) {
				id = 2;
				x = (x-0x1.8000000000000p+0)/(0x1.0000000000000p+0+0x1.8000000000000p+0*x);
			} else {
				id = 3;
				x = -0x1.0000000000000p+0/x;
			}
		}
	}

	z = x*x;
	w = z*z;

	s1 = z*(aT[0]+w*(aT[2]+w*(aT[4]+w*(aT[6]+w*(aT[8]+w*aT[10])))));
	s2 = w*(aT[1]+w*(aT[3]+w*(aT[5]+w*(aT[7]+w*aT[9]))));
	if (id < 0)
		return x - x*(s1+s2);
	z = atanhi[id] - (x*(s1+s2) - atanlo[id] - x);
	return sign ? -z : z;
}

}
// clang-format on
