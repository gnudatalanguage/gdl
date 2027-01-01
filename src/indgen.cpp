#include "includefirst.hpp"
#include "indgen.hpp"
#include "real2int.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <limits>
#include <type_traits>

namespace gdl {

namespace {
constexpr DDouble long64Limit = -static_cast<DDouble>(std::numeric_limits<DLong64>::min());

// The build disables contraction for this file. Force a storage-precision
// rounding on compilers without that option or with excess precision (x87).
template<typename Real>
inline Real rounded(Real value) {
#if defined(GDL_INDGEN_SEPARATE_ROUNDING) && FLT_EVAL_METHOD == 0
  return value;
#else
  volatile Real stored = value;
  return stored;
#endif
}

template<typename Real, typename Index>
inline Real indexValue(Real first, Real step, Index i) {
  const Real product = rounded(rounded(static_cast<Real>(i)) * step);
  return rounded(first + product);
}

// An integer progression matches the IDL tests for representable START and
// whole LONG64 strides. The floating-point path uses the same conversion
// windows as FIX.
template<typename Array>
std::enable_if_t<Array::IS_INTEGER>
fillScaled(Array& result, DDouble first, DDouble step) {
  if (first >= -long64Limit && first < long64Limit &&
      step >= -long64Limit && step < long64Limit && std::trunc(step) == step) {
    fillIntegerRange(result, first, step);
    return;
  }
  using Int = typename Array::Ty;
  const DDouble last = indexValue(first, step, result.N_Elements() - 1);
  using Word = real2int_detail::SignedWord<Int>;
  constexpr DDouble limit = -static_cast<DDouble>(std::numeric_limits<Word>::min());
  if (first >= -limit && first < limit && last >= -limit && last < limit) {
    fillIndexArray<DDouble>(result, [=](auto i) { return static_cast<Word>(indexValue(first, step, i)); });
    return;
  }
  // ULONG and ULONG64 also accept the upper half of their unsigned word
  // without setting FE_INVALID. BYTE and UINT use FIX's signed 32-bit window.
  if (std::is_unsigned<Int>::value && sizeof(Int) == sizeof(Word) &&
      first >= 0 && first < 2 * limit && last >= 0 && last < 2 * limit) {
#if defined(__aarch64__) || defined(_M_ARM64)
    // AArch64 has a native unsigned floating-point conversion (FCVTZU).
    fillIndexArray<DDouble>(result, [=](auto i) { return static_cast<Int>(indexValue(first, step, i)); });
#else
    // SSE/AVX2 compilers can execute an out-of-range signed conversion before
    // selecting the correct unsigned bits. Keep the actual cast in range.
    constexpr Int highBit = static_cast<Int>(std::numeric_limits<Word>::min());
    if (first >= limit && last >= limit) {
      fillIndexArray<DDouble>(result, [=](auto i) {
        return highBit | static_cast<Word>(indexValue(first, step, i) - limit);
      });
    } else {
      fillIndexArray<DDouble>(result, [=](auto i) {
        const DDouble value = indexValue(first, step, i);
        const bool high = value >= limit;
        const Word low = static_cast<Word>(value - (high ? limit : 0));
        return static_cast<Int>(low) | (high ? highBit : 0);
      });
    }
#endif
    return;
  }
  bool invalid = false;
  real2int_detail::convertChecked<Int>(first, invalid);
  real2int_detail::convertChecked<Int>(last, invalid);
  fillIndexArray<DDouble>(result, [=](auto i) {
    bool ignored = false;
    return real2int_detail::convertChecked<Int>(indexValue(first, step, i), ignored);
  });
  if (invalid) std::feraiseexcept(FE_INVALID);
}

template<typename Array>
std::enable_if_t<!Array::IS_INTEGER>
fillScaled(Array& result, DDouble first, DDouble step) {
  using Ty = typename Array::Ty;
  using Real = std::conditional_t<std::is_same<Ty, DFloat>::value || std::is_same<Ty, DComplex>::value,
                                  DFloat, DDouble>;
  const Real off = rounded(static_cast<Real>(first)), inc = rounded(static_cast<Real>(step));
  fillIndexArray<Real>(result, [=](auto i) { return indexValue(off, inc, i); });
}
} // namespace

template<typename Array>
void fillScaledIndices(Array& result, DDouble first, DDouble step) {
  fillScaled(result, first, step);
}

template void fillScaledIndices(DByteGDL&, DDouble, DDouble);
template void fillScaledIndices(DIntGDL&, DDouble, DDouble);
template void fillScaledIndices(DUIntGDL&, DDouble, DDouble);
template void fillScaledIndices(DLongGDL&, DDouble, DDouble);
template void fillScaledIndices(DULongGDL&, DDouble, DDouble);
template void fillScaledIndices(DLong64GDL&, DDouble, DDouble);
template void fillScaledIndices(DULong64GDL&, DDouble, DDouble);
template void fillScaledIndices(DFloatGDL&, DDouble, DDouble);
template void fillScaledIndices(DDoubleGDL&, DDouble, DDouble);
template void fillScaledIndices(DComplexGDL&, DDouble, DDouble);
template void fillScaledIndices(DComplexDblGDL&, DDouble, DDouble);

template<typename Array>
void fillIntegerRange(Array& result, DDouble first, DDouble step) {
  // Convert START once through signed LONG64 to match the IDL range tests.
  const bool invalidStart = !(first >= -long64Limit && first < long64Limit);
  const DLong64 offset = invalidStart ? std::numeric_limits<DLong64>::min() : static_cast<DLong64>(first);
  const auto start = static_cast<DULong64>(offset);
  if (invalidStart || step >= long64Limit) std::feraiseexcept(FE_INVALID);

  if (step < long64Limit) {
    const auto stride = static_cast<DULong64>(static_cast<DLong64>(step));
    fillIndexArray<DULong64>(result, [=](auto i) { return start + i * stride; });
    return;
  }

  // Only a ULONG64 operand can give a positive stride of 2^63 or more.
  // At most four values fit between LONG64_MIN and the rounded ULONG64_MAX.
  // To match the IDL samples, round subsequent points in DOUBLE and map 2^64 to zero.
  result[0] = start;
  for (SizeT i = 1; i < result.N_Elements(); ++i) {
    const DDouble point = indexValue(first, step, i);  // nonnegative for i >= 1
    result[i] = static_cast<DULong64>(point >= 2 * long64Limit ? point - 2 * long64Limit : point);
  }
}

template void fillIntegerRange(DByteGDL&, DDouble, DDouble);
template void fillIntegerRange(DIntGDL&, DDouble, DDouble);
template void fillIntegerRange(DUIntGDL&, DDouble, DDouble);
template void fillIntegerRange(DLongGDL&, DDouble, DDouble);
template void fillIntegerRange(DULongGDL&, DDouble, DDouble);
template void fillIntegerRange(DLong64GDL&, DDouble, DDouble);
template void fillIntegerRange(DULong64GDL&, DDouble, DDouble);

// The IDL range counts we tested match trunc((last - first) / step + allowance) + 1
// when each operation is rounded to the range's type. With FLOAT rounding,
// [0.:10.:0.1] has 101 elements. Truncation also gives [0.] for [0.:10.:-20.].
template<typename Real>
SizeT rangeSize(Real first, Real last, Real step, SizeT limit, Real allowance) {
  if (step == 0) throw GDLException("Array creation stride must not be 0.");
  if (!std::isfinite(first) || !std::isfinite(last) || std::isnan(step))
    throw GDLException("Number of elements must be greater than 0.");
  if (first == last || std::isinf(step)) return 1;
  // Check before subtracting: an unneeded overflow would be visible to CHECK_MATH.
  const auto magnitudes = std::minmax({std::abs(first), std::abs(last)});
  const Real maximum = std::numeric_limits<Real>::max();
  const Real headroom = rounded(maximum - magnitudes.first);
  // If the smaller magnitude cannot move maximum by one rounding step,
  // direct subtraction is safe. Halving a subnormal here can raise underflow.
  const bool wide = std::signbit(first) != std::signbit(last)
                 && headroom < maximum && magnitudes.second >= headroom;
  if (wide && std::abs(step) < 1) {
    if ((last < first) != (step < 0)) throw GDLException("Number of elements must be greater than 0.");
    throw GDLException("Too many elements in index range.");
  }
  const Real span = wide ? rounded(last / 2 - first / 2) : rounded(last - first);
  const Real steps = rounded(span / (wide ? step / 2 : step));
  const Real finalIndex = rounded(steps + allowance);
  if (std::isnan(finalIndex) || finalIndex <= -1)
    throw GDLException("Number of elements must be greater than 0.");
  // Add one in integer space: FLOAT cannot distinguish 2^24 from 2^24 + 1.
  if (finalIndex >= static_cast<Real>(limit)) throw GDLException("Too many elements in index range.");
  return static_cast<SizeT>(finalIndex) + 1;  // (-1, 0) truncates to 0
}

template SizeT rangeSize(DFloat, DFloat, DFloat, SizeT, DFloat);
template SizeT rangeSize(DDouble, DDouble, DDouble, SizeT, DDouble);

// Form each SINDGEN coordinate in DOUBLE even for a whole stride. For START=-0.5
// and INCREMENT=1, the second string in the IDL reference output represents zero.
template<typename Array, typename ValueAt>
static std::unique_ptr<BaseGDL> formatIndices(const dimension& dim, ValueAt valueAt) {
  Array indices(dim, BaseGDL::NOZERO);
  fillIndexArray<DDouble>(indices, valueAt);
  return std::unique_ptr<BaseGDL>(indices.Convert2(GDL_STRING, BaseGDL::COPY));
}

std::unique_ptr<BaseGDL> stringIndices(const dimension& dim, DDouble first, DDouble step) {
  const SizeT count = dim.NDimElementsConst();
  const auto pointAt = [=](auto i) { return indexValue(first, step, i); };
  // The field widths and CHECK_MATH flags observed in IDL match the DOUBLE
  // bound |START| + count * |INCREMENT|, even when START and INCREMENT have
  // opposite signs. Overflow in this calculation is visible to CHECK_MATH.
  const DDouble bound = indexValue(std::abs(first), std::abs(step), count);
  constexpr DDouble limit = -static_cast<DDouble>(std::numeric_limits<DLong>::min());
  if (bound < limit)
    return formatIndices<DLongGDL>(dim, [=](auto i) { return static_cast<DLong>(pointAt(i)); });
  // The bound can raise INVALID even when every printed value fits in LONG64.
  if (!(bound < long64Limit)) std::feraiseexcept(FE_INVALID);
  const auto fits = [](DDouble value) { return value >= -long64Limit && value < long64Limit; };
  return formatIndices<DLong64GDL>(dim, [=](auto i) {
    const DDouble value = pointAt(i);
    return fits(value) ? static_cast<DLong64>(value) : std::numeric_limits<DLong64>::min();
  });
}

} // namespace gdl
