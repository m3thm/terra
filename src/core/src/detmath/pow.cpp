// clang-format off
// musl v1.2.5 src/math/pow.c @ 0784374d561435f7c787a555aeab8ede699ed298
// License: musl MIT or upstream notice below. See third_party/musl/COPYRIGHT.
// Terra port: namespace, binary64 non-FMA path, bit casts, explicit widths,
// hex constants, constexpr data, C++ syntax, no explicit FP flag or errno logic.
// /*
//  * Double-precision x^y function.
//  *
//  * Copyright (c) 2018, Arm Limited.
//  * SPDX-License-Identifier: MIT
//  */
#include "port.h"
#include "exp_data.h"
#include "pow_data.h"
namespace terra::math::impl {

#define T kernel_pow_log_data.tab
#define A kernel_pow_log_data.poly
#define Ln2hi kernel_pow_log_data.ln2hi
#define Ln2lo kernel_pow_log_data.ln2lo
#define N (1 << POW_LOG_TABLE_BITS)
#define OFF 0x3fe6955500000000

static inline uint32_t top12(double x)
{
	return asuint64(x) >> 52;
}

static inline double log_inline(uint64_t ix, double *tail)
{

	double z, r, y, invc, logc, logctail, kd, hi, t1, t2, lo, lo1, lo2, p;
	uint64_t iz, tmp;
	int k, i;

	tmp = ix - OFF;
	i = (tmp >> (52 - POW_LOG_TABLE_BITS)) % N;
	k = (int64_t)tmp >> 52;
	iz = ix - (tmp & 0xfffULL << 52);
	z = asdouble(iz);
	kd = (double)k;

	invc = T[i].invc;
	logc = T[i].logc;
	logctail = T[i].logctail;

	double zhi = asdouble((iz + (1ULL << 31)) & (-1ULL << 32));
	double zlo = z - zhi;
	double rhi = zhi * invc - 0x1.0000000000000p+0;
	double rlo = zlo * invc;
	r = rhi + rlo;

	t1 = kd * Ln2hi + logc;
	t2 = t1 + r;
	lo1 = kd * Ln2lo + logctail;
	lo2 = t1 - t2 + r;

	double ar, ar2, ar3, lo3, lo4;
	ar = A[0] * r;
	ar2 = r * ar;
	ar3 = r * ar2;

	double arhi = A[0] * rhi;
	double arhi2 = rhi * arhi;
	hi = t2 + arhi2;
	lo3 = rlo * (ar + arhi);
	lo4 = t2 - hi + arhi2;

	p = (ar3 * (A[1] + r * A[2] +
		    ar2 * (A[3] + r * A[4] + ar2 * (A[5] + r * A[6]))));
	lo = lo1 + lo2 + lo3 + lo4 + p;
	y = hi + lo;
	*tail = hi - y + lo;
	return y;
}

#undef N
#undef T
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
#define C6 kernel_exp_data.poly[9 - EXP_POLY_ORDER]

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
	if (fabs(y) < 0x1.0000000000000p+0) {

		double hi, lo, one = 0x1.0000000000000p+0;
		if (y < 0x0.0p+0)
			one = -0x1.0000000000000p+0;
		lo = scale - y + scale * tmp;
		hi = one + y;
		lo = one - hi + y + lo;
		y = eval_as_double(hi + lo) - one;

		if (y == 0x0.0p+0)
			y = asdouble(sbits & 0x8000000000000000);

	}
	y = 0x1p-1022 * y;
	return eval_as_double(y);
}

#define SIGN_BIAS (0x800 << EXP_TABLE_BITS)

