// clang-format off
// musl v1.2.5 src/math/cbrt.c @ 0784374d561435f7c787a555aeab8ede699ed298
// License: musl MIT or upstream notice below. See third_party/musl/COPYRIGHT.
// Terra port: namespace, binary64 non-FMA path, bit casts, explicit widths,
// hex constants, constexpr data, C++ syntax, no explicit FP flag or errno logic.
// /* origin: FreeBSD /usr/src/lib/msun/src/s_cbrt.c */
// /*
//  * ====================================================
//  * Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.
//  *
//  * Developed at SunPro, a Sun Microsystems, Inc. business.
//  * Permission to use, copy, modify, and distribute this
//  * software is freely granted, provided that this notice
//  * is preserved.
//  * ====================================================
//  *
//  * Optimized by Bruce D. Evans.
//  */
// /* cbrt(x)
//  * Return cube root of x
//  */
#include "port.h"
namespace terra::math::impl {

static constexpr uint32_t
B1 = 715094163,
B2 = 696219795;

static constexpr double
P0 =  0x1.e03e60f61e692p+0,
P1 = -0x1.e28e092f02420p+0,
P2 =  0x1.9f1604a49d6c2p+0,
P3 = -0x1.844cbbee751d9p-1,
P4 =  0x1.2b000d4e4edd7p-3;

double det_cbrt(double x)
{
	uint64_t u = asuint64(x);
	double r,s,t,w;
	uint32_t hx = u>>32 & 0x7fffffff;

	if (hx >= 0x7ff00000)
		return x+x;

	if (hx < 0x00100000) {
		u = asuint64(x*0x1p54);
		hx = u>>32 & 0x7fffffff;
		if (hx == 0)
			return x;
		hx = hx/3 + B2;
	} else
		hx = hx/3 + B1;
	u &= 1ULL<<63;
	u |= (uint64_t)hx << 32;
	t = asdouble(u);

	r = (t*t)*(t/x);
	t = t*((P0+r*(P1+r*P2))+((r*r)*r)*(P3+r*P4));

	u = asuint64(t);
	u = (u + 0x80000000) & 0xffffffffc0000000ULL;
	t = asdouble(u);

	s = t*t;
	r = x/s;
	w = t+t;
	r = (r-t)/(w+r);
	t = t+t*r;
	return t;
}

}
// clang-format on
