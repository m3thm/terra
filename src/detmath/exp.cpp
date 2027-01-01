// clang-format off
// musl v1.2.5 src/math/exp.c @ 0784374d561435f7c787a555aeab8ede699ed298
// License: musl MIT or upstream notice below. See third_party/musl/COPYRIGHT.
// Terra port: namespace, binary64 non-FMA path, bit casts, explicit widths,
// hex constants, constexpr data, C++ syntax, no explicit FP flag or errno logic.
// /*
//  * Double-precision e^x function.
//  *
//  * Copyright (c) 2018, Arm Limited.
//  * SPDX-License-Identifier: MIT
//  */
#include "port.h"
#include "exp_data.h"
namespace terra::math::impl {

#define N (1 << EXP_TABLE_BITS)
#define InvLn2N kernel_exp_data.invln2N
#define NegLn2hiN kernel_exp_data.negln2hiN
#define NegLn2loN kernel_exp_data.negln2loN
#define Shift kernel_exp_data.shift
#define T kernel_exp_data.tab
#define C2 kernel_exp_data.poly[5 - EXP_POLY_ORDER]
#define C3 kernel_exp_data.poly[6 - EXP_POLY_ORDER]
#define C4 kernel_exp_data.poly[7 - EXP_POLY_ORDER]
#define C5 kernel_exp_data.poly[8 - EXP_POLY_ORDER]

static inline double specialcase(double tmp, uint64_t sbits, uint64_t ki)
{
	double scale, y;

	if ((ki & 0x80000000) == 0) {

		sbits -= 1009ull << 52;
		scale = asdouble(sbits);
		y = 0x1p1009 * (scale + scale * tmp);
		return eval_as_double(y);
	}

	sbits += 1022ull << 52;
	scale = asdouble(sbits);
	y = scale + scale * tmp;
	if (y < 0x1.0000000000000p+0) {

		double hi, lo;
		lo = scale - y + scale * tmp;
		hi = 0x1.0000000000000p+0 + y;
		lo = 0x1.0000000000000p+0 - hi + y + lo;
		y = eval_as_double(hi + lo) - 0x1.0000000000000p+0;

	}
	y = 0x1p-1022 * y;
	return eval_as_double(y);
}

static inline uint32_t top12(double x)
{
	return asuint64(x) >> 52;
}

double det_exp(double x)
{
	uint32_t abstop;
	uint64_t ki, idx, top, sbits;
	double kd, z, r, r2, scale, tail, tmp;

	abstop = top12(x) & 0x7ff;
	if (predict_false(abstop - top12(0x1p-54) >= top12(0x1.0000000000000p+9) - top12(0x1p-54))) {
		if (abstop - top12(0x1p-54) >= 0x80000000)

			return 0x1.0000000000000p+0;
		if (abstop >= top12(0x1.0000000000000p+10)) {
			if (asuint64(x) == asuint64(-inf))
				return 0x0.0p+0;
			if (abstop >= top12(inf))
				return 0x1.0000000000000p+0 + x;
			if (asuint64(x) >> 63)
				return kernel_math_uflow(0);
			else
				return kernel_math_oflow(0);
		}

		abstop = 0;
	}

	z = InvLn2N * x;

	kd = eval_as_double(z + Shift);
	ki = asuint64(kd);
	kd -= Shift;

	r = x + kd * NegLn2hiN + kd * NegLn2loN;

	idx = 2 * (ki % N);
	top = ki << (52 - EXP_TABLE_BITS);
	tail = asdouble(T[idx]);

	sbits = T[idx + 1] + top;

	r2 = r * r;

	tmp = tail + r + r2 * (C2 + r * C3) + r2 * r2 * (C4 + r * C5);
	if (predict_false(abstop == 0))
		return specialcase(tmp, sbits, ki);
	scale = asdouble(sbits);

	return eval_as_double(scale + scale * tmp);
}

}
// clang-format on