static inline double exp_inline(double x, double xtail, uint32_t sign_bias)
{
	uint32_t abstop;
	uint64_t ki, idx, top, sbits;

	double kd, z, r, r2, scale, tail, tmp;

	abstop = top12(x) & 0x7ff;
	if (predict_false(abstop - top12(0x1p-54) >=
			  top12(0x1.0000000000000p+9) - top12(0x1p-54))) {
		if (abstop - top12(0x1p-54) >= 0x80000000) {

			double one = 0x1.0000000000000p+0;
			return sign_bias ? -one : one;
		}
		if (abstop >= top12(0x1.0000000000000p+10)) {

			if (asuint64(x) >> 63)
				return kernel_math_uflow(sign_bias);
			else
				return kernel_math_oflow(sign_bias);
		}

		abstop = 0;
	}

	z = InvLn2N * x;

	kd = eval_as_double(z + Shift);
	ki = asuint64(kd);
	kd -= Shift;

	r = x + kd * NegLn2hiN + kd * NegLn2loN;

	r += xtail;

	idx = 2 * (ki % N);
	top = (ki + sign_bias) << (52 - EXP_TABLE_BITS);
	tail = asdouble(T[idx]);

	sbits = T[idx + 1] + top;

	r2 = r * r;

	tmp = tail + r + r2 * (C2 + r * C3) + r2 * r2 * (C4 + r * C5);
	if (predict_false(abstop == 0))
		return specialcase(tmp, sbits, ki);
	scale = asdouble(sbits);

	return eval_as_double(scale + scale * tmp);
}

static inline int checkint(uint64_t iy)
{
	int e = iy >> 52 & 0x7ff;
	if (e < 0x3ff)
		return 0;
	if (e > 0x3ff + 52)
		return 2;
	if (iy & ((1ULL << (0x3ff + 52 - e)) - 1))
		return 0;
	if (iy & (1ULL << (0x3ff + 52 - e)))
		return 1;
	return 2;
}

static inline int zeroinfnan(uint64_t i)
{
	return 2 * i - 1 >= 2 * asuint64(inf) - 1;
}

double det_pow(double x, double y)
{
	uint32_t sign_bias = 0;
	uint64_t ix, iy;
	uint32_t topx, topy;

	ix = asuint64(x);
	iy = asuint64(y);
	topx = top12(x);
	topy = top12(y);
	if (predict_false(topx - 0x001 >= 0x7ff - 0x001 ||
			  (topy & 0x7ff) - 0x3be >= 0x43e - 0x3be)) {

		if (predict_false(zeroinfnan(iy))) {
			if (2 * iy == 0)
				return 0x1.0000000000000p+0;
			if (ix == asuint64(0x1.0000000000000p+0))
				return 0x1.0000000000000p+0;
			if (2 * ix > 2 * asuint64(inf) ||
			    2 * iy > 2 * asuint64(inf))
				return x + y;
			if (2 * ix == 2 * asuint64(0x1.0000000000000p+0))
				return 0x1.0000000000000p+0;
			if ((2 * ix < 2 * asuint64(0x1.0000000000000p+0)) == !(iy >> 63))
				return 0x0.0p+0;
			return y * y;
		}
		if (predict_false(zeroinfnan(ix))) {
			double x2 = x * x;
			if (ix >> 63 && checkint(iy) == 1)
				x2 = -x2;

			return iy >> 63 ? std::copysign(x2 == 0 ? inf : 0.0,x2) : x2;
		}

		if (ix >> 63) {

			int yint = checkint(iy);
			if (yint == 0)
				return kernel_math_invalid(x);
			if (yint == 1)
				sign_bias = SIGN_BIAS;
			ix &= 0x7fffffffffffffff;
			topx &= 0x7ff;
		}
		if ((topy & 0x7ff) - 0x3be >= 0x43e - 0x3be) {

			if (ix == asuint64(0x1.0000000000000p+0))
				return 0x1.0000000000000p+0;
			if ((topy & 0x7ff) < 0x3be) {

					return 0x1.0000000000000p+0;
			}
			return (ix > asuint64(0x1.0000000000000p+0)) == (topy < 0x800) ?
				       kernel_math_oflow(0) :
				       kernel_math_uflow(0);
		}
		if (topx == 0) {

			ix = asuint64(x * 0x1p52);
			ix &= 0x7fffffffffffffff;
			ix -= 52ULL << 52;
		}
	}

	double lo;
	double hi = log_inline(ix, &lo);
	double ehi, elo;
	double yhi = asdouble(iy & -1ULL << 27);
	double ylo = y - yhi;
	double lhi = asdouble(asuint64(hi) & -1ULL << 27);
	double llo = hi - lhi + lo;
	ehi = yhi * lhi;
	elo = ylo * lhi + y * llo;

	return exp_inline(ehi, elo, sign_bias);
}

}
// clang-format on
