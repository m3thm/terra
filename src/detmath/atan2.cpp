// clang-format off
// musl v1.2.5 src/math/atan2.c @ 0784374d561435f7c787a555aeab8ede699ed298
// License: musl MIT or upstream notice below. See third_party/musl/COPYRIGHT.
// Terra port: namespace, binary64 non-FMA path, bit casts, explicit widths,
// hex constants, constexpr data, C++ syntax, no explicit FP flag or errno logic.
// /* origin: FreeBSD /usr/src/lib/msun/src/e_atan2.c */
// /*
//  * ====================================================
//  * Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.
//  *
//  * Developed at SunSoft, a Sun Microsystems, Inc. business.
//  * Permission to use, copy, modify, and distribute this
//  * software is freely granted, provided that this notice
//  * is preserved.
//  * ====================================================
//  *
//  */
// /* atan2(y,x)
//  * Method :
//  *      1. Reduce y to positive by atan2(y,x)=-atan2(-y,x).
//  *      2. Reduce x to positive by (if x and y are unexceptional):
//  *              ARG (x+iy) = arctan(y/x)           ... if x > 0,
//  *              ARG (x+iy) = pi - arctan[y/(-x)]   ... if x < 0,
//  *
//  * Special cases:
//  *
//  *      ATAN2((anything), NaN ) is NaN;
//  *      ATAN2(NAN , (anything) ) is NaN;
//  *      ATAN2(+-0, +(anything but NaN)) is +-0  ;
//  *      ATAN2(+-0, -(anything but NaN)) is +-pi ;
//  *      ATAN2(+-(anything but 0 and NaN), 0) is +-pi/2;
//  *      ATAN2(+-(anything but INF and NaN), +INF) is +-0 ;
//  *      ATAN2(+-(anything but INF and NaN), -INF) is +-pi;
//  *      ATAN2(+-INF,+INF ) is +-pi/4 ;
//  *      ATAN2(+-INF,-INF ) is +-3pi/4;
//  *      ATAN2(+-INF, (anything but,0,NaN, and INF)) is +-pi/2;
//  *
//  * Constants:
//  * The hexadecimal values are the intended ones for the following
//  * constants. The decimal values may be used, provided that the
//  * compiler will convert from decimal to binary accurately enough
//  * to produce the hexadecimal values shown.
//  */
#include "port.h"
namespace terra::math::impl {

static constexpr double
pi     = 0x1.921fb54442d18p+1,
pi_lo  = 0x1.1a62633145c07p-53;

double det_atan2(double y, double x)
{
	double z;
	uint32_t m,lx,ly,ix,iy;

	if (isnan(x) || isnan(y))
		return x+y;
	EXTRACT_WORDS(ix, lx, x);
	EXTRACT_WORDS(iy, ly, y);
	if (((ix-0x3ff00000) | lx) == 0)
		return det_atan(y);
	m = ((iy>>31)&1) | ((ix>>30)&2);
	ix = ix & 0x7fffffff;
	iy = iy & 0x7fffffff;

	if ((iy|ly) == 0) {
		switch(m) {
		case 0:
		case 1: return y;
		case 2: return  pi;
		case 3: return -pi;
		}
	}

	if ((ix|lx) == 0)
		return m&1 ? -pi/2 : pi/2;

	if (ix == 0x7ff00000) {
		if (iy == 0x7ff00000) {
			switch(m) {
			case 0: return  pi/4;
			case 1: return -pi/4;
			case 2: return  3*pi/4;
			case 3: return -3*pi/4;
			}
		} else {
			switch(m) {
			case 0: return  0x0.0p+0;
			case 1: return -0x0.0p+0;
			case 2: return  pi;
			case 3: return -pi;
			}
		}
	}

	if (ix+(64<<20) < iy || iy == 0x7ff00000)
		return m&1 ? -pi/2 : pi/2;

	if ((m&2) && iy+(64<<20) < ix)
		z = 0;
	else
		z = det_atan(fabs(y/x));
	switch (m) {
	case 0: return z;
	case 1: return -z;
	case 2: return pi - (z-pi_lo);
	default:
		return (z-pi_lo) - pi;
	}
}

}
// clang-format on
