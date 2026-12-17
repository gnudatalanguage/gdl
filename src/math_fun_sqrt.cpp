/***************************************************************************
                          math_fun_sqrt.cpp  -  GDL square root
                             -------------------
    begin                : July 22 2002
    copyright            : (C) 2002 by Marc Schellens
    email                : m_schellens@users.sf.net
 ***************************************************************************/

/***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include "includefirst.hpp"

#include <cmath>
#include <complex>

#include "objects.hpp"
#include "math_fun.hpp"
#include "gdlfpexceptions.hpp"

namespace lib {

  using std::sqrt;

  template< typename T>
  BaseGDL* sqrt_fun_template(BaseGDL* p0) {
    T* p0C = static_cast<T*> (p0);
    T* res = new T(p0C->Dim(), BaseGDL::NOZERO);
    SizeT nEl = p0->N_Elements();
    GDLStartRegisteringFPExceptions();

    if (nEl == 1) {
      (*res)[0] = sqrt((*p0C)[0]);
      return res;
    }
    if ((GDL_NTHREADS=parallelize( nEl))==1) {
      for (SizeT i = 0; i < nEl; ++i) (*res)[ i] = sqrt((*p0C)[ i]);
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
        for (SizeT i = 0; i < nEl; ++i) (*res)[ i] = sqrt((*p0C)[ i]);
    }

    GDLStopRegisteringFPExceptions();

    return res;
  }

  template< typename T>
  BaseGDL* sqrt_fun_template_grab(BaseGDL* p0) {
    T* p0C = static_cast<T*> (p0);
    SizeT nEl = p0->N_Elements();

    GDLStartRegisteringFPExceptions();

    if (nEl == 1) {
      (*p0C)[0] = sqrt((*p0C)[0]);
      return p0;
    }
    if ((GDL_NTHREADS=parallelize( nEl))==1) {
      for (SizeT i = 0; i < nEl; ++i) (*p0C)[ i] = sqrt((*p0C)[ i]);
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
        for (SizeT i = 0; i < nEl; ++i) (*p0C)[ i] = sqrt((*p0C)[ i]);
    }

    GDLStopRegisteringFPExceptions();

    return p0;
  }

  BaseGDL* sqrt_fun(BaseGDL* p0, bool isReference) {
    SizeT nEl = p0->N_Elements();
    DType p0Type = p0->Type();
    if (p0Type == GDL_UNDEF) throw GDLException("Variable is undefined: !NULL");
    if (p0Type == GDL_COMPLEX)
      if (isReference) return sqrt_fun_template< DComplexGDL>(p0);
      else return sqrt_fun_template_grab< DComplexGDL>(p0);
    else if (p0Type == GDL_COMPLEXDBL)
      if (isReference) return sqrt_fun_template< DComplexDblGDL>(p0);
      else return sqrt_fun_template_grab< DComplexDblGDL>(p0);
    else if (p0Type == GDL_DOUBLE)
      if (isReference) return sqrt_fun_template< DDoubleGDL>(p0);
      else return sqrt_fun_template_grab< DDoubleGDL>(p0);
    else if (p0Type == GDL_FLOAT)
      if (isReference) return sqrt_fun_template< DFloatGDL>(p0);
      else return sqrt_fun_template_grab< DFloatGDL>(p0);
    else {

      GDLStartRegisteringFPExceptions();

      DFloatGDL* res = static_cast<DFloatGDL*> (p0->Convert2(GDL_FLOAT, BaseGDL::COPY));
      if ((GDL_NTHREADS=parallelize( nEl))==1) {
        for (SizeT i = 0; i < nEl; ++i)(*res)[ i] = sqrt((*res)[ i]);
      } else {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
          for (SizeT i = 0; i < nEl; ++i)(*res)[ i] = sqrt((*res)[ i]);
      }

      GDLStopRegisteringFPExceptions();

      return res;
    }
  }

} // namespace lib
