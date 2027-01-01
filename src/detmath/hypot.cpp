// clang-format off
// musl v1.2.5 src/math/hypot.c @ 0784374d561435f7c787a555aeab8ede699ed298
// License: musl MIT or upstream notice below. See third_party/musl/COPYRIGHT.
// Terra port: namespace, binary64 non-FMA path, bit casts, explicit widths,
// hex constants, constexpr data, C++ syntax, no explicit FP flag or errno logic.

#include "port.h"
namespace terra::math::impl {

#define SPLIT (0x1p27 + 1)

static void sq(double *hi, double *lo, double x)
{
	double xh, xl, xc;

	xc = (double)x*SPLIT;
	xh = x - xc + xc;
	xl = x - xh;
	*hi = (double)x*x;
	*lo = xh*xh - *hi + 2*xh*xl + xl*xl;
}

double det_hypot(double x, double y)
{
	uint64_t ux=asuint64(x),uy=asuint64(y),ut;
	int ex, ey;
	double hx, lx, hy, ly, z;

	ux &= -1ULL>>1;
	uy &= -1ULL>>1;
	if (ux < uy) {
		ut = ux;
		ux = uy;
		uy = ut;
	}

	ex = ux>>52;
	ey = uy>>52;
	x = asdouble(ux);
	y = asdouble(uy);

	if (ey == 0x7ff)
		return y;
	if (ex == 0x7ff || uy == 0)
		return x;

	if (ex - ey > 64)
		return x + y;

	z = 1;
	if (ex > 0x3ff+510) {
		z = 0x1p700;
		x *= 0x1p-700;
		y *= 0x1p-700;
	} else if (ey < 0x3ff-450) {
		z = 0x1p-700;
		x *= 0x1p700;
		y *= 0x1p700;
	}
	sq(&hx, &lx, x);
	sq(&hy, &ly, y);
	return z*sqrt(ly+lx+hy+hx);
}

}
// clang-format on
