#ifndef GDL_INDGEN_HPP_
#define GDL_INDGEN_HPP_

#include <limits>
#include <memory>
#include <type_traits>
#include "datatypes.hpp"

namespace gdl {

// valueAt computes each element from the index and its captured operands.
template<typename T, typename Index, typename ValueAt>
void fillIndexArray(T* __restrict dst, Index size, int threads, ValueAt valueAt)
{
  if (threads == 1 || size < 3) {
    // GCC can keep this copy's operands in registers across stores to dst.
    const auto serialValueAt = valueAt;
    for (Index i = 0; i < size; ++i) dst[i] = serialValueAt(i);
  } else {
    // CHECK_MATH reads the caller's exception flags. On a linear grid,
    // overflowing products or sums reach an endpoint.
    dst[0] = valueAt(0);
    dst[size - 1] = valueAt(size - 1);
    TRACEOMP(__FILE__, __LINE__)
    // Each worker writes a disjoint slice. Local copies let the compiler keep
    // the destination and the captured START and INCREMENT in registers.
#pragma omp parallel for num_threads(threads) firstprivate(dst, valueAt)
    for (Index i = 1; i < size - 1; ++i) dst[i] = valueAt(i);
  }
}

template<typename Arithmetic, typename Array, typename ValueAt>
void fillIndexArray(Array& result, ValueAt valueAt)
{
  const SizeT size = result.N_Elements();
  if (size == 0) return;
  auto* const dst = &result[0];
  const int threads = parallelize(size, TP_ARRAY_INITIALISATION);
  // Packed FLOAT conversion benefits from a signed 32-bit counter. SSE2/AVX2
  // also have a packed int32-to-DOUBLE conversion, but none from 64-bit indices.
#if defined(__SSE2__) || defined(_M_X64)
  constexpr bool narrow = !std::is_integral<Arithmetic>::value;
#else
  bool narrow = std::is_same<Arithmetic, DFloat>::value || std::is_same<Arithmetic, DComplex>::value;
#if defined(__clang__) && defined(__aarch64__)
  // For DOUBLE-to-64-bit integer fills, Clang benefits from a narrower
  // counter in the OpenMP loop and a pointer-sized counter in the serial loop.
  using Ty = typename Array::Ty;
  if (std::is_same<Arithmetic, DDouble>::value &&
      (std::is_same<Ty, DLong64>::value || std::is_same<Ty, DULong64>::value))
    narrow = threads > 1;
#endif
#endif
  if (narrow && size <= static_cast<SizeT>(std::numeric_limits<DLong>::max()))
    fillIndexArray(dst, static_cast<DLong>(size), threads, valueAt);
  else
    fillIndexArray(dst, size, threads, valueAt);
}

template<typename Array>
void fillScaledIndices(Array& result, DDouble first, DDouble step);

// Integer progression from DOUBLE operands for named functions and inline ranges.
template<typename Array>
void fillIntegerRange(Array& result, DDouble first, DDouble step);

// Real is DFloat for FLOAT and COMPLEX ranges.
template<typename Real>
SizeT rangeSize(Real first, Real last, Real step, SizeT limit, Real allowance);
std::unique_ptr<BaseGDL> stringIndices(const dimension& dim, DDouble first, DDouble step);

} // namespace gdl
#endif
