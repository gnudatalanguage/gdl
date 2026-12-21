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

// Preserve DOUBLE coefficients and evaluate FLOAT maps without rounding
// each product and sum back to single precision.
struct Point {
  DDouble x, y;
};

Point operator*(Point point, DDouble scale) { return {point.x * scale, point.y * scale}; }
Point operator+(Point a, Point b) { return {a.x + b.x, a.y + b.y}; }

template<typename Coefficient>
auto horner(DDouble coordinate, SizeT terms, Coefficient coefficient) {
  auto value = coefficient(--terms);
  while (terms > 0) {
    // Keep the product separately rounded. With P(x) = 1 - 0.1*x
    // in DOUBLE, (-0.1)*10 rounds to -1, so P(10) is exactly on the left
    // edge. Replacing these operations with std::fma gives -2^-54 and
    // selects MISSING instead.
    // src/CMakeLists.txt also disables implicit contraction on FMA targets.
    // See the MISSING boundary case in testsuite/test_poly2d_polynomial.pro.
    const auto product = value * coordinate;
    value = product + coefficient(--terms);
  }
  return value;
}

// At a fixed output y, P[yPower, xPower] and Q[yPower, xPower] reduce
// to a pair of univariate polynomials in x.
struct PolynomialMap {
  const DDoubleGDL& p;
  const DDoubleGDL& q;
  const SizeT side;
  const DDouble center;
  std::vector<SizeT> yTerms;
  bool identity;
  bool separable = true;

  PolynomialMap(const DDoubleGDL& p, const DDoubleGDL& q, SizeT side, DDouble center)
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
    const DDouble at = static_cast<DDouble>(row) + center;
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

// Integer pixels are interpolated relative to a source pixel. Other types
// are interpolated directly, promoting complex samples to double precision.
template<typename T, bool wide = std::is_integral<T>::value && sizeof(T) == 8>
struct PixelAnchor {
  using Value = std::conditional_t<std::is_same<T, DFloat>::value, DFloat,
                std::conditional_t<std::is_arithmetic<T>::value, DDouble, DComplexDbl>>;
  T base;

  Value relative(T pixel) const {
    return std::is_integral<T>::value ? static_cast<Value>(pixel) - static_cast<Value>(base)
                                      : static_cast<Value>(pixel);
  }

  T restore(Value delta) const {
    if (std::is_integral<T>::value) delta += static_cast<Value>(base);
    return pixelValue<T>(delta, std::is_same<T, DByte>::value);
  }
};

// Even the difference of two 64-bit pixels can exceed the precision of
// DOUBLE. Interpolate the high and low words separately. Each is exact on
// input, including for a pair of pixels at opposite ends of the range.
struct WideDelta {
  DDouble high, low;
};

WideDelta operator+(WideDelta a, WideDelta b) { return {a.high + b.high, a.low + b.low}; }
WideDelta operator-(WideDelta a, WideDelta b) { return {a.high - b.high, a.low - b.low}; }
WideDelta operator*(DDouble w, WideDelta a) { return {w * a.high, w * a.low}; }

template<typename T>
struct PixelAnchor<T, true> {
  using Value = WideDelta;
  T base;
  static constexpr T word = T{1} << 32;

  WideDelta relative(T pixel) const {
    const auto a = static_cast<DULong64>(pixel), b = static_cast<DULong64>(base);
    const auto distance = pixel < base ? b - a : a - b;
    const DDouble high = static_cast<DDouble>(distance >> 32);
    const DDouble low = static_cast<DDouble>(distance & (word - 1));
    return pixel < base ? WideDelta{-high, -low} : WideDelta{high, low};
  }

