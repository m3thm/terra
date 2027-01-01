// clang-format off
// musl v1.2.5 src/math/__cos.c @ 0784374d561435f7c787a555aeab8ede699ed298
// License: musl MIT or upstream notice below. See third_party/musl/COPYRIGHT.
// Terra port: namespace, binary64 non-FMA path, bit casts, explicit widths,
// hex constants, constexpr data, C++ syntax, no explicit FP flag or errno logic.
// /* origin: FreeBSD /usr/src/lib/msun/src/k_cos.c */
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
// /*
//  * __cos( x,  y )
//  * kernel cos function on [-pi/4, pi/4], pi/4 ~ 0.785398164
//  * Input x is assumed to be bounded by ~pi/4 in magnitude.
//  * Input y is the tail of x.
//  *
//  * Algorithm
//  *      1. Since cos(-x) = cos(x), we need only to consider positive x.
//  *      2. if x < 2^-27 (hx<0x3e400000 0), return 1 with inexact if x!=0.
//  *      3. cos(x) is approximated by a polynomial of degree 14 on
//  *         [0,pi/4]
//  *                                       4            14
//  *              cos(x) ~ 1 - x*x/2 + C1*x + ... + C6*x
//  *         where the remez error is
//  *
//  *      |              2     4     6     8     10    12     14 |     -58
//  *      |cos(x)-(1-.5*x +C1*x +C2*x +C3*x +C4*x +C5*x  +C6*x  )| <= 2
//  *      |                                                      |
//  *
//  *                     4     6     8     10    12     14
//  *      4. let r = C1*x +C2*x +C3*x +C4*x +C5*x  +C6*x  , then
//  *             cos(x) ~ 1 - x*x/2 + r
//  *         since cos(x+y) ~ cos(x) - sin(x)*y
//  *                        ~ cos(x) - x*y,
//  *         a correction term is necessary in cos(x) and hence
//  *              cos(x+y) = 1 - (x*x/2 - (r - x*y))
//  *         For better accuracy, rearrange to
//  *              cos(x+y) ~ w + (tmp + (r-x*y))
//  *         where w = 1 - x*x/2 and tmp is a tiny correction term
//  *         (1 - x*x/2 == w + tmp exactly in infinite precision).
//  *         The exactness of w + tmp in infinite precision depends on w
//  *         and tmp having the same precision as x.  If they have extra
//  *         precision due to compiler bugs, then the extra precision is
//  *         only good provided it is retained in all terms of the final
//  *         expression for cos().  Retention happens in all cases tested
//  *         under FreeBSD, so don't pessimize things by forcibly clipping
//  *         any extra precision in w.
//  */
#include "port.h"
namespace terra::math::impl {

static constexpr double
C1  =  0x1.555555555554cp-5,
C2  = -0x1.6c16c16c15177p-10,
C3  =  0x1.a01a019cb1590p-16,
C4  = -0x1.27e4f809c52adp-22,
C5  =  0x1.1ee9ebdb4b1c4p-29,
C6  = -0x1.8fae9be8838d4p-37;

double kernel_cos(double x, double y)
{
	double hz,z,r,w;

	z  = x*x;
	w  = z*z;
	r  = z*(C1+z*(C2+z*C3)) + w*w*(C4+z*(C5+z*C6));
	hz = 0x1.0000000000000p-1*z;
	w  = 0x1.0000000000000p+0-hz;
	return w + (((0x1.0000000000000p+0-w)-hz) + (z*r-x*y));
}

}
// clang-format on
