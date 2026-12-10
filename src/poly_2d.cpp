/***************************************************************************
                          poly_2d.cpp  -  2D polynomial interpolation
                             -------------------
    begin                : March 03 2004
    copyright            : (C) 2002 by Joel Gales 2024 by Gilles Duvert
    email                : jomoga@users.sourceforge.net
    Original resampling code inspired by N. Devillard's ESO ECLIPSE library.
 ***************************************************************************/

/***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include "poly_2d.hpp"
#include "includefirst.hpp"
#include "real2int.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <limits>
#include <memory>
#include <type_traits>
#include <vector>

namespace lib {
namespace {

// Every call made for a pixel must be inlined into its row loop: a call
// passes AxisSample or CubicSample through memory and makes a pixel several
// times slower. Past their size limits both compilers stop inlining. GCC's
// flatten inlines everything a row loop calls. Clang's flatten covers only
// direct calls and makes things worse, so the sample functions are also
// marked always_inline.
#if defined(__GNUC__) && !defined(__clang__)
#define POLY2D_FLATTEN __attribute__((flatten))
#else
#define POLY2D_FLATTEN
#endif
#if defined(__GNUC__)
#define POLY2D_ALWAYS_INLINE __attribute__((always_inline))
#else
#define POLY2D_ALWAYS_INLINE
#endif

struct Point {
  DFloat x, y;
};

Point operator*(Point point, DFloat scale) { return {point.x * scale, point.y * scale}; }
Point operator+(Point a, Point b) { return {a.x + b.x, a.y + b.y}; }

template<typename Coefficient>
auto horner(DFloat coordinate, SizeT terms, Coefficient coefficient) {
  auto value = coefficient(--terms);
  while (terms > 0) {
    // Round the product before adding. A fused result can cross a pixel boundary.
    const auto product = value * coordinate;
    value = product + coefficient(--terms);
  }
  return value;
}

// At a fixed output y, P[yPower, xPower] and Q[yPower, xPower] reduce
// to a pair of univariate polynomials in x.
struct PolynomialMap {
  const DFloatGDL& p;
  const DFloatGDL& q;
  const SizeT side;
  const DFloat center;
  std::vector<SizeT> yTerms;
  bool identity;
  bool separable = true;

  PolynomialMap(const DFloatGDL& p, const DFloatGDL& q, SizeT side, DFloat center)
      : p(p), q(q), side(side), center(center), yTerms(side, 1), identity(center == 0) {
    SizeT xTerms = 1;
    for (SizeT x = 0; x < side; ++x) {
      for (SizeT y = 0; y < side; ++y) {
        const SizeT k = x * side + y;
        if (p[k] != (x == 1 && y == 0) || q[k] != (x == 0 && y == 1)) identity = false;
        if ((y && p[k] != 0) || (x && q[k] != 0)) separable = false;
        if (p[k] == 0 && q[k] == 0) continue;
        yTerms[x] = y + 1;
        xTerms = x + 1;
      }
    }
    yTerms.resize(xTerms);
  }

  void evaluateRow(SizeT row, Point* coefficients) const {
    const DFloat at = static_cast<DFloat>(row) + center;
    for (SizeT x = 0; x < yTerms.size(); ++x) {
      const SizeT start = x * side;
      coefficients[x] = horner(at, yTerms[x], [&](SizeT k) {
        return Point{p[start + k], q[start + k]};
      });
    }
  }
};

template<typename T, typename V>
std::enable_if_t<std::is_integral<T>::value, T> pixelValue(V value, bool saturate = false) {
  if (saturate) {
    if (value >= static_cast<V>(std::numeric_limits<T>::max())) return std::numeric_limits<T>::max();
    if (value <= static_cast<V>(std::numeric_limits<T>::lowest())) return std::numeric_limits<T>::lowest();
  }
  return Real2Int<T>(value);
}

template<typename T, typename V>
std::enable_if_t<!std::is_integral<T>::value, T> pixelValue(V value, bool = false) {
  return static_cast<T>(value);
}

// Promote before subtracting unsigned samples or multiplying integer pixels by weights.
template<typename T>
auto sampleValue(T value) {
  using Real = std::conditional_t<std::is_integral<T>::value && sizeof(T) == 8, long double, double>;
  return static_cast<Real>(value);
}
template<typename T> DComplexDbl sampleValue(std::complex<T> value) { return DComplexDbl(value); }

template<typename W>
struct AxisSample {
  SizeT index;
  W fraction;
  bool inside;
};

template<typename W = DFloat>
AxisSample<W> locate(DFloat coordinate, SizeT length, bool interior) {
  if (interior || (coordinate >= 0 && coordinate < static_cast<double>(length))) {
    const auto index = static_cast<OMPInt>(coordinate);
    return {static_cast<SizeT>(index), coordinate - static_cast<DFloat>(index), true};
  }
  return {coordinate > 0 ? length - 1 : 0, 0, false};
}

template<typename W = DFloat>
AxisSample<W> linearAxis(DFloat coordinate, SizeT length, bool interior) {
  auto axis = locate<W>(coordinate, length, interior);
  if (!interior && axis.index == length - 1) axis.fraction = 0;
  return axis;
}

// FLOAT images interpolate in single precision. Other types use double
// weights and the promoted sample values.
template<typename T>
using Weight = std::conditional_t<std::is_same<T, DFloat>::value, DFloat, double>;
template<typename T>
using SampleValue = std::conditional_t<std::is_same<T, DFloat>::value, DFloat, decltype(sampleValue(T{}))>;

// Separable four-tap cubic convolution kernel. These are the weights at
// distances 1+t, t, 1-t and 2-t from the source position.
template<typename W>
std::array<W, 4> cubicWeights(W t, W a) {
  const W u = 1 - t;
  return {{a * t * u * u, 1 + t * t * ((a + 2) * t - (a + 3)),
           1 + u * u * ((a + 2) * u - (a + 3)), a * u * t * t}};
}

std::array<SizeT, 4> cubicIndices(SizeT i, SizeT last) {
  return {{i ? i - 1 : 0, i, std::min(i + 1, last), std::min(i + 2, last)}};
}

template<typename T, typename W>
T bilinearSample(const T* data, SizeT width, AxisSample<W> x, AxisSample<W> y, bool interior) {
  const T* top = data + y.index * width;
  if (x.fraction == 0 && y.fraction == 0) return top[x.index];
  const SizeT right = interior ? x.index + 1 : std::min(x.index + 1, width - 1);
  using Value = SampleValue<T>;
  const Weight<T> dx = x.fraction, dy = y.fraction;
  const auto interpolate = [&](const T* row) {
    return (1 - dx) * static_cast<Value>(row[x.index]) + dx * static_cast<Value>(row[right]);
  };
  const auto first = interpolate(top);
  // Bilinear weights are convex. On platforms where long double is double,
  // rounding the largest 64-bit integer can otherwise wrap the result to zero.
  constexpr bool wideInteger = std::is_integral<T>::value && sizeof(T) == 8;
  if (y.fraction == 0) return pixelValue<T>(first, wideInteger);
  return pixelValue<T>((1 - dy) * first + dy * interpolate(top + width), wideInteger);
}

template<typename W>
struct CubicSample : AxisSample<DFloat> {
  std::array<SizeT, 4> indices;
  std::array<W, 4> weights;

  CubicSample(DFloat coordinate, SizeT length, W parameter, bool interior)
      : AxisSample<DFloat>(locate(coordinate, length, interior)),
        indices(interior ? std::array<SizeT, 4>{{index - 1, index, index + 1, index + 2}}
                         : cubicIndices(index, length - 1)),
        weights(cubicWeights<W>(fraction, parameter)) {}
};

template<typename T>
POLY2D_ALWAYS_INLINE inline T cubicSample(const T* data, SizeT width, const CubicSample<Weight<T>>& x, const CubicSample<Weight<T>>& y) {
  if (x.fraction == 0 && y.fraction == 0) return data[y.index * width + x.index];
  using Value = SampleValue<T>;
  // Accumulate integer samples relative to an actual pixel. Otherwise a
  // rounded sum just below a constant integer truncates to the preceding one.
  constexpr bool integral = std::is_integral<T>::value;
  const T reference = integral ? data[y.index * width + x.index] : T{};
  Value value{};
  for (size_t j = 0; j < y.indices.size(); ++j) {
    const T* row = data + width * y.indices[j];
    const auto& col = x.indices;
    const auto& w = x.weights;
    const auto tap = [&](SizeT i) {
      const Value v = static_cast<Value>(row[i]);
      return integral ? v - static_cast<Value>(reference) : v;
    };
    value += y.weights[j] * (w[0] * tap(col[0]) + w[1] * tap(col[1]) + w[2] * tap(col[2]) + w[3] * tap(col[3]));
  }
  if (integral) {
    // Preserve the original bits even when long double cannot hold ULONG64_MAX.
    if (value == Value{}) return reference;
    value += static_cast<Value>(reference);
  }
  return pixelValue<T>(value, std::is_same<T, DByte>::value);
}

struct Warp {
  const PolynomialMap& map;
  SizeT nCols, nRows;
  int threads;
  bool doMissing;
  DFloat missing;
  DLong mode;
  DFloat cubic;

  template<typename Row>
  void forRows(const Row& writeRow) const {
    if (threads == 1) {
      for (SizeT y = 0; y < nRows; ++y) writeRow(y);
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(threads)
      for (OMPInt y = 0; y < static_cast<OMPInt>(nRows); ++y) writeRow(y);
    }
  }

  template<typename T, typename Prepare, typename Sample>
  void fill(T* output, SizeT width, SizeT height, const Prepare& prepare, const Sample& sample) const {
    const SizeT xTerms = map.yTerms.size();
    if (map.separable && nRows > 1) {
      // P(x) and Q(y) let every row reuse the same x indices and weights.
      using Column = decltype(prepare(DFloat{}, width, false));
      // Bound column storage for wide strips while reusing each block on every row.
      constexpr SizeT maxColumns = (256 * 1024) / sizeof(Column);
      std::vector<Column> columns;
      columns.reserve(std::min(nCols, maxColumns));
      for (SizeT start = 0; start < nCols; start += maxColumns) {
        const SizeT count = std::min(nCols - start, maxColumns);
        columns.clear();
        for (SizeT x = start; x < start + count; ++x) {
          const auto at = horner(static_cast<DFloat>(x) + map.center, xTerms,
                                 [&](SizeT k) { return map.p[k * map.side]; });
          columns.push_back(prepare(at, width, false));
        }
        forRows([&](SizeT y) POLY2D_FLATTEN {
          const auto at = horner(static_cast<DFloat>(y) + map.center, map.yTerms[0],
                                 [&](SizeT k) { return map.q[k]; });
          const auto sourceY = prepare(at, height, false);
          T* dest = output + y * nCols + start;
          for (SizeT x = 0; x < count; ++x) dest[x] = sample(columns[x], sourceY, false);
        });
      }
      return;
    }

    std::vector<Point> scratch(threads * xTerms);
    const DFloat center = map.center;
    forRows([&](SizeT y) POLY2D_FLATTEN {
      Point* row = scratch.data() + (threads == 1 ? 0 : currentThreadNumber()) * xTerms;
      map.evaluateRow(y, row);
      T* dest = output + y * nCols;
      // Read the coefficients from locals: a store to dest may alias the
      // scratch row and would force a reload on every pixel. A signed
      // column index converts to DFloat in one instruction.
      const auto draw = [&](SizeT terms, auto interior, const auto& coefficient) {
        for (OMPInt x = 0; x < static_cast<OMPInt>(nCols); ++x) {
          const auto at = horner(static_cast<DFloat>(x) + center, terms, coefficient);
          dest[x] = sample(prepare(at.x, width, interior), prepare(at.y, height, interior), interior);
        }
      };
      // Let the compiler unroll the common linear and cubic polynomials.
      if (xTerms == 2) {
        const Point c0 = row[0], c1 = row[1];
        const auto linearRow = [c0, c1](SizeT k) { return k ? c1 : c0; };
        // A linear scanline stays between its endpoints in both coordinates.
        // If the widest (cubic) stencil fits there, all taps on the row fit.
        const auto fits = [&](DFloat x) {
          const DFloat column = x + center;
          const auto fitsAxis = [&](DFloat base, DFloat slope, SizeT length) {
            const double term = static_cast<double>(slope) * column;
            const double value = base + term;
            // Leave room for rounding with either fused or separate multiply/add.
            const double error = 4 * std::numeric_limits<DFloat>::epsilon() * (std::abs(base) + std::abs(term) + 1);
            return value >= 1 + error && value < static_cast<double>(length) - 2 - error;
          };
          return fitsAxis(c0.x, c1.x, width) && fitsAxis(c0.y, c1.y, height);
        };
        if (mode != 0 && fits(0) && fits(nCols - 1)) draw(2, std::true_type{}, linearRow);
        else draw(2, std::false_type{}, linearRow);
      } else if (xTerms == 4) {
        const std::array<Point, 4> cubicRow{{row[0], row[1], row[2], row[3]}};
        draw(4, std::false_type{}, [&cubicRow](SizeT k) { return cubicRow[k]; });
      } else {
        draw(xTerms, std::false_type{}, [row](SizeT k) { return row[k]; });
      }
    });
  }

  template<typename Image>
  BaseGDL* apply(Image* image) const {
    using T = typename Image::Ty;
    const auto* data = static_cast<const T*>(image->DataAddr());
    const SizeT width = image->Dim(0), height = image->Dim(1);
    auto result = std::make_unique<Image>(dimension(nCols, nRows), BaseGDL::NOZERO);
    auto* output = static_cast<T*>(result->DataAddr());
    if (map.identity && nCols <= width && nRows <= height) {
      forRows([&](SizeT y) { std::copy_n(data + y * width, nCols, output + y * nCols); });
      return result.release();
    }

    const T missingPixel = doMissing ? pixelValue<T>(missing) : T{};
    if (map.identity) {
      const SizeT overlap = std::min(width, nCols);
      forRows([&](SizeT y) {
        T* dest = output + y * nCols;
        if (doMissing && y >= height) {
          std::fill_n(dest, nCols, missingPixel);
        } else {
          const T* row = data + std::min(y, height - 1) * width;
          std::copy_n(row, overlap, dest);
          std::fill(dest + overlap, dest + nCols, doMissing ? missingPixel : row[overlap - 1]);
        }
      });
      return result.release();
    }
    const auto nearest = [&](const auto& x, const auto& y, bool) {
      return data[y.index * width + x.index];
    };
    const auto render = [&](const auto& prepare, const auto& sample) {
      fill(output, width, height, prepare, [&](const auto& x, const auto& y, bool interior) POLY2D_ALWAYS_INLINE {
        // IDL takes one whole edge pixel if either coordinate is outside.
        if (!interior && (!x.inside || !y.inside)) return doMissing ? missingPixel : nearest(x, y, false);
        return sample(x, y, interior);
      });
    };
    const auto bilinear = [&](const auto& x, const auto& y, bool interior) {
      return bilinearSample(data, width, x, y, interior);
    };
    // Pass lambdas, not functions: a function becomes a pointer that the
    // compilers call indirectly for every pixel instead of inlining it.
    const auto linear = [](DFloat at, SizeT length, bool interior) {
      return linearAxis(at, length, interior);
    };
    if (mode == 1) {
      render(linear, bilinear);
    } else if (mode == 2 && cubic == 0) {
      // With a=0 the two outer cubic weights vanish. The inner weights
      // interpolate the central pair at t^2 * (3 - 2t).
      const auto prepare = [](DFloat at, SizeT length, bool interior) {
        auto axis = linearAxis<Weight<T>>(at, length, interior);
        const auto t = axis.fraction;
        axis.fraction = t * t * (3 - 2 * t);
        return axis;
      };
      render(prepare, bilinear);
    } else if (mode == 2) {
      const auto prepare = [&](DFloat at, SizeT length, bool interior) {
        return CubicSample<Weight<T>>(at, length, cubic, interior);
      };
      render(prepare, [&](const CubicSample<Weight<T>>& x, const CubicSample<Weight<T>>& y, bool) POLY2D_ALWAYS_INLINE {
        return cubicSample(data, width, x, y);
      });
    } else if (doMissing) {
      render([](DFloat at, SizeT length, bool interior) { return locate(at, length, interior); }, nearest);
    } else {
      const auto nearestIndex = [](DFloat at, SizeT length, bool) {
        const double bounded = std::min(std::max(0.0, static_cast<double>(at)), static_cast<double>(length - 1));
        return static_cast<SizeT>(static_cast<OMPInt>(bounded));
      };
      fill(output, width, height, nearestIndex, [&](SizeT x, SizeT y, bool) { return data[y * width + x]; });
    }
    return result.release();
  }
};

int warpThreads(EnvT* e, SizeT pixels) {
  static const int noThreadIx = e->KeywordIx("TPOOL_NOTHREAD");
  static const int minIx = e->KeywordIx("TPOOL_MIN_ELTS");
  static const int maxIx = e->KeywordIx("TPOOL_MAX_ELTS");
  if (e->KeywordSet(noThreadIx)) return 1;
  if (!e->KeywordPresent(minIx) && !e->KeywordPresent(maxIx)) return parallelize(pixels);
  DLong64 minElts = CpuTPOOL_MIN_ELTS, maxElts = CpuTPOOL_MAX_ELTS;
  if (e->KeywordPresent(minIx)) e->AssureLongScalarKW(minIx, minElts);
  if (e->KeywordPresent(maxIx)) e->AssureLongScalarKW(maxIx, maxElts);
  return static_cast<DLong64>(pixels) >= minElts && (!maxElts || static_cast<DLong64>(pixels) <= maxElts)
      ? CpuTPOOL_NTHREADS : 1;
}
#undef POLY2D_FLATTEN
#undef POLY2D_ALWAYS_INLINE
} // namespace

BaseGDL* poly_2d_fun(EnvT* e) {
  const SizeT nParam = e->NParam(3);
  auto* image = e->GetParDefined(0);
  if (!NumericType(image->Type())) e->Throw("Type of operand not supported.");
  if (image->Rank() != 2) e->Throw("Array must have 2 dimensions: " + e->GetParString(0));

  DLong mode = 0;
  if (nParam >= 4) e->AssureLongScalarPar(3, mode);
  if (mode < 0 || mode > 2) e->Throw("Value of Interpolation type is out of allowed range.");
  if (nParam == 5) e->Throw("Incorrect number of arguments.");
  SizeT nCols = image->Dim(0), nRows = image->Dim(1);
  if (nParam == 6) {
    DLong nx, ny;
    e->AssureLongScalarPar(4, nx);
    e->AssureLongScalarPar(5, ny);
    if (nx < 1 || ny < 1) e->Throw("Array dimensions must be greater than 0.");
    nCols = nx;
    nRows = ny;
  }

  static const int cubicIx = e->KeywordIx("CUBIC");
  static const int missingIx = e->KeywordIx("MISSING");
  static const int centerIx = e->KeywordIx("PIXEL_CENTER");
  constexpr DFloat defaultCubicParameter = 0;
  DFloat cubic = defaultCubicParameter, missing = 0, center = 0;
  if (e->KeywordSet(cubicIx)) {
    e->AssureFloatScalarKWIfPresent(cubicIx, cubic);
    if (cubic > 0) cubic = -1;
    mode = 2;
  }
  e->AssureFloatScalarKWIfPresent(missingIx, missing);
  e->AssureFloatScalarKWIfPresent(centerIx, center);

  const auto& p = *e->GetParAs<DFloatGDL>(1);
  const auto& q = *e->GetParAs<DFloatGDL>(2);
  const SizeT count = p.N_Elements();
  if (count < 4) e->Throw("Value of Polynomial degree is out of allowed range.");
  SizeT side = static_cast<SizeT>(std::sqrt(static_cast<double>(count)));
  if (side > count / side) --side;
  // IDL uses the largest complete square in P and accepts trailing entries.
  if (q.N_Elements() < side * side)
    e->Throw("Coefficient arrays must have (degree+1)^2 elements");

  const auto finite = [](const DFloatGDL& c) {
    for (SizeT i = 0; i < c.N_Elements(); ++i)
      if (!std::isfinite(c[i])) return false;
    return true;
  };
  if (!finite(p) || !finite(q)) e->Throw("Value of Coefficient is out of allowed range.");

  const PolynomialMap map(p, q, side, center);
  const int threads = static_cast<int>(std::min<SizeT>(nRows, warpThreads(e, nCols * nRows)));
  const Warp warp{map, nCols, nRows, threads, e->KeywordPresent(missingIx), missing, mode, cubic};
  switch (image->Type()) {
    case GDL_BYTE:       return warp.apply(static_cast<DByteGDL*>(image));
    case GDL_INT:        return warp.apply(static_cast<DIntGDL*>(image));
    case GDL_UINT:       return warp.apply(static_cast<DUIntGDL*>(image));
    case GDL_LONG:       return warp.apply(static_cast<DLongGDL*>(image));
    case GDL_ULONG:      return warp.apply(static_cast<DULongGDL*>(image));
    case GDL_LONG64:     return warp.apply(static_cast<DLong64GDL*>(image));
    case GDL_ULONG64:    return warp.apply(static_cast<DULong64GDL*>(image));
    case GDL_FLOAT:      return warp.apply(static_cast<DFloatGDL*>(image));
    case GDL_DOUBLE:     return warp.apply(static_cast<DDoubleGDL*>(image));
    case GDL_COMPLEX:    return warp.apply(static_cast<DComplexGDL*>(image));
    case GDL_COMPLEXDBL: return warp.apply(static_cast<DComplexDblGDL*>(image));
    default: e->Throw("Type of operand not supported.");
  }
  return nullptr;
}
} // namespace lib