  T restore(WideDelta delta) const {
    // Split the interpolated offset before adding the integer origin so
    // that a fractional change is not lost near a large integer.
    const DDouble high = std::trunc(delta.high);
    const DDouble low = (delta.high - high) * word + delta.low;
    const DDouble whole = std::floor(low);
    const DDouble bottom = static_cast<DDouble>(base % word) + whole;
    const DDouble carry = std::floor(bottom / word);
    DDouble upper = static_cast<DDouble>(base / word) + high + carry;
    DDouble lower = bottom - carry * word;

    // Floor rounds negative fractions down. FIX truncates toward zero.
    if (upper < 0 && low != whole) {
      ++lower;
      if (lower == word) {
        lower = 0;
        ++upper;
      }
    }
    // Genuine cubic overshoot follows FIX, including its invalid flag.
    if (!(upper >= std::numeric_limits<T>::min() / word &&
          upper <= std::numeric_limits<T>::max() / word))
      return Real2Int<T>(upper * word + lower);
    return static_cast<T>(upper) * word + static_cast<T>(lower);
  }
};

constexpr SizeT maxExact = SizeT{1} << std::numeric_limits<DFloat>::digits;

struct AxisSample {
  SizeT index;
  DDouble fraction;
  bool inside;

  // An out-of-bounds coordinate makes both axes use nearest sampling.
  // The other axis must use the same final FLOAT rounding as mode 0.
  SizeT edgeIndex(SizeT length) const {
    if (!inside || length > maxExact) return index;
    const auto at = static_cast<DFloat>(static_cast<DDouble>(index) + fraction);
    return std::min(static_cast<SizeT>(at), length - 1);
  }
};

AxisSample locate(DDouble coordinate, SizeT length, bool interior) {
  if (interior || (coordinate >= 0 && coordinate < static_cast<double>(length))) {
    const auto index = static_cast<OMPInt>(coordinate);
    return {static_cast<SizeT>(index), coordinate - static_cast<DDouble>(index), true};
  }
  return {coordinate > 0 ? length - 1 : 0, 0, false};
}

// FLOAT images interpolate in single precision. Other types use double
// weights and the promoted sample values.
template<typename T>
using Weight = std::conditional_t<std::is_same<T, DFloat>::value, DFloat, double>;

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

template<typename W>
struct LinearSample {
  SizeT index;
  bool inside;
  DFloat nearest;
  W left, right;

  SizeT edgeIndex(SizeT length) const {
    if (!inside || length > maxExact) return index;
    return std::min(static_cast<SizeT>(nearest), length - 1);
  }
};

template<typename W, bool defaultCubic>
LinearSample<W> linearAxis(DDouble coordinate, SizeT length, bool interior) {
  const auto axis = locate(coordinate, length, interior);
  const DDouble fraction = (!interior && axis.index == length - 1) ? 0 : axis.fraction;
  const W t = static_cast<W>(fraction);
  const W u = static_cast<W>(1 - fraction);
  // Evaluate both weights directly. Near the next pixel, subtracting
  // the right weight from one can erase the left pixel's contribution.
  const W left = defaultCubic ? u * u * (3 - 2 * u) : u;
  const W right = defaultCubic ? t * t * (3 - 2 * t) : t;
  // Keep the nearest coordinate in the padding of the column table.
  const DFloat nearest = axis.inside ? static_cast<DFloat>(coordinate) : 0;
  return {axis.index, axis.inside, nearest, left, right};
}

// A convex blend of pixels with a common high word stays in that word.
// Their differences fit exactly in DOUBLE. Truncate the offset in the
// direction that brings the full result toward zero.
template<typename T>
struct NearbyPixels {
  T base;

