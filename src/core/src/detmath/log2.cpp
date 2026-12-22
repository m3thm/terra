// clang-format off
// musl v1.2.5 src/math/log2.c @ 0784374d561435f7c787a555aeab8ede699ed298
// License: musl MIT or upstream notice below. See third_party/musl/COPYRIGHT.
// Terra port: namespace, binary64 non-FMA path, bit casts, explicit widths,
// hex constants, constexpr data, C++ syntax, no explicit FP flag or errno logic.
// /*
//  * Double-precision log2(x) function.
//  *
//  * Copyright (c) 2018, Arm Limited.
//  * SPDX-License-Identifier: MIT
//  */
#include "port.h"
#include "log2_data.h"
namespace terra::math::impl {

#define T kernel_log2_data.tab
#define T2 kernel_log2_data.tab2
#define B kernel_log2_data.poly1
#define A kernel_log2_data.poly
#define InvLn2hi kernel_log2_data.invln2hi
#define InvLn2lo kernel_log2_data.invln2lo
#define N (1 << LOG2_TABLE_BITS)
#define OFF 0x3fe6000000000000

static inline uint32_t top16(double x)
{
	return asuint64(x) >> 48;
}

double det_log2(double x)
{
	double z, r, r2, r4, y, invc, logc, kd, hi, lo, t1, t2, t3, p;
	uint64_t ix, iz, tmp;
	uint32_t top;
	int k, i;

	ix = asuint64(x);
	top = top16(x);
#define LO asuint64(0x1.0000000000000p+0 - 0x1.5b51p-5)
#define HI asuint64(0x1.0000000000000p+0 + 0x1.6ab2p-5)
	if (predict_false(ix - LO < HI - LO)) {

		if (predict_false(ix == asuint64(0x1.0000000000000p+0)))
			return 0;
		r = x - 0x1.0000000000000p+0;
		double rhi, rlo;
		rhi = asdouble(asuint64(r) & -1ULL << 32);
		rlo = r - rhi;
		hi = rhi * InvLn2hi;
		lo = rlo * InvLn2hi + r * InvLn2lo;

		r2 = r * r;
		r4 = r2 * r2;

		p = r2 * (B[0] + r * B[1]);
		y = hi + p;
		lo += hi - y + p;
		lo += r4 * (B[2] + r * B[3] + r2 * (B[4] + r * B[5]) +
			    r4 * (B[6] + r * B[7] + r2 * (B[8] + r * B[9])));
		y += lo;
		return eval_as_double(y);
	}
	if (predict_false(top - 0x0010 >= 0x7ff0 - 0x0010)) {

		if (ix * 2 == 0)
			return kernel_math_divzero(1);
		if (ix == asuint64(inf))
			return x;
		if ((top & 0x8000) || (top & 0x7ff0) == 0x7ff0)
			return kernel_math_invalid(x);

		ix = asuint64(x * 0x1p52);
		ix -= 52ULL << 52;
	}

	tmp = ix - OFF;
	i = (tmp >> (52 - LOG2_TABLE_BITS)) % N;
	k = (int64_t)tmp >> 52;
	iz = ix - (tmp & 0xfffULL << 52);
	invc = T[i].invc;
	logc = T[i].logc;
	z = asdouble(iz);
	kd = (double)k;

	double rhi, rlo;

	r = (z - T2[i].chi - T2[i].clo) * invc;
	rhi = asdouble(asuint64(r) & -1ULL << 32);
	rlo = r - rhi;
	t1 = rhi * InvLn2hi;
	t2 = rlo * InvLn2hi + r * InvLn2lo;

	t3 = kd + logc;
	hi = t3 + t1;
	lo = t3 - hi + t1 + t2;

	r2 = r * r;
	r4 = r2 * r2;

	p = A[0] + r * A[1] + r2 * (A[2] + r * A[3]) + r4 * (A[4] + r * A[5]);
	y = lo + r2 * p + hi;
	return eval_as_double(y);
}

}
// clang-format on
