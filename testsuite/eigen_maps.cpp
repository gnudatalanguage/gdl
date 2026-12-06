#include "includefirst.hpp"
#include "datatypes.hpp"

#include <functional>
#include <memory>
#include <string>

namespace {
constexpr int side = 9;
constexpr int count = side * side;

// Borrow a slice that is naturally aligned for double, including a packet tail.
struct MatrixView {
  alignas(16) double storage[count + 1];
  DDoubleGDL value{dimension(side, side), BaseGDL::NOALLOC};

  MatrixView() {
    value.SetBuffer(storage + 1);
    value.SetBufferSize(count);
  }
  ~MatrixView() { value.SetBuffer(nullptr); }
};
}

extern "C" BaseGDL* check_eigen_maps(EnvT*) {
  MatrixView left, right;
  DDoubleGDL scalar(3.0);
  for (int i = 0; i < count; ++i)
    right.value[i] = 2 * i + 5;

  using Op = BaseGDL* (BaseGDL::*)(BaseGDL*);
  auto check = [&](const char* name, Op newResult, Op inPlace, DDoubleGDL& rhs, auto expected) {
    for (int i = 0; i < count; ++i)
      left.value[i] = i + 1;
    std::unique_ptr<DDoubleGDL> result(static_cast<DDoubleGDL*>((left.value.*newResult)(&rhs)));
    (left.value.*inPlace)(&rhs);
    for (int i = 0; i < count; ++i) {
      double want = expected(i + 1, rhs.StrictScalar() ? rhs[0] : rhs[i]);
      if ((*result)[i] != want || left.value[i] != want)
        throw GDLException(std::string(name) + " mismatch at element " + std::to_string(i));
    }
  };
  auto reverseSubtract = [](double a, double b) { return b - a; };
  check("Add", &BaseGDL::AddNew, &BaseGDL::Add, right.value, std::plus<double>());
  check("AddS", &BaseGDL::AddSNew, &BaseGDL::AddS, scalar, std::plus<double>());
  check("Sub", &BaseGDL::SubNew, &BaseGDL::Sub, right.value, std::minus<double>());
  check("SubNew(scalar)", &BaseGDL::SubNew, &BaseGDL::SubS, scalar, std::minus<double>());
  check("SubS", &BaseGDL::SubSNew, &BaseGDL::SubS, scalar, std::minus<double>());
  check("SubInv", &BaseGDL::SubInvNew, &BaseGDL::SubInv, right.value, reverseSubtract);
  check("SubInvS", &BaseGDL::SubInvSNew, &BaseGDL::SubInvS, scalar, reverseSubtract);
  check("Mult", &BaseGDL::MultNew, &BaseGDL::Mult, right.value, std::multiplies<double>());
  check("MultS", &BaseGDL::MultSNew, &BaseGDL::MultS, scalar, std::multiplies<double>());

  for (bool transposeLeft : {false, true}) {
    for (bool transposeRight : {false, true}) {
      std::unique_ptr<DDoubleGDL> product(left.value.MatrixOp(&right.value, transposeLeft, transposeRight));
      for (int col = 0; col < side; ++col) {
        for (int row = 0; row < side; ++row) {
          double want = 0;
          for (int k = 0; k < side; ++k)
            want += left.value[transposeLeft ? k + row * side : row + k * side]
                  * right.value[transposeRight ? col + k * side : k + col * side];
          if ((*product)[row + col * side] != want)
            throw GDLException("MatrixOp mismatch at row " + std::to_string(row)
                               + ", column " + std::to_string(col));
        }
      }
    }
  }
  return new DLongGDL(1);
}
