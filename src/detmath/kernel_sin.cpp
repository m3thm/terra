// clang-format off
// musl v1.2.5 src/math/__sin.c @ 0784374d561435f7c787a555aeab8ede699ed298
// License: musl MIT or upstream notice below. See third_party/musl/COPYRIGHT.
// Terra port: namespace, binary64 non-FMA path, bit casts, explicit widths,
// hex constants, constexpr data, C++ syntax, no explicit FP flag or errno logic.
// /* origin: FreeBSD /usr/src/lib/msun/src/k_sin.c */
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
// /* __sin( x, y, iy)
//  * kernel sin function on ~[-pi/4, pi/4] (except on -0), pi/4 ~ 0.7854
//  * Input x is assumed to be bounded by ~pi/4 in magnitude.
//  * Input y is the tail of x.
//  * Input iy indicates whether y is 0. (if iy=0, y assume to be 0).
//  *
//  * Algorithm
//  *      1. Since sin(-x) = -sin(x), we need only to consider positive x.
//  *      2. Callers must return sin(-0) = -0 without calling here since our
//  *         odd polynomial is not evaluated in a way that preserves -0.
//  *         Callers may do the optimization sin(x) ~ x for tiny x.
//  *      3. sin(x) is approximated by a polynomial of degree 13 on
//  *         [0,pi/4]
//  *                               3            13
//  *              sin(x) ~ x + S1*x + ... + S6*x
//  *         where
//  *
//  *      |sin(x)         2     4     6     8     10     12  |     -58
//  *      |----- - (1+S1*x +S2*x +S3*x +S4*x +S5*x  +S6*x   )| <= 2
//  *      |  x                                               |
//  *
//  *      4. sin(x+y) = sin(x) + sin'(x')*y
//  *                  ~ sin(x) + (1-x*x/2)*y
//  *         For better accuracy, let
//  *                   3      2      2      2      2
//  *              r = x *(S2+x *(S3+x *(S4+x *(S5+x *S6))))
//  *         then                   3    2
//  *              sin(x) = x + (S1*x + (x *(r-y/2)+y))
//  */
#include "port.h"
namespace terra::math::impl {

static constexpr double
S1  = -0x1.5555555555549p-3,
S2  =  0x1.111111110f8a6p-7,
S3  = -0x1.a01a019c161d5p-13,
S4  =  0x1.71de357b1fe7dp-19,
S5  = -0x1.ae5e68a2b9cebp-26,
S6  =  0x1.5d93a5acfd57cp-33;

double kernel_sin(double x, double y, int iy)
{
	double z,r,v,w;

	z = x*x;
	w = z*z;
	r = S2 + z*(S3 + z*S4) + z*w*(S5 + z*S6);
	v = z*x;
	if (iy == 0)
		return x + v*(S1 + z*r);
	else
		return x - ((z*(0x1.0000000000000p-1*y - v*r) - y) - v*S1);
}

}
// clang-format on