  DDouble relative(T pixel) const {
    const DLong64 low = static_cast<DULong>(pixel);
    return static_cast<DDouble>(low - static_cast<DULong>(base));
  }
  T restore(DDouble delta) const {
    return base + static_cast<DLong64>(base < 0 ? std::ceil(delta) : std::floor(delta));
  }
};

template<typename T, typename Evaluate>
T blendRows(const PixelAnchor<T, false>&, const T*, const T*, SizeT, SizeT, const Evaluate& evaluate) {
  // Bilinear and default cubic use convex blends. Integers up to 32 bits
  // fit exactly in DOUBLE and the result stays in range, so cast directly.
  // The four-tap cubic still needs BYTE saturation for overshoot.
  struct DirectPixels {
    using Value = typename PixelAnchor<T>::Value;
    Value relative(T pixel) const { return static_cast<Value>(pixel); }
    T restore(Value value) const { return static_cast<T>(value); }
  };
  return evaluate(DirectPixels{});
}

template<typename T, typename Evaluate>
T blendRows(const PixelAnchor<T, true>& anchor, const T* top, const T* bottom,
            SizeT left, SizeT right, const Evaluate& evaluate) {
  const auto changed = (top[left] ^ top[right]) | (top[left] ^ bottom[left]) | (top[left] ^ bottom[right]);
  if ((static_cast<DULong64>(changed) >> 32) == 0) return evaluate(NearbyPixels<T>{anchor.base});
  return evaluate(anchor);
}

template<typename T, typename W>
T bilinearSample(const T* data, SizeT width, const LinearSample<W>& x, const LinearSample<W>& y, bool interior) {
  const T* top = data + y.index * width;
  if (x.right == 0 && y.right == 0) return top[x.index];
  const SizeT right = interior ? x.index + 1 : std::min(x.index + 1, width - 1);
  const auto blend = [](auto a, auto b, const LinearSample<W>& axis) {
    // Anchor integer interpolation at the nearer sample. A rounded
    // weighted sum can truncate just below a constant integer.
    if (std::is_integral<T>::value)
      return axis.right <= 0.5 ? a + axis.right * (b - a) : b + axis.left * (a - b);
    return axis.left * a + axis.right * b;
  };
  // Only 64-bit integers need a common origin for the two rows.
  constexpr bool wide = std::is_integral<T>::value && sizeof(T) == 8;
  const auto origin = (y.right > 0.5 ? width : 0) + (x.right > 0.5 ? right : x.index);
  const PixelAnchor<T> anchor{wide ? top[origin] : T{}};
  const T* bottom = wide && y.right == 0 ? top : top + width;
  return blendRows(anchor, top, bottom, x.index, right, [&](const auto& pixels) {
    const auto interpolate = [&](const T* row) {
      return blend(pixels.relative(row[x.index]), pixels.relative(row[right]), x);
    };
    const auto first = interpolate(top);
    if (y.right == 0) return pixels.restore(first);
    return pixels.restore(blend(first, interpolate(bottom), y));
  });
}

template<typename W>
struct CubicSample : AxisSample {
  std::array<SizeT, 4> indices;
  std::array<W, 4> weights;

