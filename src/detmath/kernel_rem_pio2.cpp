// clang-format off
// musl v1.2.5 src/math/__rem_pio2.c @ 0784374d561435f7c787a555aeab8ede699ed298
// License: musl MIT or upstream notice below. See third_party/musl/COPYRIGHT.
// Terra port: namespace, binary64 non-FMA path, bit casts, explicit widths,
// hex constants, constexpr data, C++ syntax, no explicit FP flag or errno logic.
// /* origin: FreeBSD /usr/src/lib/msun/src/e_rem_pio2.c */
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
//  * Optimized by Bruce D. Evans.
//  */
// /* __rem_pio2(x,y)
//  *
//  * return the remainder of x rem pi/2 in y[0]+y[1]
//  * use __rem_pio2_large() for large x
//  */
#include "port.h"
namespace terra::math::impl {

#define EPS DBL_EPSILON

static constexpr double
toint   = 0x1.8000000000000p+0/EPS,
pio4    = 0x1.921fb54442d18p-1,
invpio2 = 0x1.45f306dc9c883p-1,
pio2_1  = 0x1.921fb54400000p+0,
pio2_1t = 0x1.0b4611a626331p-34,
pio2_2  = 0x1.0b4611a600000p-34,
pio2_2t = 0x1.3198a2e037073p-69,
pio2_3  = 0x1.3198a2e000000p-69,
pio2_3t = 0x1.b839a252049c1p-104;

int kernel_rem_pio2(double x, double *y)
{
	uint64_t u = asuint64(x);
	double z,w,t,r,fn;
	double tx[3],ty[2];
	uint32_t ix;
	int sign, n, ex, ey, i;

	sign = u>>63;
	ix = u>>32 & 0x7fffffff;
	if (ix <= 0x400f6a7a) {
		if ((ix & 0xfffff) == 0x921fb)
			goto medium;
		if (ix <= 0x4002d97c) {
			if (!sign) {
				z = x - pio2_1;
				y[0] = z - pio2_1t;
				y[1] = (z-y[0]) - pio2_1t;
				return 1;
			} else {
				z = x + pio2_1;
				y[0] = z + pio2_1t;
				y[1] = (z-y[0]) + pio2_1t;
				return -1;
			}
		} else {
			if (!sign) {
				z = x - 2*pio2_1;
				y[0] = z - 2*pio2_1t;
				y[1] = (z-y[0]) - 2*pio2_1t;
				return 2;
			} else {
				z = x + 2*pio2_1;
				y[0] = z + 2*pio2_1t;
				y[1] = (z-y[0]) + 2*pio2_1t;
				return -2;
			}
		}
	}
	if (ix <= 0x401c463b) {
		if (ix <= 0x4015fdbc) {
			if (ix == 0x4012d97c)
				goto medium;
			if (!sign) {
				z = x - 3*pio2_1;
				y[0] = z - 3*pio2_1t;
				y[1] = (z-y[0]) - 3*pio2_1t;
				return 3;
			} else {
				z = x + 3*pio2_1;
				y[0] = z + 3*pio2_1t;
				y[1] = (z-y[0]) + 3*pio2_1t;
				return -3;
			}
		} else {
			if (ix == 0x401921fb)
				goto medium;
			if (!sign) {
				z = x - 4*pio2_1;
				y[0] = z - 4*pio2_1t;
				y[1] = (z-y[0]) - 4*pio2_1t;
				return 4;
			} else {
				z = x + 4*pio2_1;
				y[0] = z + 4*pio2_1t;
				y[1] = (z-y[0]) + 4*pio2_1t;
				return -4;
			}
		}
	}
	if (ix < 0x413921fb) {
medium:

		fn = (double)x*invpio2 + toint - toint;
		n = (int32_t)fn;
		r = x - fn*pio2_1;
		w = fn*pio2_1t;

		if (predict_false(r - w < -pio4)) {
			n--;
			fn--;
			r = x - fn*pio2_1;
			w = fn*pio2_1t;
		} else if (predict_false(r - w > pio4)) {
			n++;
			fn++;
			r = x - fn*pio2_1;
			w = fn*pio2_1t;
		}
		y[0] = r - w;
		u = asuint64(y[0]);
		ey = u>>52 & 0x7ff;
		ex = ix>>20;
		if (ex - ey > 16) {
			t = r;
			w = fn*pio2_2;
			r = t - w;
			w = fn*pio2_2t - ((t-r)-w);
			y[0] = r - w;
			u = asuint64(y[0]);
			ey = u>>52 & 0x7ff;
			if (ex - ey > 49) {
				t = r;
				w = fn*pio2_3;
				r = t - w;
				w = fn*pio2_3t - ((t-r)-w);
				y[0] = r - w;
			}
		}
		y[1] = (r - y[0]) - w;
		return n;
	}

	if (ix >= 0x7ff00000) {
		y[0] = y[1] = x - x;
		return 0;
	}

	u = asuint64(x);
	u &= (uint64_t)-1>>12;
	u |= (uint64_t)(0x3ff + 23)<<52;
	z = asdouble(u);
	for (i=0; i < 2; i++) {
		tx[i] = (double)(int32_t)z;
		z     = (z-tx[i])*0x1p24;
	}
	tx[i] = z;

	while (tx[i] == 0x0.0p+0)
		i--;
	n = kernel_rem_pio2_large(tx,ty,(int)(ix>>20)-(0x3ff+23),i+1,1);
	if (sign) {
		y[0] = -ty[0];
		y[1] = -ty[1];
		return -n;
	}
	y[0] = ty[0];
	y[1] = ty[1];
	return n;
}

}
// clang-format on