  CubicSample(DDouble coordinate, SizeT length, W parameter, bool interior)
      : AxisSample(locate(coordinate, length, interior)),
        indices(interior ? std::array<SizeT, 4>{{index - 1, index, index + 1, index + 2}}
                         : cubicIndices(index, length - 1)),
        weights(cubicWeights<W>(fraction, parameter)) {}
};

template<typename T>
POLY2D_ALWAYS_INLINE inline T cubicSample(const T* data, SizeT width, const CubicSample<Weight<T>>& x, const CubicSample<Weight<T>>& y) {
  if (x.fraction == 0 && y.fraction == 0) return data[y.index * width + x.index];
  using Value = typename PixelAnchor<T>::Value;
  // Accumulate integer samples relative to an actual pixel. Otherwise a
  // rounded sum just below a constant integer truncates to the preceding one.
  const PixelAnchor<T> anchor{data[y.index * width + x.index]};
  Value value{};
  for (size_t j = 0; j < y.indices.size(); ++j) {
    const T* row = data + width * y.indices[j];
    const auto& col = x.indices;
    const auto& w = x.weights;
    const auto tap = [&](SizeT i) { return anchor.relative(row[i]); };
    const auto line = w[0] * tap(col[0]) + w[1] * tap(col[1]) + w[2] * tap(col[2]) + w[3] * tap(col[3]);
    value = value + y.weights[j] * line;
  }
  return anchor.restore(value);
}

struct Warp {
  const PolynomialMap& map;
  SizeT nCols, nRows;
  int threads;
  bool doMissing;
  DFloat missing;
  DLong mode;
  DFloat cubic;
  bool floatMap;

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
    const bool floatZoom = std::is_integral<T>::value && mode != 0 && floatMap &&
                           xTerms <= 2 && map.yTerms[0] <= 2;
    if (map.separable && (nRows > 1 || floatZoom)) {
      // A FLOAT step of 1/N (e.g. 0.1) can miss a source pixel when
      // multiplied in DOUBLE. Use pos/N along the entire axis. Correcting
      // only multiples of N changes the spacing next to each source pixel.
      const auto zoomFactor = [&](DDouble step, DDouble offset) {
        if (!floatZoom || step == 0 || std::abs(step) >= 1 || offset != std::trunc(offset)) return 0.;
        const DDouble n = std::round(1 / step);
        return static_cast<DFloat>(1 / n) == step ? n : 0.;
      };
      const auto xZoom = zoomFactor(map.p[map.side], map.p[0]);
      const auto yZoom = zoomFactor(map.q[1], map.q[0]);
      const auto prepareAxis = [&](DDouble at, SizeT pos, DDouble zoom, DDouble offset, SizeT length) {
        if (zoom != 0) at = offset + static_cast<DDouble>(pos) / zoom;
        return prepare(at, length, false);
      };
      // P(x) and Q(y) let every row reuse the same x indices and weights.
      using Column = decltype(prepare(DDouble{}, width, false));
      // Bound column storage for wide strips while reusing each block on every row.
      constexpr SizeT maxColumns = (256 * 1024) / sizeof(Column);
      std::vector<Column> columns;
      columns.reserve(std::min(nCols, maxColumns));
      for (SizeT start = 0; start < nCols; start += maxColumns) {
        const SizeT count = std::min(nCols - start, maxColumns);
        columns.clear();
        for (SizeT x = start; x < start + count; ++x) {
          const auto at = horner(static_cast<DDouble>(x) + map.center, xTerms,
                                 [&](SizeT k) { return map.p[k * map.side]; });
          columns.push_back(prepareAxis(at, x, xZoom, map.p[0], width));
        }
        forRows([&](SizeT y) POLY2D_FLATTEN {
          const auto at = horner(static_cast<DDouble>(y) + map.center, map.yTerms[0],
                                 [&](SizeT k) { return map.q[k]; });
          const auto sourceY = prepareAxis(at, y, yZoom, map.q[0], height);
          T* dest = output + y * nCols + start;
          for (SizeT x = 0; x < count; ++x) dest[x] = sample(columns[x], sourceY, false);
        });
      }
      return;
    }

    std::vector<Point> scratch(threads * xTerms);
    const DDouble center = map.center;
    forRows([&](SizeT y) POLY2D_FLATTEN {
      Point* row = scratch.data() + (threads == 1 ? 0 : currentThreadNumber()) * xTerms;
      map.evaluateRow(y, row);
      T* dest = output + y * nCols;
      // Read the coefficients from locals: a store to dest may alias the
      // scratch row and would force a reload on every pixel. A signed
      // column index converts to DDouble in one instruction.
      const auto draw = [&](SizeT terms, auto interior, const auto& coefficient) {
        for (OMPInt x = 0; x < static_cast<OMPInt>(nCols); ++x) {
          const auto at = horner(static_cast<DDouble>(x) + center, terms, coefficient);
          dest[x] = sample(prepare(at.x, width, interior), prepare(at.y, height, interior), interior);
        }
      };
      // Let the compiler unroll the common linear and cubic polynomials.
      if (xTerms == 2) {
        const Point c0 = row[0], c1 = row[1];
        const auto linearRow = [c0, c1](SizeT k) { return k ? c1 : c0; };
        // A linear scanline stays between its endpoints in both coordinates.
        // If the widest (cubic) stencil fits there, all taps on the row fit.
        const auto fits = [&](DDouble x) {
          const DDouble column = x + center;
          const auto fitsAxis = [&](DDouble base, DDouble slope, SizeT length) {
            const double term = slope * column;
            const double value = base + term;
            // Leave room for rounding with either fused or separate multiply/add.
            const double error = 4 * std::numeric_limits<DDouble>::epsilon() * (std::abs(base) + std::abs(term) + 1);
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
        if (!interior && (!x.inside || !y.inside)) {
          if (doMissing) return missingPixel;
          return data[y.edgeIndex(height) * width + x.edgeIndex(width)];
        }
        return sample(x, y, interior);
      });
    };
    const auto bilinear = [&](const auto& x, const auto& y, bool interior) {
      return bilinearSample(data, width, x, y, interior);
    };
    // Pass lambdas, not functions: a function becomes a pointer that the
    // compilers call indirectly for every pixel instead of inlining it.
    const auto linear = [](DDouble at, SizeT length, bool interior) {
      return linearAxis<Weight<T>, false>(at, length, interior);
    };
    if (mode == 1) {
      render(linear, bilinear);
    } else if (mode == 2 && cubic == 0) {
      // With a=0 the two outer cubic weights vanish. The inner weights
      // interpolate the central pair at t^2 * (3 - 2t).
      const auto prepare = [](DDouble at, SizeT length, bool interior) {
        return linearAxis<Weight<T>, true>(at, length, interior);
      };
      render(prepare, bilinear);
    } else if (mode == 2) {
      const auto prepare = [&](DDouble at, SizeT length, bool interior) {
        return CubicSample<Weight<T>>(at, length, cubic, interior);
      };
      render(prepare, [&](const CubicSample<Weight<T>>& x, const CubicSample<Weight<T>>& y, bool) POLY2D_ALWAYS_INLINE {
        return cubicSample(data, width, x, y);
      });
    } else {
      // Round once to FLOAT before truncation, except on axes where
      // adjacent indices no longer fit in FLOAT.
      if (doMissing || width > maxExact || height > maxExact) {
        const auto prepare = [](DDouble at, SizeT length, bool interior) {
          if (length <= maxExact) at = static_cast<DFloat>(at);
          return locate(at, length, interior);
        };
        render(prepare, nearest);
      } else {
        const auto nearestIndex = [](DFloat at, SizeT length, bool) {
          const auto bounded = std::min(std::max(0.f, at), static_cast<DFloat>(length - 1));
          return static_cast<SizeT>(static_cast<OMPInt>(bounded));
        };
        fill(output, width, height, nearestIndex, [&](SizeT x, SizeT y, bool) { return data[y * width + x]; });
      }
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
  DFloat cubic = defaultCubicParameter, missing = 0;
  DDouble center = 0;
  if (e->KeywordSet(cubicIx)) {
    e->AssureFloatScalarKWIfPresent(cubicIx, cubic);
    if (cubic > 0) cubic = -1;
    mode = 2;
  }
  e->AssureFloatScalarKWIfPresent(missingIx, missing);
  e->AssureDoubleScalarKWIfPresent(centerIx, center);

  const bool floatMap = center == 0 && e->GetParDefined(1)->Type() == GDL_FLOAT &&
                        e->GetParDefined(2)->Type() == GDL_FLOAT;
  const auto& p = *e->GetParAs<DDoubleGDL>(1);
  const auto& q = *e->GetParAs<DDoubleGDL>(2);
  const SizeT count = p.N_Elements();
  if (count < 4) e->Throw("Value of Polynomial degree is out of allowed range.");
  SizeT side = static_cast<SizeT>(std::sqrt(static_cast<double>(count)));
  if (side > count / side) --side;
  // IDL uses the largest complete square in P and accepts trailing entries.
  if (q.N_Elements() < side * side)
    e->Throw("Coefficient arrays must have (degree+1)^2 elements");

  const auto finite = [](const DDoubleGDL& c) {
    for (SizeT i = 0; i < c.N_Elements(); ++i)
      if (!std::isfinite(c[i])) return false;
    return true;
  };
  if (!finite(p) || !finite(q)) e->Throw("Value of Coefficient is out of allowed range.");

  const PolynomialMap map(p, q, side, center);
  const int threads = static_cast<int>(std::min<SizeT>(nRows, warpThreads(e, nCols * nRows)));
  const Warp warp{map, nCols, nRows, threads, e->KeywordPresent(missingIx), missing, mode, cubic, floatMap};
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
