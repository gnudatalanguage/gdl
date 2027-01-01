/***************************************************************************
                         basic_fun.cpp  -  basic GDL library function
                            -------------------
   begin                : July 22 2002
   copyright            : (C) 2002 by Marc Schellens (exceptions see below)
   email                : m_schellens@users.sf.net

strtok_fun, getenv_fun, tag_names_fun, stregex_fun:
(C) 2004 by Peter Messmer

20150506 Jacco A. de Zwart, National Institutes of Health, Bethesda, MD, USA
    Changed behavior of COMPLEX() and DCOMPLEX() called with three arguments,
    aka where type casting is the expected behavoir.

2017 September
  Greg Jung mods to unbug pointer, object treatments. Also:
    Updated with new Where(), cosmetics
    #ifndef _WIN32 replaces #if !defined(_WIN32) || defined(__CYGWIN__)
    Mods to array_equal() and array_never_equal (new)
    routine_filepath moved to here.
    command_line_args uses strings instead of char*

2017 July gilles-duvert  New version of Where() twice as fast as previous
 ***************************************************************************/
// AC 2018-feb

/***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include "includefirst.hpp"

#include <algorithm>
#include <cfenv>
#include <complex>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <vector>

#ifndef _WIN32
#include <unistd.h>
#endif

// used to defined GDL_TMPDIR: may have trouble on MSwin, help welcome
#ifndef _WIN32
#include <paths.h>
#endif

#include <limits>
#include <array>
#include <string>
#include <fstream>
#include <memory>
#include <regex.h> // stregex

// BMI2 bit selection in medianfilter.cpp.
#if defined(__BMI2__)
#include <immintrin.h>
#endif

#ifdef __APPLE__
#include <crt_externs.h>
#define environ (*_NSGetEnviron())
#endif

#if defined(__FreeBSD__) || defined(__sun__) || defined(__OpenBSD__)
extern "C" char **environ;
#endif

//#include "nullgdl.hpp"
#include "envt.hpp"
#include "dinterpreter.hpp"
#include "basic_pro.hpp"
#include "base64.hpp"
#include "gdlfpexceptions.hpp"
#include "real2int.hpp"

#ifdef HAVE_LOCALE_H
#include <locale.h>
#endif

/* max regexp error message length */
#define MAX_REGEXPERR_LENGTH 80

#ifdef _MSC_VER
#if _MSC_VER < 1800
#define std::isfinite _finite
#define isnan _isnan
#define round(f) floor(f+0.5)
#endif
#define std::isfinite(x) std::isfinite((double) x)

int strncasecmp(const char *s1, const char *s2, size_t n) {
  if (n == 0)
    return 0;
  while (n-- != 0 && tolower(*s1) == tolower(*s2)) {
    if (n == 0 || *s1 == '\0' || *s2 == '\0')
      break;
    s1++;
    s2++;
  }

  return tolower(*(unsigned char *) s1) - tolower(*(unsigned char *) s2);
}
#endif

#ifndef _WIN32
#include <sys/utsname.h>
#endif

static DStructGDL* GetObjStruct(BaseGDL* Objptr, EnvT* e) {
  if (Objptr == 0 || Objptr->Type() != GDL_OBJ)
    e->Throw("Objptr not of type OBJECT. Please report.");
  if (!Objptr->Scalar())
    e->Throw("Objptr must be a scalar. Please report.");
  DObjGDL* Object = static_cast<DObjGDL*> (Objptr);
  DObj ID = (*Object)[0];
  try {
    return BaseGDL::interpreter->GetObjHeap(ID);
  } catch (GDLInterpreter::HeapException& hEx) {
    e->Throw("Object ID <" + i2s(ID) + "> not found.");
  }
  assert(false);
  return NULL;
}

static bool trace_me(false);

namespace lib {
  bool trace_arg();
  bool gdlarg_present(const char* s);
  SizeT HASH_count(DStructGDL* oStructGDL);
  SizeT LIST_count(DStructGDL* oStructGDL);

  // for use in COMMAND_LINE_ARGS()
  std::vector<std::string> command_line_args;


  using namespace std;
  using std::isinf;
  using std::isnan;
  using namespace antlr;

  DULong SHA256Constants[] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5
    , 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174
    , 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da
    , 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967
    , 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85
    , 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070
    , 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3
    , 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
  };

  DULong SHAH0[] = {
    0x6a09e667 // H0_0
    , 0xbb67ae85
    , 0x3c6ef372
    , 0xa54ff53a
    , 0x510e527f
    , 0x9b05688c
    , 0x1f83d9ab
    , 0x5be0cd19 // H0_7
  };



  // assumes all parameters from pOffs till end are dim

  void arr(EnvT* e, dimension& dim, SizeT pOffs = 0) {

    int nParam = e->NParam() - pOffs;

    if (nParam <= 0)
      e->Throw("Incorrect number of arguments.");

    const string BadDims = "Array dimensions must be greater than 0.";


    if (nParam == 1) {

      BaseGDL* par = e->GetParDefined(pOffs);

      SizeT newDim;
      int ret = par->Scalar2Index(newDim);

      if (ret < 0) throw GDLException(BadDims);

      if (ret > 0) { // single argument
        if (newDim < 1) throw GDLException(BadDims);
        dim << newDim;
        return;
      }
      if (ret == 0) { //  array argument
        DLongGDL* ind =
          static_cast<DLongGDL*> (par->Convert2(GDL_LONG, BaseGDL::COPY));
        Guard<DLongGDL> ind_guard(ind);
        //e->Guard( ind);

        for (SizeT i = 0; i < par->N_Elements(); ++i) {
          if ((*ind)[i] < 1) throw GDLException(BadDims);
          dim << (*ind)[i];
        }
        return;
      }
      e->Throw("arr: should never arrive here.");
      return;
    }

    // max number checked in interpreter
    SizeT endIx = nParam + pOffs;
    for (SizeT i = pOffs; i < endIx; i++) {
      BaseGDL* par = e->GetParDefined(i);

      SizeT newDim;
      int ret = par->Scalar2Index(newDim);
      if (ret < 1 || newDim == 0) throw GDLException(BadDims);
      dim << newDim;
    }
  }

  BaseGDL* bytarr(EnvT* e) {
    dimension dim;

    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    static int nozeroIx = e->KeywordIx("NOZERO");
    if (e->KeywordSet(nozeroIx)) return new DByteGDL(dim, BaseGDL::NOZERO);
    return new DByteGDL(dim);
  }

  BaseGDL* intarr(EnvT* e) {
    dimension dim;
    //     try{
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    static int nozeroIx = e->KeywordIx("NOZERO");
    if (e->KeywordSet(nozeroIx)) return new DIntGDL(dim, BaseGDL::NOZERO);
    return new DIntGDL(dim);
    //     }
    //     catch( GDLException& ex)
    //       {
    //  e->Throw( "INTARR: "+ex.getMessage());
    //       }
  }

  BaseGDL* uintarr(EnvT* e) {
    dimension dim;
    //     try{
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    static int nozeroIx = e->KeywordIx("NOZERO");
    if (e->KeywordSet(nozeroIx)) return new DUIntGDL(dim, BaseGDL::NOZERO);
    return new DUIntGDL(dim);
    //     }
    //     catch( GDLException& ex)
    //       {
    //  e->Throw( "UINTARR: "+ex.getMessage());
    //       }
  }

  BaseGDL* lonarr(EnvT* e) {
    dimension dim;
    //     try{
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    static int nozeroIx = e->KeywordIx("NOZERO");
    if (e->KeywordSet(nozeroIx)) return new DLongGDL(dim, BaseGDL::NOZERO);
    return new DLongGDL(dim);
    /*    }
      catch( GDLException& ex)
      {
      e->Throw( "LONARR: "+ex.getMessage());
      }*/
  }

  BaseGDL* ulonarr(EnvT* e) {
    dimension dim;
    //     try{
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    static int nozeroIx = e->KeywordIx("NOZERO");
    if (e->KeywordSet(nozeroIx)) return new DULongGDL(dim, BaseGDL::NOZERO);
    return new DULongGDL(dim);
    /*   }
     catch( GDLException& ex)
     {
     e->Throw( "ULONARR: "+ex.getMessage());
     }
     */
  }

  BaseGDL* lon64arr(EnvT* e) {
    dimension dim;
    //     try{
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    static int nozeroIx = e->KeywordIx("NOZERO");
    if (e->KeywordSet(nozeroIx)) return new DLong64GDL(dim, BaseGDL::NOZERO);
    return new DLong64GDL(dim);
    /*    }
      catch( GDLException& ex)
      {
      e->Throw( "LON64ARR: "+ex.getMessage());
      }*/
  }

  BaseGDL* ulon64arr(EnvT* e) {
    dimension dim;
    //     try{
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    static int nozeroIx = e->KeywordIx("NOZERO");
    if (e->KeywordSet(nozeroIx)) return new DULong64GDL(dim, BaseGDL::NOZERO);
    return new DULong64GDL(dim);
    /*  }
    catch( GDLException& ex)
    {
    e->Throw( "ULON64ARR: "+ex.getMessage());
    }*/
  }

  BaseGDL* fltarr(EnvT* e) {
    dimension dim;
    //     try{
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    static int nozeroIx = e->KeywordIx("NOZERO");
    if (e->KeywordSet(nozeroIx)) return new DFloatGDL(dim, BaseGDL::NOZERO);
    return new DFloatGDL(dim);
    /* }
       catch( GDLException& ex)
       {
       e->Throw( "FLTARR: "+ex.getMessage());
       }
     */
  }

  BaseGDL* dblarr(EnvT* e) {
    dimension dim;
    //     try{
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

     static int nozeroIx = e->KeywordIx("NOZERO");
   if (e->KeywordSet(nozeroIx)) return new DDoubleGDL(dim, BaseGDL::NOZERO);
    return new DDoubleGDL(dim);
    /* }
       catch( GDLException& ex)
       {
       e->Throw( "DBLARR: "+ex.getMessage());
       }*/
  }

  BaseGDL* strarr(EnvT* e) {
    dimension dim;
    //     try{
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    // AC 2024/04°23 : no /NOZERO key *only* in this ARR function

    return new DStringGDL(dim);
    /*   }
     catch( GDLException& ex)
     {
     e->Throw( "STRARR: "+ex.getMessage());
     }
     */
  }

  BaseGDL* complexarr(EnvT* e) {
    dimension dim;
    //     try{
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    static int nozeroIx = e->KeywordIx("NOZERO");
    if (e->KeywordSet(nozeroIx)) return new DComplexGDL(dim, BaseGDL::NOZERO);
    return new DComplexGDL(dim);
    /*}
      catch( GDLException& ex)
      {
      e->Throw( "COMPLEXARR: "+ex.getMessage());
      }
     */
  }

  BaseGDL* dcomplexarr(EnvT* e) {
    dimension dim;
    //     try{
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    static int nozeroIx = e->KeywordIx("NOZERO");
    if (e->KeywordSet(nozeroIx)) return new DComplexDblGDL(dim, BaseGDL::NOZERO);
    return new DComplexDblGDL(dim);
    /*   }
     catch( GDLException& ex)
     {
     e->Throw( "DCOMPLEXARR: "+ex.getMessage());
     }
     */
  }

  BaseGDL* ptrarr(EnvT* e) {
    dimension dim;
    //     try{
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    DPtrGDL* ret;

    static int ALLOCATE_HEAP = e->KeywordIx("ALLOCATE_HEAP");    
    if (e->KeywordSet(ALLOCATE_HEAP)) {
      ret = new DPtrGDL(dim, BaseGDL::NOZERO);
      SizeT nEl = ret->N_Elements();
      SizeT sIx = e->NewHeap(nEl, NullGDL::GetSingleInstance());
      for (SizeT i = 0; i < nEl; i++) (*ret)[i] = sIx + i;
    } else {
      ret = new DPtrGDL(dim);
    }
    
    return ret;
  }

  BaseGDL* objarr(EnvT* e) {
    dimension dim;
    //     try{
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");
    return new DObjGDL(dim);
  }

  BaseGDL* ptr_new(EnvT* e) {
    int nParam = e->NParam();
    if (nParam > 0) {
      BaseGDL* p = e->GetPar(0);

      // new ptr from undefined variable is allowed as well
      // this case was discovered by chance by Leva, July 16, 2014
      // p=ptr_new(), p=ptr_new(!null), p=ptr_new(undef_var) should work

      if ((p == NULL) || (p->Type() == GDL_UNDEF)) {
        DPtr heapID = e->NewHeap(1, NullGDL::GetSingleInstance()); //same as /ALLOCATE_HEAP
        return new DPtrGDL(heapID);
      }
      static int no_copyIx = e->KeywordIx("NO_COPY");
      if (e->KeywordSet(no_copyIx)) // NO_COPY
      {
        BaseGDL** p = &e->GetPar(0);

        DPtr heapID = e->NewHeap(1, *p);
        *p = NULL;
        return new DPtrGDL(heapID);
      } else {
        BaseGDL* p = e->GetParDefined(0);

        DPtr heapID = e->NewHeap(1, p->Dup());
        return new DPtrGDL(heapID);
      }
    } else {
          static int ALLOCATE_HEAP = e->KeywordIx("ALLOCATE_HEAP");    
    if (e->KeywordSet(ALLOCATE_HEAP)) 
      {
        DPtr heapID = e->NewHeap(1, NullGDL::GetSingleInstance()); //allocate a !NULL, not a null ptr!!
        return new DPtrGDL(heapID);
      } else {
        return new DPtrGDL(0); // null ptr
      }
    }
  }

  BaseGDL* ptr_valid(EnvT* e) {
    int nParam = e->NParam();
    static int CASTIx = e->KeywordIx("CAST");
    static int COUNTIx = e->KeywordIx("COUNT");
    static int GET_HEAP_IDENTIFIERIx = e->KeywordIx("GET_HEAP_IDENTIFIER");

    if (e->KeywordPresent(COUNTIx)) {
      e->SetKW(COUNTIx, new DLongGDL(e->Interpreter()->HeapSize()));
    }

    if (nParam == 0) {
      return e->Interpreter()->GetAllHeap();
    }

    BaseGDL* p = e->GetPar(0);
    if (p == NULL) {
      return new DByteGDL(0);
    }

    DType pType = p->Type();
    bool isscalar = p->StrictScalar();


    GDLInterpreter* interpreter = e->Interpreter();

    //if called with  CAST return either a new pointer if arg is a pointer, or a pointer to the heap variable whose arg is an index to.
    if (e->KeywordSet(CASTIx)) {
      if (pType == GDL_PTR) return p->Dup();
      //else: only integer or array thereof authorized:
      DULongGDL* pL = static_cast<DULongGDL*> (p->Convert2(GDL_ULONG, BaseGDL::COPY));
      Guard<DULongGDL> pL_guard(pL);
      if (isscalar) {
        DULong p0 = (*pL)[0];
        if (interpreter->PtrValid(p0)) {
          interpreter->IncRef(p0);
          return new DPtrGDL(p0);
        } else return new DPtrGDL(0);
      } else {
        DPtrGDL* ret = new DPtrGDL(pL->Dim());
        for (SizeT i = 0; i < pL->N_Elements(); ++i)
          if (interpreter->PtrValid((*pL)[ i])) {
            interpreter->IncRef((*pL)[ i]);
            (*ret)[ i] = (*pL)[ i];
          }
        return ret;
      }
    }
    //no CAST. If PTR type, return true of false, or heap index if  GET_HEAP_IDENTIFIER is used.
    if (pType == GDL_PTR) {
      DPtrGDL* pPtr = static_cast<DPtrGDL*> (p);

      if (e->KeywordSet(GET_HEAP_IDENTIFIERIx)) {
        DULongGDL* pL = new DULongGDL(p->Dim());
        Guard<DULongGDL> pL_guard(pL);
        for (SizeT i = 0; i < pL->N_Elements(); ++i) (*pL) [i] = (*pPtr)[i]; //heap indexes
        if (isscalar) return new DULongGDL((*pL)[0]);
        else {
          pL_guard.release();
          return pL;
        }
      } else {
        if (isscalar) {
          return new DByteGDL(interpreter->PtrValid((*pPtr)[ 0]));
        } else {
          DByteGDL* ret = new DByteGDL(p->Dim());
          for (SizeT i = 0; i < ret->N_Elements(); ++i) (*ret)[i] = interpreter->PtrValid((*pPtr)[ i]);
          return ret;
        }
      }
    } else { // pType!=GDL_PTR: return false = 0 always.
      if (isscalar) {
        if (e->KeywordSet(GET_HEAP_IDENTIFIERIx)) return new DULongGDL(0);
        else return new DByteGDL(0);
      } else {
        if (e->KeywordSet(GET_HEAP_IDENTIFIERIx)) return new DULongGDL(p->Dim());
        else return new DByteGDL(p->Dim());
      }
    }
  }
  //
  // 2018 May 29 G. Jung: Note there is an inordinate separation of  scalar and non-scalar treament.
  //  This was my last line of attempt to quash an error, due to an assert
  // in gdlarray.cpp (line 210) which obj_valid() triggered in Travis tests.
  // I am now convinced that this error is due to the incorrect hack in GDL
  // that, for "SizeT nEl = p->N_Elements();" returns instead the count() of the list
  // so in fact, a list is not a true object.
  //  Merge "legacy_list" branch to remedy this.
  //

  BaseGDL* obj_valid(EnvT* e) {
    int nParam = e->NParam();
    static int CASTIx = e->KeywordIx("CAST");
    static int COUNTIx = e->KeywordIx("COUNT");
    static int GET_HEAP_IDENTIFIERIx = e->KeywordIx("GET_HEAP_IDENTIFIER");

    if (e->KeywordPresent(COUNTIx)) // COUNT
    {
      e->SetKW(COUNTIx, new DLongGDL(e->Interpreter()->ObjHeapSize()));
    }

    if (nParam == 0) {
      return e->Interpreter()->GetAllObjHeap();
    }

    BaseGDL* p = e->GetPar(0);
    if (p == NULL) {
      return new DByteGDL(0);
    }

    DType pType = p->Type();
    bool isscalar = p->StrictScalar();

    GDLInterpreter* interpreter = e->Interpreter();

    //if called with  CAST return either a new pointer if arg is a pointer, or a pointer to the ObjHeap variable whose arg is an index to.
    if (e->KeywordSet(CASTIx)) {
      if (pType == GDL_OBJ) return p->Dup();
      //else: only integer or array thereof authorized:
      DULongGDL* pL = static_cast<DULongGDL*> (p->Convert2(GDL_ULONG, BaseGDL::COPY));
      Guard<DULongGDL> pL_guard(pL);
      if (isscalar) {
        DULong p0 = (*pL)[0];
        if (interpreter->ObjValid(p0)) {
          interpreter->IncRefObj(p0);
          return new DObjGDL(p0);
        } else return new DObjGDL(0);
      } else {
        DObjGDL* ret = new DObjGDL(pL->Dim());
        for (SizeT i = 0; i < pL->N_Elements(); ++i)
          if (interpreter->ObjValid((*pL)[ i])) {
            interpreter->IncRefObj((*pL)[ i]);
            (*ret)[ i] = (*pL)[ i];
          }
        return ret;
      }
    }
    //no CAST. If OBJ type, return true of false, or ObjHeap index if  GET_HEAP_IDENTIFIER is used.
    if (pType == GDL_OBJ) {
      DObjGDL* pObj = static_cast<DObjGDL*> (p);

      if (e->KeywordSet(GET_HEAP_IDENTIFIERIx)) {
        DULongGDL* pL = new DULongGDL(p->Dim());
        Guard<DULongGDL> pL_guard(pL);
        for (SizeT i = 0; i < pL->N_Elements(); ++i) (*pL) [i] = (*pObj)[i]; //heap indexes
        if (isscalar) return new DULongGDL((*pL)[0]);
        else {
          pL_guard.release();
          return pL;
        }
      } else {
        if (isscalar) {
          return new DByteGDL(interpreter->ObjValid((*pObj)[ 0]));
        } else {
          DByteGDL* ret = new DByteGDL(p->Dim());
          for (SizeT i = 0; i < ret->N_Elements(); ++i) (*ret)[i] = interpreter->ObjValid((*pObj)[ i]);
          return ret;
        }
      }
    } else { // pType!=GDL_OBJ: return false = 0 always.
      if (isscalar) {
        if (e->KeywordSet(GET_HEAP_IDENTIFIERIx)) return new DULongGDL(0);
        else return new DByteGDL(0);
      } else {
        if (e->KeywordSet(GET_HEAP_IDENTIFIERIx)) return new DULongGDL(p->Dim());
        else return new DByteGDL(p->Dim());
      }
    }
  }


  //  {
  //    int nParam=e->NParam();
  //    static int CASTIx = e->KeywordIx("CAST");
  //    static int COUNTIx = e->KeywordIx("COUNT");
  //    static int GET_HEAP_IDENTIFIERIx = e->KeywordIx("GET_HEAP_IDENTIFIER");
  //
  //    if( e->KeywordPresent( COUNTIx)) // COUNT
  //      {
  //    e->SetKW( COUNTIx, new DLongGDL( e->Interpreter()->ObjHeapSize()));
  //      }
  //
  //    if( nParam == 0)
  //      {
  //    return e->Interpreter()->GetAllObjHeap();
  //      }
  //
  //    BaseGDL* p = e->GetPar( 0);
  //    if( p == NULL)
  //      {
  //    return new DByteGDL( 0);
  //      }
  //
  //    DType pType = p->Type();
  //    bool isscalar = p->StrictScalar();
  //    DLongGDL* pL;
  //    Guard<DLongGDL> pL_guard;
  //
  //    GDLInterpreter* interpreter = e->Interpreter();
  //    if( pType == GDL_OBJ) {
  //        DObjGDL* pObj = static_cast<DObjGDL*>( p);
  //        pL = new DLongGDL( p->Dim());
  //        for( SizeT i=0; i < pL->N_Elements(); ++i) (*pL) [i] = (*pObj)[i];
  //        if( e->KeywordSet( GET_HEAP_IDENTIFIERIx)) {
  //            if(isscalar) return new DLongGDL( (*pL)[0] );
  //                else    return pL;
  //            }
  //    }
  //    else {          // pType == GDL_OBJ
  //        pL = static_cast<DLongGDL*>(p->Convert2(GDL_LONG,BaseGDL::COPY));
  //        pL_guard.Init( pL);
  //        if( e->KeywordSet( CASTIx))  {
  //            if(isscalar) {
  //                DLong p0 = (*pL)[0];
  //                if(  interpreter->ObjValid( p0 )) {
  //                        interpreter->IncRefObj( p0);
  //                        return new DObjGDL( p0);
  //                } else  return new DObjGDL( 0);
  //            }
  //            DObjGDL* ret = new DObjGDL( pL->Dim());
  //            for( SizeT i=0; i < pL->N_Elements(); ++i)
  //              if( interpreter->ObjValid( (*pL)[ i])) {
  //                  interpreter->IncRefObj((*pL)[ i]);
  //                  (*ret)[ i] = (*pL)[ i];
  //                  }
  //          return ret;
  //          }
  //      }
  //
  //    DByteGDL* ret = new DByteGDL( pL->Dim()); // zero
  //    for( SizeT i=0; i<pL->N_Elements(); ++i)
  //      {
  //    if( interpreter->ObjValid( (*pL)[ i]))
  //      (*ret)[ i] = 1;
  //      }
  //
  //    if(isscalar) return new DByteGDL( (*ret)[0] );
  //       else return ret;
  //  }
 BaseGDL* class_name_to_obj_new(EnvT* e) {
   DString objName=StrUpCase(e->GetProName());
    int nParam = e->NParam();
//    for (auto i=0; i< nParam; ++i) std::cerr<<e->GetParString(i)<<std::endl;
    if (objName == "IDL_OBJECT")
      objName = GDL_OBJECT_NAME; // replacement also done in GDLParser
    else if (objName == "IDL_CONTAINER")
      objName = GDL_CONTAINER_NAME;
    DStructDesc* objDesc = e->Interpreter()->GetStruct(objName, e->CallingNode());

    DStructGDL* objStruct = new DStructGDL(objDesc, dimension(1));

    DObj objID = e->NewObjHeap(1, objStruct); // owns objStruct

    DObjGDL* newObj = new DObjGDL(objID); // the object

    try {
      // call INIT function
      DFun* objINIT = objDesc->GetFun("INIT");
      if (objINIT != NULL) {
        StackGuard<EnvStackT> guard(e->Interpreter()->CallStack());

        // morph to obj environment and push it onto the stack again
        e->PushNewEnvUD(objINIT, 0, &newObj);

        BaseGDL* res = e->Interpreter()->call_fun(objINIT->GetTree());

        if (res == NULL || (!res->Scalar()) || res->False()) {
          GDLDelete(res);
          return new DObjGDL(0);
        }
        GDLDelete(res);
      }
    } catch (...) {
      e->FreeObjHeap(objID); // newObj might be changed
      GDLDelete(newObj);
      throw;
    }

    return newObj;
}
 BaseGDL* obj_new(EnvT* e) {
    //     StackGuard<EnvStackT> guard( e->Interpreter()->CallStack());

    int nParam = e->NParam();

    if (nParam == 0) {
      return new DObjGDL(0);
    }

    DString objName;
    e->AssureScalarPar<DStringGDL>(0, objName);
    
    // this is a struct name -> convert to UPPERCASE
    objName = StrUpCase(objName);
    if (objName == "HASH" | objName=="ORDEREDHASH") {
    int funIx = LibFunIx(objName);
      EnvT* newEnv = e->NewEnv(libFunList[funIx], 1);
      Guard<EnvT> guard(newEnv);
    int nkw=e->GetExtraCount();
    if (nkw > 0) {
      DStringGDL* refextra = e->GetKWAs<DStringGDL>(0);
      for (auto i=0; i< refextra->N_Elements(); ++i) {
         BaseGDL* val = e->GetRefExtraList((*refextra)[i]);
        DString s=(*refextra)[i];
        int l=s.length();
        if (s.compare(0,l,"EXTRACT",l)==0) {newEnv->SetKeyword("EXTRACT",val); continue;}
        if (s.compare(0,l,"FOLD_CASE",l)==0) {newEnv->SetKeyword("FOLD_CASE",val); continue;}
        if (s.compare(0,l,"NO_COPY",l)==0) {newEnv->SetKeyword("NO_COPY",val); continue;}
        if (s.compare(0,l,"LOWERCASE",l)==0) {newEnv->SetKeyword("LOWERCASE",val); continue;}
        e->Throw("Keyword "+s+" not allowed in call to: "+objName+"::INIT");
        }
      }
      return static_cast<DLibFun*> (newEnv->GetPro())->Fun()(newEnv);
    }
    else  if (objName == "LIST") {
    int funIx = LibFunIx(objName);
      EnvT* newEnv = e->NewEnv(libFunList[funIx], 1);
      Guard<EnvT> guard(newEnv);
    int nkw=e->GetExtraCount();
    if (nkw > 0) {
      DStringGDL* refextra = e->GetKWAs<DStringGDL>(0);
      for (auto i=0; i< refextra->N_Elements(); ++i) {
         BaseGDL* val = e->GetRefExtraList((*refextra)[i]);
        DString s=(*refextra)[i];
        int l=s.length();
        if (s.compare(0,l,"EXTRACT",l)==0) {newEnv->SetKeyword("EXTRACT",val); continue;}
        if (s.compare(0,l,"LENGTH",l)==0) {newEnv->SetKeyword("LENGTH",val); continue;}
        if (s.compare(0,l,"NO_COPY",l)==0) {newEnv->SetKeyword("NO_COPY",val); continue;}
        e->Throw("Keyword "+s+" not allowed in call to: "+objName+"::INIT");
        }
      }
      return static_cast<DLibFun*> (newEnv->GetPro())->Fun()(newEnv);
    }
    else if (objName == "IDL_OBJECT")
      objName = GDL_OBJECT_NAME; // replacement also done in GDLParser
    else if (objName == "IDL_CONTAINER")
      objName = GDL_CONTAINER_NAME;
    DStructDesc* objDesc = e->Interpreter()->GetStruct(objName, e->CallingNode());

    DStructGDL* objStruct = new DStructGDL(objDesc, dimension(1));

    DObj objID = e->NewObjHeap(1, objStruct); // owns objStruct

    DObjGDL* newObj = new DObjGDL(objID); // the object

    try {
      // call INIT function
      DFun* objINIT = objDesc->GetFun("INIT");
      if (objINIT != NULL) {
        StackGuard<EnvStackT> guard(e->Interpreter()->CallStack());

        // morph to obj environment and push it onto the stack again
        e->PushNewEnvUD(objINIT, 1, &newObj);

        BaseGDL* res = e->Interpreter()->call_fun(objINIT->GetTree());

        if (res == NULL || (!res->Scalar()) || res->False()) {
          GDLDelete(res);
          return new DObjGDL(0);
        }
        GDLDelete(res);
      }
    } catch (...) {
      e->FreeObjHeap(objID); // newObj might be changed
      GDLDelete(newObj);
      throw;
    }

    return newObj;
  }

  BaseGDL* heap_refcount(EnvT* e) {
    static int DISABLEIx = e->KeywordIx("DISABLE");
    static int ENABLEIx = e->KeywordIx("ENABLE");
    static int IS_ENABLEDIx = e->KeywordIx("IS_ENABLED");
    //    trace_me = trace_arg();
    int nParam = e->NParam();

    GDLInterpreter* interpreter = e->Interpreter();

    if (nParam == 0) {
      if (e->KeywordSet(DISABLEIx)) {
        EnableGC(false);
      } else if (e->KeywordSet(ENABLEIx)) {
        EnableGC(true);
        interpreter->EnableAllGC();
      }
      if (e->KeywordPresent(IS_ENABLEDIx))
        e->SetKW(IS_ENABLEDIx, new DByteGDL(IsEnabledGC()));
      return new DIntGDL(1); //acknowledge 1 as IDL does
    }

    BaseGDL* p = e->GetPar(0);
    if (p == NULL) {
      return new DIntGDL(0);
    }

    DIntGDL* ret = new DIntGDL(p->Dim());
    Guard<DIntGDL> ret_guard(ret);
    DType pType = p->Type();
    SizeT nEl = p->N_Elements();
    if (pType == GDL_OBJ) {
      DObjGDL* pObj = static_cast<DObjGDL*> (p);
      for (SizeT i = 0; i < nEl; ++i)
        (*ret)[ i] = interpreter->RefCountHeapObj((*pObj)[ i]);
      if (e->KeywordSet(DISABLEIx) or
        e->KeywordSet(ENABLEIx)) {
        bool set = e->KeywordSet(ENABLEIx) ? true : false;
        interpreter->EnableGCObj(pObj, set);
      }
    } else {
      if (pType == GDL_PTR) {

        DPtrGDL* pPtr = static_cast<DPtrGDL*> (p);
        for (SizeT i = 0; i < nEl; ++i)
          (*ret)[ i] = interpreter->RefCountHeap((*pPtr)[ i]);
        if (e->KeywordSet(DISABLEIx) or
          e->KeywordSet(ENABLEIx)) {
          bool set = e->KeywordSet(ENABLEIx) ? true : false;
          //  if(trace_me) cout <<" GC set? "<<set<<endl;
          interpreter->EnableGC(pPtr, set);
        }
      } else {
        DLongGDL* pL;
        Guard<DLongGDL> pL_guard;
        if (pType != GDL_LONG) {
          pL = static_cast<DLongGDL*> (p->Convert2(GDL_LONG, BaseGDL::COPY));
          pL_guard.Init(pL);
        } else {
          pL = static_cast<DLongGDL*> (p);
        }
        for (SizeT i = 0; i < nEl; ++i)
          (*ret)[ i] = interpreter->RefCountHeap((*pL)[ i]);
      }
    }
    // #if 1
    if (e->KeywordPresent(IS_ENABLEDIx)) {
      DByteGDL* enabled;
      //      if(trace_me)
      //  cout << "  heap_refcount( prm, KeywordPresent(IS_ENABLEDIx)) "<< endl;
      if (pType == GDL_OBJ) {
        enabled = interpreter->IsEnabledGCObj(static_cast<DObjGDL*> (p));
      } else {
        if (pType == GDL_PTR) {
          enabled = interpreter->IsEnabledGC(static_cast<DPtrGDL*> (p));
        } else {
          //  if(trace_me)
          //  cout << " heap_refcount(prm=lonarr, KeywordPresent(IS_ENABLEDIx) "<< endl;
          DLongGDL* pL;
          Guard<DLongGDL> pL_guard;
          if (pType != GDL_LONG) {
            pL = static_cast<DLongGDL*> (p->Convert2(GDL_LONG, BaseGDL::COPY));
            pL_guard.Init(pL);
          } else {
            pL = static_cast<DLongGDL*> (p);
          }
          DPtrGDL* ptr = new DPtrGDL(p->Dim());
          Guard<DPtrGDL> ptr_guard(ptr);
          for (SizeT i = 0; i < nEl; ++i)
            (*ptr)[ i] = (*pL)[ i];

          enabled = interpreter->IsEnabledGC(ptr);
        }
      }
      e->SetKW(IS_ENABLEDIx, enabled);
    }
    // #endif
    return ret_guard.release();
  }
  
  BaseGDL* do_uindgen(dimension dim, DDouble off, DDouble inc) {
      //idl uses a size superior if necessary
    DLong64 max = off + dim.NDimElementsConst() * inc;
    DLong64 min = off;
    if (max < min) {
      min = max;
      max = off;
    }
    if (min < std::numeric_limits<DUInt>::min() || max > std::numeric_limits<DUInt>::max()) { 
      DULongGDL* iGen = new DULongGDL(dim, BaseGDL::INDGEN, off, inc);
      return iGen->Convert2(GDL_UINT);
    } else {
      return new DUIntGDL(dim, BaseGDL::INDGEN, off, inc);
    }
  }
  BaseGDL* do_lindgen(dimension dim, DDouble off, DDouble inc) {
    //idl uses a size superior if necessary
    DLong64 max=off+dim.NDimElementsConst()*inc;
    DLong64 min=off;
    if (max < min) { min=max; max=off;}
    if (min < std::numeric_limits<DLong>::min() || max > std::numeric_limits<DLong>::max() ) {
      DLong64GDL* iGen = new DLong64GDL(dim, BaseGDL::INDGEN, off, inc);
      return iGen->Convert2(GDL_LONG);
    } else {
      return new DLongGDL(dim, BaseGDL::INDGEN, off, inc);
    }
  }

  BaseGDL* do_indgen(dimension dim, DDouble off, DDouble inc) {
      //idl uses a size superior if necessary
    DLong64 max = off + dim.NDimElementsConst() * inc;
    DLong64 min = off;
    if (max < min) {
      min = max;
      max = off;
    }
    if (min < std::numeric_limits<DLong>::min() || max > std::numeric_limits<DLong>::max()) {   //and NOT numeric_limits<DInt> !! verified.
      DLong64GDL* iGen = new DLong64GDL(dim, BaseGDL::INDGEN, off, inc);
      return iGen->Convert2(GDL_INT);
    } else {
      return new DIntGDL(dim, BaseGDL::INDGEN, off, inc);
    }
  }  
  BaseGDL* do_bindgen(dimension dim, DDouble off, DDouble inc) {
    //idl uses a size superior if necessary
    DLong64 max = off + dim.NDimElementsConst() * inc;
    DLong64 min = off;
    if (max < min) {
      min = max;
      max = off;
    }
    if (min < std::numeric_limits<DUInt>::min() || max > std::numeric_limits<DUInt>::max()) {
      DULongGDL* iGen = new DULongGDL(dim, BaseGDL::INDGEN, off, inc);
      return iGen->Convert2(GDL_BYTE);
    } else {
      return new DByteGDL(dim, BaseGDL::INDGEN, off, inc);
    }
  }
  BaseGDL* do_sindgen(dimension dim, DDouble off, DDouble inc) {
    //idl uses a size superior if necessary
    DLong64 max = off + dim.NDimElementsConst() * inc;
    DLong64 min = off;
    if (max < min) {
      min = max;
      max = off;
    }
    if (min < std::numeric_limits<DLong>::min() || max > std::numeric_limits<DLong>::max()) {
      DLong64GDL* iGen = new DLong64GDL(dim, BaseGDL::INDGEN, off, inc);
      return iGen->Convert2(GDL_STRING);
    } else {
      DLongGDL* iGen = new DLongGDL(dim, BaseGDL::INDGEN, off, inc);
      return iGen->Convert2(GDL_STRING);
    }
  }
  

  
  BaseGDL* bindgen(EnvT* e) {
    dimension dim;
    DDouble off = 0, inc = 1;
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    e->AssureDoubleScalarKWIfPresent(0, off);
    e->AssureDoubleScalarKWIfPresent(1, inc);
    return do_bindgen(dim, off, inc);
  }

  BaseGDL* indgen(EnvT* e) {
    dimension dim;
    DDouble off = 0, inc = 1;
    DType type = GDL_INT;

    static int kwIx1 = e->KeywordIx("BYTE");
    if (e->KeywordSet(kwIx1)) {
      type = GDL_BYTE;
    }

    static int kwIx2 = e->KeywordIx("COMPLEX");
    if (e->KeywordSet(kwIx2)) {
      type = GDL_COMPLEX;
    }

    static int kwIx3 = e->KeywordIx("DCOMPLEX");
    if (e->KeywordSet(kwIx3)) {
      type = GDL_COMPLEXDBL;
    }

    static int kwIx4 = e->KeywordIx("DOUBLE");
    if (e->KeywordSet(kwIx4)) {
      type = GDL_DOUBLE;
    }

    static int kwIx5 = e->KeywordIx("FLOAT");
    if (e->KeywordSet(kwIx5)) {
      type = GDL_FLOAT;
    }

    static int kwIx6 = e->KeywordIx("L64");
    if (e->KeywordSet(kwIx6)) {
      type = GDL_LONG64;
    }

    static int kwIx7 = e->KeywordIx("LONG");
    if (e->KeywordSet(kwIx7)) {
      type = GDL_LONG;
    }

    static int kwIx8 = e->KeywordIx("STRING");
    if (e->KeywordSet(kwIx8)) {
      type = GDL_STRING;
    }

    static int kwIx9 = e->KeywordIx("UINT");
    if (e->KeywordSet(kwIx9)) {
      type = GDL_UINT;
    }

    static int kwIx10 = e->KeywordIx("UL64");
    if (e->KeywordSet(kwIx10)) {
      type = GDL_ULONG64;
    }

    static int kwIx11 = e->KeywordIx("ULONG");
    if (e->KeywordSet(kwIx11)) {
      type = GDL_ULONG;
    }

    // Seeing if the user passed in a TYPE code
    static int kwIx12 = e->KeywordIx("TYPE");
    if (e->KeywordPresent(kwIx12)) {
      DLong temp_long;
      e->AssureLongScalarKW(kwIx12, temp_long);
      type = static_cast<DType> (temp_long);
    }

    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    e->AssureDoubleScalarKWIfPresent(0, off);
    e->AssureDoubleScalarKWIfPresent(1, inc);

    switch (type) {
    case GDL_INT: return do_indgen(dim, off, inc);
    case GDL_BYTE: return do_bindgen(dim,off,inc);
    case GDL_COMPLEX: return new DComplexGDL(dim, BaseGDL::INDGEN, off, inc);
    case GDL_COMPLEXDBL: return new DComplexDblGDL(dim, BaseGDL::INDGEN, off, inc);
    case GDL_DOUBLE: return new DDoubleGDL(dim, BaseGDL::INDGEN, off, inc);
    case GDL_FLOAT: return new DFloatGDL(dim, BaseGDL::INDGEN, off, inc);
    case GDL_LONG64: return new DLong64GDL(dim, BaseGDL::INDGEN, off, inc);
    case GDL_LONG: return do_lindgen(dim, off, inc);
    case GDL_STRING: return do_sindgen(dim, off, inc);
    case GDL_UINT: return do_uindgen(dim,off,inc);
    case GDL_ULONG64: return new DULong64GDL(dim, BaseGDL::INDGEN, off, inc);
    case GDL_ULONG: return new DULongGDL(dim, BaseGDL::INDGEN, off, inc);
    default:
      e->Throw("Invalid type code specified.");
      break;
    }
    assert(false);
    return NULL;
  }

  BaseGDL* uindgen(EnvT* e) {
    dimension dim;
    DDouble off = 0, inc = 1;
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    e->AssureDoubleScalarKWIfPresent(0, off);
    e->AssureDoubleScalarKWIfPresent(1, inc);
    return do_uindgen(dim,off,inc);
  }

  BaseGDL* sindgen(EnvT* e) {
    dimension dim;
    DDouble off = 0, inc = 1;
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    e->AssureDoubleScalarKWIfPresent(0, off);
    e->AssureDoubleScalarKWIfPresent(1, inc);
    return do_sindgen(dim, off, inc);
  }

  BaseGDL* lindgen(EnvT* e) {
    dimension dim;
    DDouble off = 0, inc = 1;
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    e->AssureDoubleScalarKWIfPresent(0, off);
    e->AssureDoubleScalarKWIfPresent(1, inc);
    return do_lindgen(dim, off, inc);
  }

  BaseGDL* ulindgen(EnvT* e) {
    dimension dim;
    DDouble off = 0, inc = 1;
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    e->AssureDoubleScalarKWIfPresent(0, off);
    e->AssureDoubleScalarKWIfPresent(1, inc);
    return new DULongGDL(dim, BaseGDL::INDGEN, off, inc);
  }

  BaseGDL* l64indgen(EnvT* e) {
    dimension dim;
    DDouble off = 0, inc = 1;
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    e->AssureDoubleScalarKWIfPresent(0, off);
    e->AssureDoubleScalarKWIfPresent(1, inc);
    return new DLong64GDL(dim, BaseGDL::INDGEN, off, inc);
  }

  BaseGDL* ul64indgen(EnvT* e) {
    dimension dim;
    DDouble off = 0, inc = 1;
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    e->AssureDoubleScalarKWIfPresent(0, off);
    e->AssureDoubleScalarKWIfPresent(1, inc);
    return new DULong64GDL(dim, BaseGDL::INDGEN, off, inc);
  }

  BaseGDL* findgen(EnvT* e) {
    dimension dim;
    DDouble off = 0, inc = 1;
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    e->AssureDoubleScalarKWIfPresent(0, off);
    e->AssureDoubleScalarKWIfPresent(1, inc);
    return new DFloatGDL(dim, BaseGDL::INDGEN, off, inc);
  }

  BaseGDL* dindgen(EnvT* e) {
    dimension dim;
    DDouble off = 0, inc = 1;
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    e->AssureDoubleScalarKWIfPresent(0, off);
    e->AssureDoubleScalarKWIfPresent(1, inc);
    return new DDoubleGDL(dim, BaseGDL::INDGEN, off, inc);
  }

  BaseGDL* cindgen(EnvT* e) {
    dimension dim;
    DDouble off = 0, inc = 1;
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    e->AssureDoubleScalarKWIfPresent(0, off);
    e->AssureDoubleScalarKWIfPresent(1, inc);
    return new DComplexGDL(dim, BaseGDL::INDGEN, off, inc);
  }

  BaseGDL* dcindgen(EnvT* e) {
    dimension dim;
    DDouble off = 0, inc = 1;
    arr(e, dim);
    if (dim[0] == 0)
      throw GDLException("Array dimensions must be greater than 0");

    e->AssureDoubleScalarKWIfPresent(0, off);
    e->AssureDoubleScalarKWIfPresent(1, inc);
    return new DComplexDblGDL(dim, BaseGDL::INDGEN, off, inc);
  }

  // only called from CALL_FUNCTION
  // otherwise done directly in FCALL_LIB_N_ELEMENTSNode::Eval();
  // (but must be defined anyway for LibInit() for correct parametrization)
  // N_ELEMENTS is special because on error it just returns 0L
  // (the error is just caught and dropped)

  BaseGDL* n_elements(EnvT* e) {
    SizeT nParam = e->NParam(1);

    BaseGDL* p0 = e->GetPar(0);

    if (p0 == NULL)
      return new DLongGDL(0);
    if (p0->IsAssoc())
      return new DLongGDL(1);
    if (p0->Type() == GDL_OBJ) {
      DStructGDL* s = GetObjStruct(p0, e);
      if (s->Desc()->IsParent("LIST"))
        return new DLongGDL(LIST_count(s));
      else
        if (s->Desc()->IsParent("HASH"))
        return new DLongGDL(HASH_count(s));
    }
    if (p0->N_Elements() > 2147483647UL)
      return new DLong64GDL(p0->N_Elements());
    else
      return new DLongGDL(p0->N_Elements());
  }

  // GD Rewrote complex_fun_template_twopar for gain speed > 10.
  // compiler optimization, including openmp inner loops, depends terribly on the knowledge at the compilation time
  // of the exact nature of every value --- typenames do not help if they do not quickly resolve to known PODs.
  // the following construction has speeds on par with IDL's C . Note the test to avoid completely the openmp loop,
  // which seems to gain some time (?) and the use of auto and decltype() in std::complex.

  template< typename TypOutGDL, typename TypInGDL>
  BaseGDL* complex_fun_template_twopar(EnvT* e) {
    TypInGDL* re = e->GetParAs<TypInGDL>(0);
    TypInGDL* im = e->GetParAs<TypInGDL>(1);
    auto t = (*re)[0]; //a Float or Double
    if (re->Rank() == 0) {
      TypOutGDL* res = new TypOutGDL(im->Dim(), BaseGDL::NOZERO);
      SizeT nE = im->N_Elements();
      if ((GDL_NTHREADS=parallelize( nE))==1) {
        for (SizeT i = 0; i < nE; i++) (*res)[i] = std::complex<decltype(t)>((*re)[0], (*im)[i]);
      } else {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) 
          for (OMPInt i = 0; i < nE; ++i) (*res)[i] = std::complex<decltype(t)>((*re)[0], (*im)[i]);
      }
      return res;
    } else if (im->Rank() == 0) {
      TypOutGDL* res = new TypOutGDL(re->Dim(), BaseGDL::NOZERO);
      SizeT nE = re->N_Elements();
      if ((GDL_NTHREADS=parallelize( nE))==1) {
        for (SizeT i = 0; i < nE; i++) (*res)[i] = std::complex<decltype(t)>((*re)[i], (*im)[0]);
      } else {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
          for (OMPInt i = 0; i < nE; ++i) (*res)[i] = std::complex<decltype(t)>((*re)[i], (*im)[0]);
      }
      return res;
    } else if (re->N_Elements() >= im->N_Elements()) {
      TypOutGDL* res = new TypOutGDL(im->Dim(), BaseGDL::NOZERO);
      SizeT nE = im->N_Elements();
      if ((GDL_NTHREADS=parallelize( nE))==1) {
        for (SizeT i = 0; i < nE; i++) (*res)[i] = std::complex<decltype(t)>((*re)[i], (*im)[i]);
      } else {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) 
          for (OMPInt i = 0; i < nE; ++i) (*res)[i] = std::complex<decltype(t)>((*re)[i], (*im)[i]);
      }
      return res;
    } else {
      TypOutGDL* res = new TypOutGDL(re->Dim(), BaseGDL::NOZERO);
      SizeT nE = re->N_Elements();
      if ((GDL_NTHREADS=parallelize( nE))==1) {
        for (SizeT i = 0; i < nE; i++) (*res)[i] = std::complex<decltype(t)>((*re)[i], (*im)[i]);
      } else {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
          for (OMPInt i = 0; i < nE; ++i) (*res)[i] = std::complex<decltype(t)>((*re)[i], (*im)[i]);
      }
      return res;
    }
  }

  template< class TargetClass>
  BaseGDL* type_fun(EnvT* e) { //nParam > 1
    SizeT nParam = e->NParam(1);
    BaseGDL* p0 = e->GetNumericParDefined(0);

    // GDL_BYTE( expr, offs, dim1,..,dim8)
    DLong offs;
    e->AssureLongScalarPar(1, offs);

    dimension dim;

    if (nParam > 2) arr(e, dim, 2);

    TargetClass* res = new TargetClass(dim, BaseGDL::NOZERO);

    SizeT nByteCreate = res->NBytes(); // net size of new data

    SizeT nByteSource = p0->NBytes(); // net size of src

    if (offs < 0 || (offs + nByteCreate) > nByteSource) {
      GDLDelete(res);
      e->Throw("Specified offset to"
        " expression is out of range: " + e->GetParString(0));
    }

    //*** POSSIBLE ERROR because of alignment here -- probably no?
    void* srcAddr = static_cast<void*> (static_cast<char*> (p0->DataAddr()) +
      offs);
    void* dstAddr = static_cast<void*> (&(*res)[0]);
    memcpy(dstAddr, srcAddr, nByteCreate);

    return res;
  }

  template< class TargetClass>
  BaseGDL* type_fun_single(EnvT* e) { //nParam=1
    BaseGDL* p0 = e->GetParDefined(0);

    assert(dynamic_cast<EnvUDT*> (e->Caller()) != NULL);

    // type_fun( expr) just convert
    if (static_cast<EnvUDT*> (e->Caller())->GetIOError() != NULL)
      return p0->Convert2(TargetClass::t, BaseGDL::COPY_THROWIOERROR);
      // SA: see tracker item no. 3151760
    else if (TargetClass::t == p0->Type() && e->GlobalPar(0))
      // HERE THE INPUT VARIABLE IS RETURNED
    {
      e->SetPtrToReturnValue(&e->GetPar(0));
      return p0;
    } else
      return p0->Convert2(TargetClass::t, BaseGDL::COPY);
    throw;
  }

  BaseGDL* byte_fun(EnvT* e) {
    if (e->NParam() == 1) return type_fun_single<DByteGDL>(e);
    return type_fun<DByteGDL>(e);
  }

  BaseGDL* int_fun(EnvT* e) //not registered, use FIX instead.
  {
    if (e->NParam() == 1) return type_fun_single<DIntGDL>(e);
    return type_fun<DIntGDL>(e);
  }

  BaseGDL* uint_fun(EnvT* e) {
    if (e->NParam() == 1) return type_fun_single<DUIntGDL>(e);
    return type_fun<DUIntGDL>(e);
  }

  BaseGDL* long_fun(EnvT* e) {
    if (e->NParam() == 1) return type_fun_single<DLongGDL>(e);
    return type_fun<DLongGDL>(e);
  }

  BaseGDL* ulong_fun(EnvT* e) {
    if (e->NParam() == 1) return type_fun_single<DULongGDL>(e);
    return type_fun<DULongGDL>(e);
  }

  BaseGDL* long64_fun(EnvT* e) {
    if (e->NParam() == 1) return type_fun_single<DLong64GDL>(e);
    return type_fun<DLong64GDL>(e);
  }

  BaseGDL* ulong64_fun(EnvT* e) {
    if (e->NParam() == 1) return type_fun_single<DULong64GDL>(e);
    return type_fun<DULong64GDL>(e);
  }

  BaseGDL* float_fun(EnvT* e) {
    if (e->NParam() == 1) return type_fun_single<DFloatGDL>(e);
    return type_fun<DFloatGDL>(e);
  }

  BaseGDL* double_fun(EnvT* e) {
    if (e->NParam() == 1) return type_fun_single<DDoubleGDL>(e);
    return type_fun<DDoubleGDL>(e);
  }

  BaseGDL* complex_fun(EnvT* e) {
    SizeT nParam = e->NParam(1);
    static int doubleIx = e->KeywordIx("DOUBLE");
    bool noDouble = (!e->KeywordSet(doubleIx));
    if (noDouble) {
      if (nParam == 1) return type_fun_single<DComplexGDL>(e);
      if (nParam == 2) return complex_fun_template_twopar< DComplexGDL, DFloatGDL>(e);
      return type_fun<DComplexGDL>(e);
    } else {
      if (nParam == 1) return type_fun_single<DComplexDblGDL>(e);
      if (nParam == 2) return complex_fun_template_twopar< DComplexDblGDL, DDoubleGDL>(e);
      return type_fun<DComplexDblGDL>(e);
    }
  }

  BaseGDL* dcomplex_fun(EnvT* e) {
    SizeT nParam = e->NParam(1);
    if (nParam == 1) return type_fun_single<DComplexDblGDL>(e);
    if (nParam == 2) return complex_fun_template_twopar< DComplexDblGDL, DDoubleGDL>(e);
    return type_fun<DComplexDblGDL>(e);
  }
  // STRING function behaves different

  BaseGDL* string_fun(EnvT* e) {
    SizeT nParam = e->NParam();

    if (nParam == 0)
      e->Throw("Incorrect number of arguments.");

    // AC 2016/02/12 we check now here if params are defined to avoid future problems
    // print, string(kk, 12, ee) said "ee" undefined because of VMS hack (should say kk undefined before !)
    // print, string(kk, 12, ee, format='()') did not complains
    //
    for (SizeT i = 0; i < nParam; ++i)
      BaseGDL * p = e->GetParDefined(i);
    static int printKeyIx = e->KeywordIx("PRINT");
    bool printKey = e->KeywordSet(printKeyIx);
    int parOffset = 0;

    // SA: handling special VMS-compatibility syntax, e.g.: string(1,'$(F)')
    //     (if nor FORMAT neither PRINT defined, >1 parameter, last param is scalar string
    //     which begins with "$(" or "(" but is not "()" then last param [minus "$"] is treated as FORMAT)
    bool vmshack = false;
    if (!printKey && (e->GetKW(0) == NULL) && nParam > 1) {
      vmshack = true;
      BaseGDL* par = e->GetParDefined(nParam - 1);
      if (par->Type() == GDL_STRING && par->Scalar()) {
        int dollar = (*static_cast<DStringGDL*> (par))[0].compare(0, 2, "$(");
        if (dollar == 0 || ((*static_cast<DStringGDL*> (par))[0].compare(0, 1, "(") == 0 && (*static_cast<DStringGDL*> (par))[0] != "()")) {
          e->SetKeyword("FORMAT", new DStringGDL(
            (*static_cast<DStringGDL*> (par))[0].c_str() + (dollar == 0 ? 1 : 0)
            ));
        }
      }
    }

    static int formatIx = e->KeywordIx("FORMAT");
    BaseGDL* format_kw = e->GetKW(formatIx);
    bool formatKey = format_kw != NULL;

    if (formatKey && format_kw->Type() == GDL_STRING && (*static_cast<DStringGDL*> (format_kw))[0] == "") formatKey = false;

    if (printKey || formatKey) // PRINT or FORMAT
    {
      stringstream os;

      SizeT width = 0;
      if (printKey) // otherwise: FORMAT -> width is ignored
      {
        // for /PRINT always a terminal width of 80 is assumed
        width = 80; //TermWidth();
      }

      if (vmshack) {
        parOffset = 1;
        e->ShiftParNumbering(1);
      }
      print_os(&os, e, parOffset, width);
      if (vmshack) {
        e->ShiftParNumbering(-1);
      }

      vector<DString> buf;
      while (os.good()) {
        string line;
        getline(os, line);
        if (!line.empty()) buf.push_back(line); //should save the day for the formats with '$' at end.
      }

      SizeT bufSize = buf.size();
      if (bufSize == 0) return new DStringGDL("");

      if (bufSize > 1) {
        DStringGDL* retVal =
          new DStringGDL(dimension(bufSize), BaseGDL::NOZERO);

        for (SizeT i = 0; i < bufSize; ++i)
          (*retVal)[ i] = buf[ i];

        return retVal;
      } else
        return new DStringGDL(buf[0]);
    } else {
      if (nParam == 1) // nParam == 1 -> conversion
      {
        BaseGDL* p0 = e->GetParDefined(0);
        // SA: see tracker item no. 3151760

        // HERE INPUT VARIABLE IS RETURNED
        if (p0->Type() == GDL_STRING && e->GlobalPar(0)) {
          e->SetPtrToReturnValue(&e->GetPar(0));
          return p0;
        }
        return p0->Convert2(GDL_STRING, BaseGDL::COPY);
      } else // concatenation
      {
        DString s;
        for (SizeT i = 0; i < nParam; ++i) {
          BaseGDL* p = e->GetParDefined(i);
          DStringGDL* sP = static_cast<DStringGDL*>
            (p->Convert2(GDL_STRING, BaseGDL::COPY_BYTE_AS_INT));

          SizeT nEl = sP->N_Elements();
          for (SizeT e = 0; e < nEl; ++e)
            s += (*sP)[ e];
          GDLDelete(sP);
        }
        // IDL here breaks the string into tty-width substrings
        return new DStringGDL(s);
      }
    }
  }

  //Simplified 'string' function to write out a string even for a structure, without the blanks and '{}' pretties usually present.
  BaseGDL* gdl_tostring_fun(EnvT* e) {
	SizeT nParam = e->NParam(1);
	static int formatIx = e->KeywordIx("FORMAT");
	BaseGDL* format_kw = e->GetKW(formatIx);
	bool formatKey = format_kw != NULL;

	if (formatKey && format_kw->Type() == GDL_STRING && (*static_cast<DStringGDL*> (format_kw))[0] == "") formatKey = false;
	stringstream os;
	print_os(&os, e, 0, 0);
	vector<DString> buf;
	while (os.good()) {
	  string line;
	  getline(os, line);
	  if (!line.empty()) buf.push_back(line); //should save the day for the formats with '$' at end.
	}

	SizeT bufSize = buf.size();
	if (bufSize == 0) return new DStringGDL("");

	if (bufSize > 1) {
	  DStringGDL* retVal =
		new DStringGDL(dimension(bufSize), BaseGDL::NOZERO);

	  for (SizeT i = 0; i < bufSize; ++i)
		(*retVal)[ i] = buf[ i];

	  return retVal;
	} else
	  return new DStringGDL(buf[0]);
  }

  BaseGDL* fix_fun(EnvT* e) {
    
    SizeT np = e->NParam(1);
    BaseGDL* arg0 = e->GetPar(0);

    static int PRINTIX = e->KeywordIx("PRINT");
    if (arg0 == NULL) e->Throw("Variable is undefined: "+ e->GetParString(0)); 
    
    // managing few basic cases we don't have to process later

    if ((np > 1) && (arg0->Type() == GDL_STRING))
      e->Throw("String expression not allowed in this context:" + e->GetParString(0));
    
    if (arg0->Type() == GDL_STRUCT) e->Throw("Struct expression not allowed in this context: "+ e->GetParString(0));
    if (arg0->Type() == GDL_PTR) e->Throw("Pointer expression not allowed in this context: "+ e->GetParString(0));
    if (arg0->Type() == GDL_OBJ) e->Throw("Object reference expression not allowed in this context: "+ e->GetParString(0));

    
    DIntGDL* type = e->IfDefGetKWAs<DIntGDL>(0); //"TYPE" keyword

    int typ = 0;
    if (type != NULL) { //see IDL's behaviour.
      typ = (*type)[0];
      if (typ > 15) typ = 0;
      if (typ < 0) typ = 0;
    }
    if (typ > 0) {
      if (typ == GDL_INT) return int_fun(e);
      if (typ == GDL_UINT) return uint_fun(e);
      if (typ == GDL_LONG) return long_fun(e);
      if (typ == GDL_ULONG) return ulong_fun(e);
      if (typ == GDL_LONG64) return long64_fun(e);
      if (typ == GDL_ULONG64) return ulong64_fun(e);
      if (typ == GDL_FLOAT) return float_fun(e);
      if (typ == GDL_DOUBLE) return double_fun(e);
      if (typ == GDL_COMPLEX) { //avoid problem with unexisting keyword "DOUBLE" in FIX's list of kws.
        if (np == 1) return type_fun_single<DComplexGDL>(e);
        return type_fun<DComplexGDL>(e);
      }
      if (typ == GDL_COMPLEXDBL) return dcomplex_fun(e);
      // 2 cases where PRINT has to be taken into account
      if (typ == GDL_BYTE) {
        if (e->KeywordSet(PRINTIX) && e->GetPar(0)->Type() == GDL_STRING) {
          DLong64GDL* temp = static_cast<DLong64GDL*> (e->GetPar(0)->Convert2(GDL_LONG64, BaseGDL::COPY));
          SizeT nEl = temp->N_Elements();
          DByteGDL* ret = new DByteGDL(dimension(nEl),BaseGDL::NOZERO);
          for (SizeT i = 0; i < nEl; ++i) {
            (*ret)[i] = (*temp)[i];
          }
          (static_cast<BaseGDL*> (ret))->SetDim(e->GetPar(0)->Dim());
          GDLDelete(temp);
          return ret;
        } else
          return byte_fun(e);
      }
      if (typ == GDL_STRUCT) e->Throw("Unable to convert variable to type struct.");
      if (typ == GDL_PTR) e->Throw("Unable to convert variable to type pointer.");
      if (typ == GDL_OBJ) e->Throw("Unable to convert variable to type object reference.");

      if (typ == GDL_STRING) {
	if (np >  1) e->Throw("The Offset and Dimension arguments are not allowed when converting to string type.");
	
        // SA: calling GDL_STRING() with correct parameters
        static int stringIx = LibFunIx("STRING");
        //assert(stringIx >= 0);

        EnvT* newEnv = new EnvT(e, libFunList[stringIx], NULL);

        Guard<EnvT> guard(newEnv);

        BaseGDL* par0 = e->GetPar(0)->Dup();
        newEnv->SetNextPar(&par0);

	//        newEnv->SetNextPar(e->GetPar(0)); // pass as global

        if (e->KeywordSet(PRINTIX) && e->GetPar(0)->Type() == GDL_BYTE) {
          newEnv->SetKeyword("PRINT", new DIntGDL(1));
        }

        return static_cast<DLibFun*> (newEnv->GetPro())->Fun()(newEnv);
      }
    }
    return int_fun(e);
  }
// LAMBDAS
static  std::map<unsigned int, int> lambdaFunMemory;
static  std::map<unsigned int, int> lambdaProMemory;
  
//deemed dangerous, but should be enough to uniquely identify if 2 lambdas are the same  
unsigned int JSHash(const std::string& str)
 {
      unsigned int hash = 1315423911;

      for(std::size_t i = 0; i < str.length(); i++)
      {
          hash ^= ((hash << 5) + str[i] + (hash >> 2));
      }

      return (hash & 0x7FFFFFFF);
 }

  BaseGDL* lambda_fun(EnvT* e) {
    static const std::string EOL("\n");
    static int lambdanum=1;
    DStringGDL* GDLexpr = e->GetParAs<DStringGDL>(0);
    DString expr=(*GDLexpr)[0];
    unsigned int hash=JSHash(expr);
    std::map<unsigned int,int>::iterator it;
    it = lambdaFunMemory.find(hash);
    if (it != lambdaFunMemory.end()) return new DStringGDL("IDL$LAMBDAF"+i2s((*it).second));

    size_t pos=expr.find(":",0);
    if (pos==std::string::npos) e->Throw("Code must be of the form \"arg1,arg2,... : statement\"");
    std::string arguments=expr.substr(0,pos);
    string lambdaFunName="IDL$LAMBDAF"+i2s(lambdanum);
    std::string functionText;
    functionText+="FUNCTION ";
    functionText+=lambdaFunName;
    functionText+=",";
    functionText+=arguments;
    functionText+=EOL;
    functionText+="COMPILE_OPT IDL2, hidden\nRETURN,";
    functionText+=expr.substr(pos+1);
    functionText+=EOL;
    functionText+="END";
    bool ok=GDLInterpreter::CompileFile(functionText,"", false, true);
    if (!ok) e->Throw("Syntax error in code.");

    lambdaFunMemory.insert(std::pair<unsigned int,int>(hash,lambdanum));
    lambdanum++;
    return new DStringGDL(lambdaFunName);
  }
  
   BaseGDL* lambda_pro(EnvT* e) {
    static const std::string EOL("\n");
    static int lambdanum=1;
    DStringGDL* GDLexpr = e->GetParAs<DStringGDL>(0);
    DString expr=(*GDLexpr)[0];
    unsigned int hash=JSHash(expr);
    std::map<unsigned int,int>::iterator it;
    it = lambdaProMemory.find(hash);
    if (it != lambdaProMemory.end()) return new DStringGDL("IDL$LAMBDAP"+i2s((*it).second));

    size_t pos=expr.find(":",0);
    if (pos==std::string::npos) e->Throw("Code must be of the form \"arg1,arg2,... : statement\"");
    std::string arguments=expr.substr(0,pos);
    string lambdaProName="IDL$LAMBDAP"+i2s(lambdanum);
    std::string proText;
    proText+="PRO ";
    proText+=lambdaProName;
    proText+=",";
    proText+=arguments;
    proText+=EOL;
    proText+="COMPILE_OPT IDL2, hidden";
    proText+=EOL;
    proText+=expr.substr(pos+1);
    proText+=EOL;
    proText+="END";
    bool ok=GDLInterpreter::CompileFile(proText,"", false, true);
    if (!ok) e->Throw("Syntax error in code.");
    
    lambdaProMemory.insert(std::pair<unsigned int,int>(hash,lambdanum));
    lambdanum++;
    return new DStringGDL(lambdaProName);
  }
   
  BaseGDL* call_function(EnvT* e) {
    int nParam = e->NParam();
    if (nParam == 0)
      e->Throw("No function specified.");

    DString callF;
    e->AssureScalarPar<DStringGDL>(0, callF);

    // this is a function name -> convert to UPPERCASE
    callF = StrUpCase(callF);

    // first search library functions
    int funIx = LibFunIx(callF);
    if (funIx != -1) {
      //  e->PushNewEnv( libFunList[ funIx], 1);
      // make the call
      //  EnvT* newEnv = static_cast<EnvT*>(e->Interpreter()->CallStack().back());

      // handle direct call functions
      if (libFunList[ funIx]->DirectCall()) {
        BaseGDL* directCallParameter = e->GetParDefined(1);
        BaseGDL* res =
          static_cast<DLibFunDirect*> (libFunList[ funIx])->FunDirect()(directCallParameter, true /*isReference*/);
        return res;
      } else {
        EnvT* newEnv = e->NewEnv(libFunList[ funIx], 1);
        Guard<EnvT> guard(newEnv);
        BaseGDL* res = static_cast<DLibFun*> (newEnv->GetPro())->Fun()(newEnv);
        e->SetPtrToReturnValue(newEnv->GetPtrToReturnValue());
        return res;
      }
    } else {
      // no direct call here

      funIx = GDLInterpreter::GetFunIx(callF); //throws if absent

      StackGuard<EnvStackT> guard(e->Interpreter()->CallStack());

      EnvUDT* newEnv = e->PushNewEnvUD(funList[ funIx], 1);

      // make the call
      //  EnvUDT* newEnv = static_cast<EnvUDT*>(e->Interpreter()->CallStack().back());
      //GD: changed LRFUNCTION to RFUNCTION and removed e->SetPtrToReturnValue() below.
      //this solved bug #706
      newEnv->SetCallContext(EnvUDT::RFUNCTION);
      BaseGDL* res = e->Interpreter()->call_fun(static_cast<DSubUD*> (newEnv->GetPro())->GetTree());
      //GD: removed   e->SetPtrToReturnValue( newEnv->GetPtrToReturnValue());
      //  BaseGDL* ppp = res->Dup();
      //  cout << " res = " << res << "  p to res = " << newEnv->GetPtrToReturnValue() << endl;
      return res;
    }
  }

  BaseGDL* call_method_function(EnvT* e) {
    int nParam = e->NParam();
    if (nParam < 2)
      e->Throw("Name and object reference must be specified.");

    DString callP;
    e->AssureScalarPar<DStringGDL>(0, callP);

    // this is a procedure name -> convert to UPPERCASE
    callP = StrUpCase(callP);

    DStructGDL* oStruct = e->GetObjectPar(1);

    DFun* method = oStruct->Desc()->GetFun(callP);

    if (method == NULL)
      e->Throw("Method not found: " + callP);

    StackGuard<EnvStackT> guard(e->Interpreter()->CallStack());

    EnvUDT* newEnv = e->PushNewEnvUD(method, 2, (DObjGDL**) & e->GetPar(1));

    // make the call
    //     return e->Interpreter()->call_fun( method->GetTree());
    newEnv->SetCallContext(EnvUDT::LRFUNCTION);
    BaseGDL* res = e->Interpreter()->call_fun(method->GetTree());
    e->SetPtrToReturnValue(newEnv->GetPtrToReturnValue());
    return res;
  }

  static void set_execute_compile_error(DLong code, const DString& detail) {
    const bool syntax = code == GDLException::BAD_SYNTAX;
    const DString message = syntax ? "Syntax error." : detail;
    DStructGDL* state = SysVar::Error_State();
    state->InitTag("NAME", DStringGDL(syntax ? "IDL_M_BADSYNTAX" : "IDL_M_FAILURE"));
    state->InitTag("BLOCK", DStringGDL("IDL_MBLK_CORE"));
    state->InitTag("CODE", DLongGDL(code));
    state->InitTag("MSG", DStringGDL(message));
    state->InitTag("SYS_CODE", DLongGDL(dimension(2), BaseGDL::ZERO));
    state->InitTag("SYS_CODE_TYPE", DStringGDL(""));
    state->InitTag("SYS_MSG", DStringGDL(""));
    SysVar::SetErrError(code);
    SysVar::SetErr_String(message);
  }

  BaseGDL* execute_fun(EnvT* e) {
    int nParam = e->NParam(1);

    bool compileFlags = false;
    if (nParam >= 2) {
      BaseGDL* p1 = e->GetParDefined(1);

      if (!p1->Scalar())
        e->Throw("Expression must be scalar in this context: " +
        e->GetParString(1));

      // we do not enforce the case of Implied Print, then only 2 states
      compileFlags = p1->LogTrue();
    }

    bool quietExecution = false;
    if (nParam == 3) {
      BaseGDL* p2 = e->GetParDefined(2);

      if (!p2->Scalar())
        e->Throw("Expression must be scalar in this context: " +
        e->GetParString(2));

      quietExecution = p2->LogTrue();
      Warning("The QuietExecution argument of execute() is not yet supported by GDL.");
    }

    if (e->GetParDefined(0)->Rank() != 0)
      e->Throw("Expression must be scalar in this context: " + e->GetParString(0));

    DString line;
    e->AssureScalarPar<DStringGDL>(0, line);

    // remove current environment (own one)
    assert(dynamic_cast<EnvUDT*> (e->Caller()) != NULL);
    EnvUDT* caller = static_cast<EnvUDT*> (e->Caller());
    //     e->Interpreter()->CallStack().pop_back();

    // wrong: e is guarded, do not delete it here
    //  delete e;

    istringstream istr(line + "\n");

    RefDNode theAST;
    try {
      GDLLexer lexer(istr, "", caller->CompileOpt());
      GDLParser& parser = lexer.Parser();

      parser.interactive();

      theAST = parser.getAST();
    }    catch (GDLException& ex) {
      set_execute_compile_error(ex.ErrorCode(), ex.toString());
      if (!compileFlags) GDLInterpreter::ReportCompileError(ex);
      return new DIntGDL(0);
    }    catch (ANTLRException& ex) {
      set_execute_compile_error(-1, ex.getMessage());
      if (!compileFlags) cerr << "EXECUTE: Lexer/Parser exception: " <<
        ex.getMessage() << endl;
      return new DIntGDL(0);
    }

    if (theAST == NULL) return new DIntGDL(1);

    RefDNode trAST;
    try {
      GDLTreeParser treeParser(caller);

      treeParser.interactive(theAST);

      trAST = treeParser.getAST();
    }    catch (GDLException& ex) {
      set_execute_compile_error(ex.ErrorCode(), ex.toString());
      if (!compileFlags) GDLInterpreter::ReportCompileError(ex);
      return new DIntGDL(0);
    } catch (ANTLRException& ex) {
      set_execute_compile_error(-1, ex.getMessage());
      if (!compileFlags) cerr << "EXECUTE: Compiler exception: " <<
        ex.getMessage() << endl;
      return new DIntGDL(0);
    }

    if (trAST == NULL) return new DIntGDL(1);

    int nForLoopsIn = caller->NForLoops();
    try {
      ProgNodeP progAST = ProgNode::NewProgNode(trAST);
      Guard< ProgNode> progAST_guard(progAST);

      int nForLoops = ProgNode::NumberForLoops(progAST, nForLoopsIn);
      caller->ResizeForLoops(nForLoops);

      progAST->setLine(e->GetLineNumber());

      // AC 2016-02-26 : bug report #692 always verbose in EXECUTE()
      // Do we have a way not to *always* issue a message here
      // in case of problem ???
      RetCode retCode = caller->Interpreter()->execute(progAST);

      caller->ResizeForLoops(nForLoopsIn);

      if (retCode == RC_OK)
        return new DIntGDL(1);
      else
        return new DIntGDL(0);
    }    catch (GDLException& ex) {
      caller->ResizeForLoops(nForLoopsIn);
      // are we throwing to target environment?
      //      if( ex.GetTargetEnv() == NULL)
      if (!compileFlags) cerr << "EXECUTE: " <<
        ex.getMessage() << endl;
      return new DIntGDL(0);
    }    catch (ANTLRException& ex) {
      caller->ResizeForLoops(nForLoopsIn);

      if (!compileFlags) cerr << "EXECUTE: Interpreter exception: " <<
        ex.getMessage() << endl;
      return new DIntGDL(0);
    }

    return new DIntGDL(0); // control flow cannot reach here - compiler shut up
  }

  BaseGDL* assoc(EnvT* e) {
    SizeT nParam = e->NParam(2);

    DLong lun;
    e->AssureLongScalarPar(0, lun);

    bool stdLun = check_lun(e, lun);
    if (stdLun)
      e->Throw("File unit does not allow"
      " this operation. Unit: " + i2s(lun));

    DLong offset = 0;
    if (nParam >= 3) e->AssureLongScalarPar(2, offset);

    BaseGDL* arr = e->GetParDefined(1);

    if (arr->StrictScalar())
      e->Throw("Scalar variable not allowed in this"
      " context: " + e->GetParString(1));

    return arr->AssocVar(lun, offset);
  }

  // gdl_ naming because of weired namespace problem in MSVC

  BaseGDL* gdl_logical_and(EnvT* e) {
    SizeT nParam = e->NParam();
    if (nParam != 2)
      e->Throw(
      "Incorrect number of arguments.");

    BaseGDL* e1 = e->GetParDefined(0); //, "LOGICAL_AND");
    BaseGDL* e2 = e->GetParDefined(1); //, "LOGICAL_AND");

    ULong nEl1 = e1->N_Elements();
    ULong nEl2 = e2->N_Elements();

    Data_<SpDByte>* res;

    if (e1->Scalar()) {
      if (e1->LogTrue(0)) {
        res = new Data_<SpDByte>(e2->Dim(), BaseGDL::NOZERO);
        if ((GDL_NTHREADS=parallelize( nEl2))==1) {
          for (SizeT i = 0; i < nEl2; i++) (*res)[i] = e2->LogTrue(i) ? 1 : 0;

        } else {
          TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
            for (OMPInt i = 0; i < nEl2; i++) (*res)[i] = e2->LogTrue(i) ? 1 : 0;
        }
      } else {
        return new Data_<SpDByte>(e2->Dim());
      }
    } else if (e2->Scalar()) {
      if (e2->LogTrue(0)) {
        res = new Data_<SpDByte>(e1->Dim(), BaseGDL::NOZERO);
        if ((GDL_NTHREADS=parallelize( nEl1))==1) {
          for (SizeT i = 0; i < nEl1; i++) (*res)[i] = e1->LogTrue(i) ? 1 : 0;
        } else {
          TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
            for (OMPInt i = 0; i < nEl1; i++) (*res)[i] = e1->LogTrue(i) ? 1 : 0;
        }
      } else {
        return new Data_<SpDByte>(e1->Dim());
      }
    } else if (nEl2 <= nEl1) {
      res = new Data_<SpDByte>(e2->Dim(), BaseGDL::NOZERO);
      if ((GDL_NTHREADS=parallelize( nEl2))==1) {
        for (SizeT i = 0; i < nEl2; i++) (*res)[i] = (e1->LogTrue(i) && e2->LogTrue(i)) ? 1 : 0;
      } else {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
          for (OMPInt i = 0; i < nEl2; i++) (*res)[i] = (e1->LogTrue(i) && e2->LogTrue(i)) ? 1 : 0;
      }
    } else // ( nEl2 > nEl1)
    {
      res = new Data_<SpDByte>(e1->Dim(), BaseGDL::NOZERO);
      if ((GDL_NTHREADS=parallelize( nEl1))==1) {
        for (SizeT i = 0; i < nEl1; i++) (*res)[i] = (e1->LogTrue(i) && e2->LogTrue(i)) ? 1 : 0;
      } else {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
          for (OMPInt i = 0; i < nEl1; i++) (*res)[i] = (e1->LogTrue(i) && e2->LogTrue(i)) ? 1 : 0;
      }
    }
    return res;
  }

  // gdl_ naming because of weired namespace problem in MSVC

  BaseGDL* gdl_logical_or(EnvT* e) {
    SizeT nParam = e->NParam();
    if (nParam != 2)
      e->Throw(
      "Incorrect number of arguments.");

    BaseGDL* e1 = e->GetParDefined(0); //, "LOGICAL_OR");
    BaseGDL* e2 = e->GetParDefined(1); //, "LOGICAL_OR");

    ULong nEl1 = e1->N_Elements();
    ULong nEl2 = e2->N_Elements();

    Data_<SpDByte>* res;

    if (e1->Scalar()) {
      res = new Data_<SpDByte>(e2->Dim(), BaseGDL::NOZERO);
      if (e1->LogTrue(0)) {
        if ((GDL_NTHREADS=parallelize( nEl2))==1) {
          for (SizeT i = 0; i < nEl2; i++) (*res)[i] = 1;
        } else {
          TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
            for (OMPInt i = 0; i < nEl2; i++) (*res)[i] = 1;
        }
      } else {
        if ((GDL_NTHREADS=parallelize( nEl2))==1) {
          for (SizeT i = 0; i < nEl2; i++) (*res)[i] = e2->LogTrue(i) ? 1 : 0;
        } else {
          TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
            for (OMPInt i = 0; i < nEl2; i++) (*res)[i] = e2->LogTrue(i) ? 1 : 0;
        }
      }
    } else if (e2->Scalar()) {
      res = new Data_<SpDByte>(e1->Dim(), BaseGDL::NOZERO);
      if (e2->LogTrue(0)) {
        if ((GDL_NTHREADS=parallelize( nEl1))==1) {
          for (SizeT i = 0; i < nEl1; i++) (*res)[i] = 1;
        } else {
          TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
            for (OMPInt i = 0; i < nEl1; i++) (*res)[i] = 1;
        }
      } else {
        if ((GDL_NTHREADS=parallelize( nEl1))==1) {
          for (SizeT i = 0; i < nEl1; i++) (*res)[i] = e1->LogTrue(i) ? 1 : 0;
        } else {
          TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
            for (OMPInt i = 0; i < nEl1; i++) (*res)[i] = e1->LogTrue(i) ? 1 : 0;
        }
      }
    } else if (nEl2 < nEl1) {
      res = new Data_<SpDByte>(e2->Dim(), BaseGDL::NOZERO);
      if ((GDL_NTHREADS=parallelize( nEl2))==1) {
        for (SizeT i = 0; i < nEl2; i++) (*res)[i] = (e1->LogTrue(i) || e2->LogTrue(i)) ? 1 : 0;
      } else {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
          for (OMPInt i = 0; i < nEl2; i++) (*res)[i] = (e1->LogTrue(i) || e2->LogTrue(i)) ? 1 : 0;
      }
    } else { // ( nEl2 >= nEl1)
      res = new Data_<SpDByte>(e1->Dim(), BaseGDL::NOZERO);
      if ((GDL_NTHREADS=parallelize( nEl1))==1) {
        for (SizeT i = 0; i < nEl1; i++) (*res)[i] = (e1->LogTrue(i) || e2->LogTrue(i)) ? 1 : 0;
      } else {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
          for (OMPInt i = 0; i < nEl1; i++) (*res)[i] = (e1->LogTrue(i) || e2->LogTrue(i)) ? 1 : 0;
      }
    }
    return res;
  }

  BaseGDL* logical_true(BaseGDL* e1, bool isReference)//( EnvT* e);
  {
    if (e1->Type() == GDL_UNDEF) throw GDLException("Variable is undefined: !NULL");

    ULong nEl1 = e1->N_Elements();

    Data_<SpDByte>* res = new Data_<SpDByte>(e1->Dim(), BaseGDL::NOZERO);
    if ((GDL_NTHREADS=parallelize( nEl1))==1) {
      for (SizeT i = 0; i < nEl1; i++) (*res)[i] = e1->LogTrue(i) ? 1 : 0;
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
        for (OMPInt i = 0; i < nEl1; i++) (*res)[i] = e1->LogTrue(i) ? 1 : 0;
    }
    return res;
  }

  BaseGDL* replicate(EnvT* e) {
    SizeT nParam = e->NParam(2);
    dimension dim;
    arr(e, dim, 1);

    BaseGDL* p0 = e->GetParDefined(0); //, "REPLICATE");
    if (!p0->Scalar())
      e->Throw("Expression must be a scalar in this context: " +
      e->GetParString(0));

    return p0->New(dim, BaseGDL::INIT);
  }
  static const std::string trimmable(" \t");


  //leading blanks

  inline void trim1(std::string &s) {
    std::size_t found = s.find_first_not_of(trimmable);
    if (found != std::string::npos)
      s.erase(0, found);
    else
      s.clear();
  }
  //trailing blanks

  inline void trim0(std::string &s) {
    std::size_t found = s.find_last_not_of(trimmable);
    if (found != std::string::npos)
      s.erase(found + 1);
    else
      s.clear();
  }

  inline void trim2(std::string &s) {
    trim0(s);
    trim1(s);
  }

  BaseGDL* strtrim(EnvT* e) {
    SizeT nParam = e->NParam(1); //, "STRTRIM");

    BaseGDL* p0 = e->GetPar(0);
    if (p0 == NULL) e->Throw("Variable is undefined: " + e->GetParString(0));

    DLong mode = 0;
    if (nParam == 2) {
      e->AssureLongScalarPar(1, mode);

      if (mode < 0 || mode > 2) {
        ostringstream os;
        e->GetPar(1)->ToStream(os);
        e->Throw("Value of <" + e->GetPar(1)->TypeStr() + "  (" + os.str() +
          ")> is out of allowed range.");
      }
    }

    DStringGDL* res;

    if (p0->Type() == GDL_STRING)
      res = static_cast<DStringGDL*> (p0->Dup());
    else {
      res = static_cast<DStringGDL*> (p0->Convert2(GDL_STRING, BaseGDL::COPY));
    }

    SizeT nEl = res->N_Elements();

    if (mode == 2) // both
    {
      if ((GDL_NTHREADS=parallelize( nEl))==1) {
        for (SizeT i = 0; i < nEl; ++i) trim2((*res)[i]);
      } else {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
          for (OMPInt i = 0; i < nEl; ++i) trim2((*res)[i]);
      }
    } else if (mode == 1) // leading
    {
      if ((GDL_NTHREADS=parallelize( nEl))==1) {
        for (SizeT i = 0; i < nEl; ++i) trim1((*res)[i]);
      } else {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
          for (OMPInt i = 0; i < nEl; ++i) trim1((*res)[i]);
      }
    } else // trailing
    {
      if ((GDL_NTHREADS=parallelize( nEl))==1) {
        for (SizeT i = 0; i < nEl; ++i) trim0((*res)[i]);
      } else {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
          for (OMPInt i = 0; i < nEl; ++i) trim0((*res)[i]);
      }
    }
    return res;
  }

  BaseGDL* strcompress(EnvT* e) {
    e->NParam(1);

    DStringGDL* p0S = e->GetParAs<DStringGDL>(0);

    bool removeAll = e->KeywordSet(0); //REMOVE_ALL

    DStringGDL* res = new DStringGDL(p0S->Dim(), BaseGDL::NOZERO);

    SizeT nEl = p0S->N_Elements();
    if ((GDL_NTHREADS=parallelize( nEl))==1) {
      for (OMPInt i = 0; i < nEl; ++i) (*res)[ i] = StrCompress((*p0S)[ i], removeAll);
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
        for (OMPInt i = 0; i < nEl; ++i) {
        (*res)[ i] = StrCompress((*p0S)[ i], removeAll);
      }
    }
    return res;
  }

  BaseGDL* strpos(EnvT* e) {
    SizeT nParam = e->NParam(2); //, "STRPOS");

    static int revOffsetIdx=e->KeywordIx("REVERSE_OFFSET");
    bool reverseOffset = e->KeywordSet(revOffsetIdx);

    static int revSearchIdx=e->KeywordIx("REVERSE_SEARCH");
    bool reverseSearch = e->KeywordSet(revSearchIdx);

    DStringGDL* p0S = e->GetParAs<DStringGDL>(0);

    DString searchString;
    //     e->AssureScalarPar<DStringGDL>( 1, searchString);
    DStringGDL* sStr = e->GetParAs<DStringGDL>(1);
    if (!sStr->Scalar(searchString))
      e->Throw("Search string must be a scalar or one element array: " +
      e->GetParString(1));

    long pos = -1; //string::npos
    if (nParam > 2) {
      BaseGDL* p2 = e->GetParDefined(2);
      const SizeT pIx = 2;
      BaseGDL* p = e->GetParDefined(pIx);
      DLongGDL* lp = static_cast<DLongGDL*> (p->Convert2(GDL_LONG, BaseGDL::COPY));
      Guard<DLongGDL> guard_lp(lp);
      DLong scalar;
      if (!lp->Scalar(scalar))
        throw GDLException("Parameter must be a scalar in this context: " +
        e->GetParString(pIx));
      pos = scalar;
    }

    DLongGDL* res = new DLongGDL(p0S->Dim(), BaseGDL::NOZERO);

    SizeT nEl = p0S->N_Elements();
    if ((GDL_NTHREADS=parallelize( nEl))==1) {
      for (OMPInt i = 0; i < nEl; ++i) {
        (*res)[ i] = StrPos((*p0S)[ i], searchString, pos, reverseOffset, reverseSearch);
      }
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
        for (OMPInt i = 0; i < nEl; ++i) {
        (*res)[ i] = StrPos((*p0S)[ i], searchString, pos, reverseOffset, reverseSearch);
      }
    }
    return res;
  }

  BaseGDL* strmid(EnvT* e) {
    SizeT nParam = e->NParam(2); //, "STRMID");

    static int revOffsetIdx=e->KeywordIx("REVERSE_OFFSET");
    bool reverse = e->KeywordSet(revOffsetIdx);

    DStringGDL* p0S = e->GetParAs<DStringGDL>(0);
    DLongGDL* p1L = e->GetParAs<DLongGDL>(1);

    //     BaseGDL*  p2  = e->GetPar( 2);
    DLongGDL* p2L = NULL;
    if (nParam > 2) p2L = e->GetParAs<DLongGDL>(2);

    DLong scVal1;
    bool sc1 = p1L->Scalar(scVal1);

    DLong scVal2 = numeric_limits<DLong>::max();
    bool sc2 = true;
    if (p2L != NULL) {
      DLong scalar;
      sc2 = p2L->Scalar(scalar);
      scVal2 = scalar;
    }

    DLong stride;
    if (!sc1 && !sc2) {
      stride = p1L->Dim(0);
      if (stride != p2L->Dim(0))
        e->Throw("Starting offset and length arguments "
        "have incompatible first dimension.");
    } else {
      // at least one scalar, p2L possibly NULL
      if (p2L == NULL)
        stride = p1L->Dim(0);
      else
        stride = max(p1L->Dim(0), p2L->Dim(0));

      stride = (stride > 0) ? stride : 1;
    }

    dimension resDim(p0S->Dim());
    if (stride > 1)
      resDim >> stride;

    DStringGDL* res = new DStringGDL(resDim, BaseGDL::NOZERO);

    SizeT nEl1 = p1L->N_Elements();
    SizeT nEl2 = (sc2) ? 1 : p2L->N_Elements();

    SizeT nSrcStr = p0S->N_Elements();
    if (nSrcStr == 1) {
      // possibly this optimization is not worth the longer code (as the gain can only be a small fraction
      // of the overall time), but then this is a very common use
      for (long ii = 0; ii < stride; ++ii) {
        SizeT destIx = ii;
        DLong actFirst = (sc1) ? scVal1 : (*p1L)[ destIx % nEl1];
        DLong actLen = (sc2) ? scVal2 : (*p2L)[ destIx % nEl2];
        if (actLen <= 0)
          (*res)[ destIx] = ""; //StrMid((*p0S)[ i], actFirst, actLen, reverse);
        else
          (*res)[ destIx] = StrMid((*p0S)[ 0], actFirst, actLen, reverse);
      }
      return res;
    }
    if ((GDL_NTHREADS=parallelize(nSrcStr))==1) {
      for (OMPInt i = 0; i < nSrcStr; ++i) {
        for (long ii = 0; ii < stride; ++ii) {
          SizeT destIx = i * stride + ii;
          DLong actFirst = (sc1) ? scVal1 : (*p1L)[ destIx % nEl1];
          DLong actLen = (sc2) ? scVal2 : (*p2L)[ destIx % nEl2];
          if (actLen <= 0)
            (*res)[ destIx] = ""; //StrMid((*p0S)[ i], actFirst, actLen, reverse);
          else
            (*res)[ destIx] = StrMid((*p0S)[ i], actFirst, actLen, reverse);
        }
      }
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) default( shared)
        for (OMPInt i = 0; i < nSrcStr; ++i) {
        for (long ii = 0; ii < stride; ++ii) {
          SizeT destIx = i * stride + ii;
          DLong actFirst = (sc1) ? scVal1 : (*p1L)[ destIx % nEl1];
          DLong actLen = (sc2) ? scVal2 : (*p2L)[ destIx % nEl2];
          if (actLen <= 0)
            (*res)[ destIx] = ""; //StrMid((*p0S)[ i], actFirst, actLen, reverse);
          else
            (*res)[ destIx] = StrMid((*p0S)[ i], actFirst, actLen, reverse);
        }
      }
    }
    return res;
  }

  BaseGDL* strlowcase(BaseGDL* p0, bool isReference)//( EnvT* e)
  {
    if (p0->Type() == GDL_UNDEF) throw GDLException("Variable is undefined: !NULL");
    DStringGDL* p0S;
    DStringGDL* res;
    Guard<DStringGDL> guard;

    if (p0->Type() == GDL_STRING)
      p0S = static_cast<DStringGDL*> (p0);
    else {
      p0S = static_cast<DStringGDL*> (p0->Convert2(GDL_STRING, BaseGDL::COPY));
      guard.Reset(p0S);
      isReference = true;
    }

    SizeT nEl = p0S->N_Elements();

    if (isReference) {
      res = new DStringGDL(p0S->Dim(), BaseGDL::NOZERO);
      if ((GDL_NTHREADS=parallelize( nEl))==1) {
        for (SizeT i = 0; i < nEl; ++i) (*res)[ i] = StrLowCase((*p0S)[ i]);
      } else {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
          for (OMPInt i = 0; i < nEl; ++i) (*res)[ i] = StrLowCase((*p0S)[ i]);
      }
    } else {
      res = p0S;
      if ((GDL_NTHREADS=parallelize( nEl))==1) {
        for (SizeT i = 0; i < nEl; ++i) StrLowCaseInplace((*p0S)[ i]);
      } else {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
          for (OMPInt i = 0; i < nEl; ++i) StrLowCaseInplace((*p0S)[ i]);
      }
    }
    return res;
  }

  BaseGDL* strupcase(BaseGDL* p0, bool isReference)//( EnvT* e)
  {
    if (p0->Type() == GDL_UNDEF) throw GDLException("Variable is undefined: !NULL");
    DStringGDL* p0S;
    DStringGDL* res;
    Guard<DStringGDL> guard;

    if (p0->Type() == GDL_STRING)
      p0S = static_cast<DStringGDL*> (p0);
    else {
      p0S = static_cast<DStringGDL*> (p0->Convert2(GDL_STRING, BaseGDL::COPY));
      guard.Reset(p0S);
      isReference = true;
    }

    SizeT nEl = p0S->N_Elements();

    if (isReference) {
      res = new DStringGDL(p0S->Dim(), BaseGDL::NOZERO);
      if ((GDL_NTHREADS=parallelize( nEl))==1) {
        for (SizeT i = 0; i < nEl; ++i) (*res)[ i] = StrUpCase((*p0S)[ i]);
      } else {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
          for (OMPInt i = 0; i < nEl; ++i) (*res)[ i] = StrUpCase((*p0S)[ i]);
      }
    } else {
      res = p0S;
      if ((GDL_NTHREADS=parallelize( nEl))==1) {
        for (SizeT i = 0; i < nEl; ++i) StrUpCaseInplace((*p0S)[ i]);
      } else {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
          for (OMPInt i = 0; i < nEl; ++i) StrUpCaseInplace((*p0S)[ i]);
      }
    }
    return res;
  }

  BaseGDL* strlen(BaseGDL* p0, bool isReference)//( EnvT* e)
  {
    if (p0->Type() == GDL_UNDEF) throw GDLException("Variable is undefined: !NULL");
    DStringGDL* p0S;
    Guard<DStringGDL> guard;

    if (p0->Type() == GDL_STRING)
      p0S = static_cast<DStringGDL*> (p0);
    else {
      p0S = static_cast<DStringGDL*> (p0->Convert2(GDL_STRING, BaseGDL::COPY));
      guard.Reset(p0S);
    }

    DLongGDL* res = new DLongGDL(p0S->Dim(), BaseGDL::NOZERO);
    SizeT nEl = p0S->N_Elements();
    for (SizeT i = 0; i < nEl; ++i) {
      (*res)[ i] = (*p0S)[ i].length();
    }
    return res;
  }

  //GD: cannot be made faster if we keep using std::string . Performance is not good wrt idl.
  BaseGDL* strjoin(EnvT* e) {
    SizeT nParam = e->NParam(1);

    DStringGDL* p0S = e->GetParAs<DStringGDL>(0);
    SizeT nEl = p0S->N_Elements();

    DString delim = "";
    if (nParam > 1)
      e->AssureStringScalarPar(1, delim);

    static int SINGLE = e->KeywordIx("SINGLE");
    bool single = e->KeywordSet(SINGLE);

    if (single) {
      DStringGDL* res = new DStringGDL((*p0S)[0]);
      DString& scl = (*res)[0];

      for (SizeT i = 1; i < nEl; ++i)
        scl += delim + (*p0S)[i];

      return res;
    }

    dimension resDim(p0S->Dim());
    resDim.Purge();

    SizeT stride = resDim.Stride(1);

    resDim.Remove(0);

    DStringGDL* res = new DStringGDL(resDim, BaseGDL::NOZERO);
    for (SizeT src = 0, dst = 0; src < nEl; ++dst) {
      (*res)[ dst] = (*p0S)[ src++];
      for (SizeT l = 1; l < stride; ++l)
        (*res)[ dst] += delim + (*p0S)[ src++];
    }

    return res;
  }

  BaseGDL* n_params(EnvT* e) {
    EnvUDT* caller = static_cast<EnvUDT*> (e->Caller());
    if (caller == NULL) return new DLongGDL(0);
    DLong nP = caller->NParam();
    if (caller->IsObject())
      return new DLongGDL(nP - 1); // "self" is not counted
    return new DLongGDL(nP);
  }
  //keyword_set returns 1 (true) if:
  //
  //    Expression is a scalar or 1-element array with a non-zero value.
  //    Expression is a structure or a n-element array, n>1
  //    Expression is an ASSOC file variable.  ---> not done?
  //
  //KEYWORD_SET returns 0 (false) if:
  //
  //    Expression is undefined.
  //    Expression is a scalar or 1-element array with a zero value.

  BaseGDL* keyword_set(EnvT* e) {
    e->NParam(1);

    BaseGDL* p0 = e->GetPar(0);
    if (p0 == NULL) return new DIntGDL(0);
    if (p0->Type() == GDL_UNDEF) return new DIntGDL(0);
    if (!p0->Scalar()) return new DIntGDL(1);
    if (p0->Type() == GDL_STRUCT) return new DIntGDL(1);
    if (p0->LogTrue()) return new DIntGDL(1);
    return new DIntGDL(0);
  }

  // passing 2nd argument by value is slightly better for float and double,
  // but incur some overhead for the complex class.

  template<class T> inline void AddOmitNaN(T& dest, T value) {
    if (std::isfinite(value)) {
      dest += value;
    }
  }

  template<class T> inline void AddOmitNaNCpx(T& dest, T value) {
    dest += T(std::isfinite(value.real()) ? value.real() : 0, std::isfinite(value.imag()) ? value.imag() : 0);
  }

  template<> inline void AddOmitNaN(DComplex& dest, DComplex value) {
    AddOmitNaNCpx<DComplex>(dest, value);
  }

  template<> inline void AddOmitNaN(DComplexDbl& dest, DComplexDbl value) {
    AddOmitNaNCpx<DComplexDbl>(dest, value);
  }

  template<class T> inline void NaN2Zero(T& value) {
    if (!std::isfinite(value)) value = 0;
  }

  template<class T> inline void NaN2ZeroCpx(T& value) {
    value = T(std::isfinite(value.real()) ? value.real() : 0, std::isfinite(value.imag()) ? value.imag() : 0);
  }

  template<> inline void NaN2Zero(DComplex& value) {
    NaN2ZeroCpx< DComplex>(value);
  }

  template<> inline void NaN2Zero(DComplexDbl& value) {
    NaN2ZeroCpx< DComplexDbl>(value);
  }

  // total over all elements, preserve type

  template<class T>
  BaseGDL* total_template_generic(T* src, bool omitNaN) {
    SizeT nEl = src->N_Elements();
    typename T::Ty sum = 0;
    if ((GDL_NTHREADS=parallelize( nEl))==1) {
      if (!omitNaN) for (SizeT i = 0; i < nEl; ++i) sum += (*src)[ i];
      else for (SizeT i = 0; i < nEl; ++i) if (isfinite((*src)[i])) sum += (*src)[ i];
    } else {
      if (!omitNaN) {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:sum) 
          for (OMPInt i = 0; i < nEl; ++i) sum += (*src)[ i];
      } else {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:sum)
          for (OMPInt i = 0; i < nEl; ++i) if (isfinite((*src)[i])) sum += (*src)[ i];
      }
    }
    return new T(sum);
  }

  template<>
  BaseGDL* total_template_generic(DComplexGDL* src, bool omitNaN) {
    //    std::cerr << " total_template_generic_DComplexGdl " << std::endl;
    SizeT nEl = src->N_Elements();
    DFloat sr = 0;
    DFloat si = 0;
    if (!omitNaN) {
      if ((GDL_NTHREADS=parallelize( nEl))==1) {
        for (SizeT i = 0; i < nEl; ++i) {
          sr += (*src)[i].real();
          si += (*src)[i].imag();
        }
      } else {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:sr,si)
          for (OMPInt i = 0; i < nEl; ++i) {
          sr += (*src)[i].real();
          si += (*src)[i].imag();
        }
      }
    } else {
      if ((GDL_NTHREADS=parallelize( nEl))==1) {
        for (SizeT i = 0; i < nEl; ++i) {
          if (isfinite((*src)[i].real())) sr += (*src)[i].real();
          if (isfinite((*src)[i].imag())) si += (*src)[i].imag();
        }
      } else {

        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel num_threads(GDL_NTHREADS)
        {
          DFloat lsr = 0;
          DFloat lsi = 0;
#pragma omp for nowait
          for (SizeT i = 0; i < nEl; ++i) {
            if (isfinite((*src)[i].real())) lsr += (*src)[i].real();
            if (isfinite((*src)[i].imag())) lsi += (*src)[i].imag();
          }
#pragma omp atomic
          sr += lsr;
          si += lsi;
        }
      }
    }
    return new DComplexGDL(std::complex<float>(sr, si));
  }

  template<>
  BaseGDL* total_template_generic(DComplexDblGDL* src, bool omitNaN) {
    //    std::cerr << " total_template_generic_DcomplexGDlDbl " << std::endl;
    SizeT nEl = src->N_Elements();
    DDouble sr = 0;
    DDouble si = 0;
    if (!omitNaN) {
      if ((GDL_NTHREADS=parallelize( nEl))==1) {
        for (SizeT i = 0; i < nEl; ++i) {
          sr += (*src)[i].real();
          si += (*src)[i].imag();
        }
      } else {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:sr,si)
          for (OMPInt i = 0; i < nEl; ++i) {
          sr += (*src)[i].real();
          si += (*src)[i].imag();
        }
      }
    } else {
      if ((GDL_NTHREADS=parallelize( nEl))==1) {
        for (SizeT i = 0; i < nEl; ++i) {
          if (isfinite((*src)[i].real())) sr += (*src)[i].real();
          if (isfinite((*src)[i].imag())) si += (*src)[i].imag();
        }
      } else {

        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel num_threads(GDL_NTHREADS)
        {
          DDouble lsr = 0;
          DDouble lsi = 0;
#pragma omp for nowait
          for (OMPInt i = 0; i < nEl; ++i) {
            if (isfinite((*src)[i].real())) lsr += (*src)[i].real();
            if (isfinite((*src)[i].imag())) lsi += (*src)[i].imag();
          }
#pragma omp atomic
          sr += lsr;
          si += lsi;
        }
      }
    }
    return new DComplexDblGDL(std::complex<double>(sr, si));
  }

  // total over all elements, done on Double. Avoids costly convert!

  template<class T>
  DDoubleGDL* total_template_double(T* src, bool omitNaN) {
    //   std::cerr<<" total_template_double "<<std::endl;
    SizeT nEl = src->N_Elements();
    DDouble sum = 0;
    if ((GDL_NTHREADS=parallelize( nEl))==1) {
      if (!omitNaN) {
        for (SizeT i = 0; i < nEl; ++i) sum += (*src)[ i];
      } else {
        for (SizeT i = 0; i < nEl; ++i) if (isfinite((*src)[i])) sum += (*src)[ i];
      }
    } else {
      if (!omitNaN) {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:sum)
          for (OMPInt i = 0; i < nEl; ++i) sum += (*src)[ i];
      } else {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:sum)
          for (OMPInt i = 0; i < nEl; ++i) if (isfinite((*src)[i])) sum += (*src)[ i];
      }
    }
    return new DDoubleGDL(sum);
  }

  template<class T>
  DFloatGDL* total_template_single(T* src, bool omitNaN) {
    //   std::cerr<<" total_template_single "<<std::endl;
    SizeT nEl = src->N_Elements();
    DDouble sum = 0;
    if ((GDL_NTHREADS=parallelize( nEl))==1) {
      if (!omitNaN) {
        for (SizeT i = 0; i < nEl; ++i) sum += (*src)[ i];
      } else {
        for (SizeT i = 0; i < nEl; ++i) if (isfinite((*src)[i])) sum += (*src)[ i];
      }
    } else {
      if (!omitNaN) {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:sum)
          for (OMPInt i = 0; i < nEl; ++i) sum += (*src)[ i];
      } else {

        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:sum)
          for (OMPInt i = 0; i < nEl; ++i) if (isfinite((*src)[i])) sum += (*src)[ i];
      }
    }
    return new DFloatGDL(sum);
  }

  //special case for /INT  using LONG64

  template<class T>
  DLong64GDL* total_template_integer(T* src) {
    //   std::cerr<<" total_template_integer "<<std::endl;
    SizeT nEl = src->N_Elements();
    DLong64 sum = 0;
    if ((GDL_NTHREADS=parallelize( nEl))==1) {
      for (SizeT i = 0; i < nEl; ++i) sum += (*src)[ i];
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:sum)
        for (OMPInt i = 0; i < nEl; ++i) sum += (*src)[ i];
    }
    return new DLong64GDL(sum);
  }

  template<typename T1, typename T2>
  BaseGDL* total_cu_template(T1* val, bool omitNaN) {
    typename T1::Ty *res;
    SizeT nEl = val->N_Elements();
    res = static_cast<T2*> (val->DataAddr());
    if (omitNaN) {
      for (SizeT i = 0; i < nEl; ++i) NaN2Zero(res[i]);
    }
    //this formulation is slightly faster on my machine
    for (SizeT i = 1, ii = 0; i < nEl; ++i, ++ii) res[i] += res[ii];
    //      for (SizeT i = 1; i < nEl; ++i) res[i] += res[i-1];
    return val;
  }

  // total over one dim
  //this version is much faster as the larger array (src) is explored linearly.
  template< typename T>
  BaseGDL* total_over_dim_template(T* src,
    const dimension& srcDim,
    SizeT sumDimIx, bool omitNaN) {
    SizeT nEl = src->N_Elements();

    // get dest dim and number of summations
    dimension destDim = srcDim;

    SizeT nSum = destDim.Remove(sumDimIx);

    T* res = new T(destDim); // zero fields

    // sumStride is also the number of linear src indexing
    SizeT sumStride = srcDim.Stride(sumDimIx);
    SizeT outerStride = srcDim.Stride(sumDimIx + 1);
	//compare sumStride and nEl/outerStride. Use best suited method, one uses expensive integer division times nEl/outerStride the other a test x sumStride.
	// estimated ratio is ~20 times faster for the test
	if (2*outerStride > 20* nEl / outerStride+sumStride ) { // outerStride tests +outerStride ops
    if (omitNaN) {
      for (SizeT o = 0, k = 0; o < nEl; o += outerStride, ++k) {
        SizeT jump = k*sumStride;
        for (SizeT i = 0, j = 0; i < outerStride; ++i, ++j) {
          if (j >= sumStride) j = 0;
          AddOmitNaN((*res)[ j + jump], (*src)[ i + o]);
        }
      }
    } else {
      for (SizeT o = 0, k = 0; o < nEl; o += outerStride, ++k) {
        SizeT jump = k*sumStride;  //there is an obvious optimisation for sumDimIx=0 where j=0 always. Strangely, it seems ineffective and has been dropped.
        for (SizeT i = 0, j = 0; i < outerStride; ++i, ++j) {
          if (j >= sumStride) j = 0; //this is so much better than slow integer divides or %
          (*res)[j + jump] += (*src)[ i + o];
        }
      }
    }
	} else { //favor integer division
	  SizeT sumLimit = nSum * sumStride;
	  if (omitNaN) {
		  for (SizeT o = 0; o < nEl; o += outerStride) { //nEl / outerStride divisions=20* nEl / outerStride tests + sumStride ops
			SizeT rIx = (o / outerStride) * sumStride; 
			for (SizeT i = 0; i < sumStride; ++i) {
			  SizeT oi = o + i;
			  SizeT oiLimit = sumLimit + oi;
			  for (SizeT s = oi; s < oiLimit; s += sumStride) AddOmitNaN((*res)[ rIx], (*src)[ s]);
			  ++rIx;
		  }
		}
	  } else {
		  for (SizeT o = 0; o < nEl; o += outerStride) {
			SizeT rIx = (o / outerStride) * sumStride;
			for (SizeT i = 0; i < sumStride; ++i) {
			  SizeT oi = o + i;
			  SizeT oiLimit = sumLimit + oi;
			  for (SizeT s = oi; s < oiLimit; s += sumStride) (*res)[ rIx] += (*src)[ s];
			  ++rIx;
		  }
		}
	  }
	}
    return res;
  }

  // cumulative over one dim

  template< typename T1, typename T2>
  BaseGDL* total_over_dim_cu_template(T1* val,
    SizeT sumDimIx,
    bool omitNaN) {
    SizeT nEl = val->N_Elements();
    typename T1::Ty *res;
    res = static_cast<T2*> (val->DataAddr());
    const dimension& valDim = val->Dim();
    if (omitNaN) {
      for (SizeT i = 0; i < nEl; ++i)
        NaN2Zero(res[i]);
    }
    SizeT cumStride = valDim.Stride(sumDimIx);
    SizeT outerStride = valDim.Stride(sumDimIx + 1);
    for (SizeT o = 0; o < nEl; o += outerStride) {
      SizeT cumLimit = o + outerStride;
      for (SizeT i = o + cumStride, ii = o; i < cumLimit; ++i, ++ii)
        res[ i] += res[ ii];
    }
    return val;
  }

  BaseGDL* total_fun(EnvT* e) {

	// TOTAL is watched for overflows
	std::unique_ptr<ReportFPExceptionsGuard> p=GDLStartAutoStopRegisteringFPExceptions(); //stops monitoring when exiting from here
	
    // Integer parts initially by Erin Sheldon

    SizeT nParam = e->NParam(1); //, "TOTAL");

    BaseGDL* p0 = e->GetParDefined(0); //, "TOTAL");

    SizeT nEl = p0->N_Elements();
    if (nEl == 0)
      e->Throw("Variable is undefined: " + e->GetParString(0));

    if (p0->Type() == GDL_STRING)
      e->Throw("String expression not allowed "
      "in this context: " + e->GetParString(0));

    static int cumIx = e->KeywordIx("CUMULATIVE");
    static int intIx = e->KeywordIx("INTEGER");
    static int doubleIx = e->KeywordIx("DOUBLE");
    static int nanIx = e->KeywordIx("NAN");
    static int preserveIx = e->KeywordIx("PRESERVE_TYPE");

    bool cumulative = e->KeywordSet(cumIx);
    bool useIntegerArithmetic = e->KeywordSet(intIx);
    // if double is set to ZERO, then DOUBLE things are converted IN THE END to SINGLE
    // if double is set to 1, SINGLE things are converted to double before summing, then total is reconverted to single:
    // DL> a=FINDGEN(10LL^7) & z=total(a) & help,z
    // Z               FLOAT     =   4.98246e+13
    // DL> a=FINDGEN(10LL^7) & z=total(a,/doub) & help,z
    // Z               DOUBLE    =    4.9999995e+13
    // DL> a=DINDGEN(10LL^7) & z=total(a,doub=0) & help,z
    // Z               FLOAT     =   5.00000e+13

    // PRESERVE takes precedence.
    // Next, INTEGER arithmetic takes precedence, and floats are individually converted to integers:
    // 1) ULONG64 are treated "as is" and result is like "preserve"
    // 2) Others are converted to LONG64 and result is LONG64. Complex values uses only real part.
    // /double converts individually values to doubles before summing and double=0 converts THE RESULT ONLY to single.
    // CUMULATIVE: If the input array is a temporary variable or an expression, and the result type matches the input type
    // the cumulative sum should be made in place to save memory.

    bool doublePrecision = false;
    bool downgradeDoubleResult = false;

    if (e->KeywordPresent(doubleIx)) {
      doublePrecision = e->KeywordSet(doubleIx);
      downgradeDoubleResult = !doublePrecision;
    }

    bool nan = e->BooleanKeywordAbsentOrSet(nanIx);
    bool preserve = e->KeywordSet(preserveIx);

    DLong sumDim = 0;
    if (nParam == 2)
      e->AssureLongScalarPar(1, sumDim);

    if (sumDim == 0) {
      if (preserve) {
        if (!cumulative) {
          switch (p0->Type()) {
          case GDL_BYTE: return total_template_generic<DByteGDL>(static_cast<DByteGDL*> (p0), false);
          case GDL_INT: return total_template_generic<DIntGDL>(static_cast<DIntGDL*> (p0), false);
          case GDL_UINT: return total_template_generic<DUIntGDL>(static_cast<DUIntGDL*> (p0), false);
          case GDL_LONG: return total_template_generic<DLongGDL>(static_cast<DLongGDL*> (p0), false);
          case GDL_ULONG: return total_template_generic<DULongGDL>(static_cast<DULongGDL*> (p0), false);
          case GDL_LONG64: return total_template_generic<DLong64GDL>(static_cast<DLong64GDL*> (p0), false);
          case GDL_ULONG64: return total_template_generic<DULong64GDL>(static_cast<DULong64GDL*> (p0), false);
          case GDL_FLOAT: return total_template_generic<DFloatGDL>(static_cast<DFloatGDL*> (p0), nan);
          case GDL_DOUBLE: return total_template_generic<DDoubleGDL>(static_cast<DDoubleGDL*> (p0), nan);
          case GDL_COMPLEX: return total_template_generic<DComplexGDL>(static_cast<DComplexGDL*> (p0), nan);
          case GDL_COMPLEXDBL: return total_template_generic<DComplexDblGDL>(static_cast<DComplexDblGDL*> (p0), nan);
          default: assert(false);
          }
        } else {
          switch (p0->Type()) {
          case GDL_BYTE: return total_cu_template<DByteGDL, DByte>(static_cast<DByteGDL*> (p0->Dup()), false);
          case GDL_INT: return total_cu_template<DIntGDL, DInt>(static_cast<DIntGDL*> (p0->Dup()), false);
          case GDL_UINT: return total_cu_template<DUIntGDL, DUInt>(static_cast<DUIntGDL*> (p0->Dup()), false);
          case GDL_LONG: return total_cu_template<DLongGDL, DLong>(static_cast<DLongGDL*> (p0->Dup()), false);
          case GDL_ULONG: return total_cu_template<DULongGDL, DULong>(static_cast<DULongGDL*> (p0->Dup()), false);
          case GDL_LONG64: return total_cu_template<DLong64GDL, DLong64>(static_cast<DLong64GDL*> (p0->Dup()), false);
          case GDL_ULONG64: return total_cu_template<DULong64GDL, DULong64>(static_cast<DULong64GDL*> (p0->Dup()), false);
          case GDL_FLOAT: return total_cu_template<DFloatGDL, DFloat>(static_cast<DFloatGDL*> (p0->Dup()), nan);
          case GDL_DOUBLE: return total_cu_template<DDoubleGDL, DDouble>(static_cast<DDoubleGDL*> (p0->Dup()), nan);
          case GDL_COMPLEX: return total_cu_template<DComplexGDL, DComplex>(static_cast<DComplexGDL*> (p0->Dup()), nan);
          case GDL_COMPLEXDBL: return total_cu_template<DComplexDblGDL, DComplexDbl>(static_cast<DComplexDblGDL*> (p0->Dup()), nan);
          default: assert(false);
          }
        }
      }

      // Next, Integer Aritmetic
      if (useIntegerArithmetic) {
        if (!cumulative) {
          switch (p0->Type()) {
            // We use GDL_LONG64 unless the input is GDL_ULONG64
          case GDL_ULONG64: return total_template_generic<DULong64GDL>(static_cast<DULong64GDL*> (p0), false);
          case GDL_LONG64: return total_template_generic<DLong64GDL>(static_cast<DLong64GDL*> (p0), false);
          case GDL_BYTE: return total_template_integer<DByteGDL>(static_cast<DByteGDL*> (p0));
          case GDL_INT: return total_template_integer<DIntGDL>(static_cast<DIntGDL*> (p0));
          case GDL_UINT: return total_template_integer<DUIntGDL>(static_cast<DUIntGDL*> (p0));
          case GDL_LONG: return total_template_integer<DLongGDL>(static_cast<DLongGDL*> (p0));
          case GDL_ULONG: return total_template_integer<DULongGDL>(static_cast<DULongGDL*> (p0));
          case GDL_FLOAT: return total_template_integer<DFloatGDL>(static_cast<DFloatGDL*> (p0));
          case GDL_DOUBLE: return total_template_integer<DDoubleGDL>(static_cast<DDoubleGDL*> (p0));
          case GDL_COMPLEX:
          case GDL_COMPLEXDBL:
            // Convert to Long64 OR write a variant of total_template_integer...
          {
            DLong64GDL* p0L64 = static_cast<DLong64GDL*> (p0->Convert2(GDL_LONG64, BaseGDL::COPY));
            Guard<DLong64GDL> guard(p0L64);
            return total_template_generic<DLong64GDL>(p0L64, false);
          }
          default: assert(false);
          }

        } else {
          switch (p0->Type()) {
          case GDL_ULONG64: return total_cu_template<DULong64GDL, DULong64>(static_cast<DULong64GDL*> (p0->Dup()), false);
          case GDL_LONG64: return total_cu_template<DLong64GDL, DLong64>(static_cast<DLong64GDL*> (p0->Dup()), false);
          case GDL_BYTE:
          case GDL_INT:
          case GDL_UINT:
          case GDL_LONG:
          case GDL_ULONG:
          case GDL_FLOAT:
          case GDL_DOUBLE:
          case GDL_COMPLEX:
          case GDL_COMPLEXDBL:
          {
            DLong64GDL* p0L64 = static_cast<DLong64GDL*> (p0->Convert2(GDL_LONG64, BaseGDL::COPY));
            return total_cu_template<DLong64GDL, DLong64>(p0L64, false);
          }
          default: assert(false);
          }
        }
      } // integer result

      // Next, upgrade single values, and downgrade result if needed
      if (doublePrecision) {
        if (!cumulative) {
          switch (p0->Type()) {
          case GDL_DOUBLE: return total_template_generic<DDoubleGDL>(static_cast<DDoubleGDL*> (p0), nan);
          case GDL_COMPLEXDBL: return total_template_generic<DComplexDblGDL>(static_cast<DComplexDblGDL*> (p0), nan);
            // We use GDL_DOUBLE for others
          case GDL_ULONG64:
            return total_template_double<DULong64GDL>(static_cast<DULong64GDL*> (p0), false);
          case GDL_LONG64:
            return total_template_double<DLong64GDL>(static_cast<DLong64GDL*> (p0), false);
          case GDL_BYTE:
            return total_template_double<DByteGDL>(static_cast<DByteGDL*> (p0), false);
          case GDL_INT:
            return total_template_double<DIntGDL>(static_cast<DIntGDL*> (p0), false);
          case GDL_UINT:
            return total_template_double<DUIntGDL>(static_cast<DUIntGDL*> (p0), false);
          case GDL_LONG:
            return total_template_double<DLongGDL>(static_cast<DLongGDL*> (p0), false);
          case GDL_ULONG:
            return total_template_double<DULongGDL>(static_cast<DULongGDL*> (p0), false);
          case GDL_FLOAT:
            return total_template_double<DFloatGDL>(static_cast<DFloatGDL*> (p0), nan);
          case GDL_COMPLEX:
          {
            DComplexDblGDL* p0Double = static_cast<DComplexDblGDL*> (p0->Convert2(GDL_COMPLEXDBL, BaseGDL::COPY));
            Guard<DComplexDblGDL> guard(p0Double);
            return total_template_generic<DComplexDblGDL>(p0Double, nan);
          }
          default: assert(false);
          }
        } else {
          switch (p0->Type()) {
          case GDL_DOUBLE: return total_cu_template<DDoubleGDL, DDouble>(static_cast<DDoubleGDL*> (p0->Dup()), nan);
          case GDL_COMPLEXDBL: return total_cu_template<DComplexDblGDL, DComplexDbl>(static_cast<DComplexDblGDL*> (p0->Dup()), nan);
            // We use GDL_DOUBLE for others
          case GDL_FLOAT:
            // Conver to Double
          {
            DDoubleGDL* p0Double = static_cast<DDoubleGDL*> (p0->Convert2(GDL_DOUBLE, BaseGDL::COPY));
            return total_cu_template<DDoubleGDL, DDouble>(p0Double, nan);
          }
          case GDL_ULONG64:
          case GDL_LONG64:
          case GDL_BYTE:
          case GDL_INT:
          case GDL_UINT:
          case GDL_LONG:
          case GDL_ULONG:
            // Conver to Double
          {
            DDoubleGDL* p0Double = static_cast<DDoubleGDL*> (p0->Convert2(GDL_DOUBLE, BaseGDL::COPY));
            return total_cu_template<DDoubleGDL, DDouble>(p0Double, false);
          }
          case GDL_COMPLEX:
          {
            DComplexDblGDL* p0Double = static_cast<DComplexDblGDL*> (p0->Convert2(GDL_COMPLEXDBL, BaseGDL::COPY));
            return total_cu_template<DComplexDblGDL, DComplexDbl>(p0Double, nan);
          }
          default: assert(false);
          }
        }
      } else { //does not promote, but eventually downgrade double results if downgradeDoubleResult is true
        // note integer conversion is in doubles, not floats (verified).
        if (!cumulative) {
          switch (p0->Type()) {
          case GDL_FLOAT: return total_template_generic<DFloatGDL>(static_cast<DFloatGDL*> (p0), nan);
          case GDL_DOUBLE:
          {
            if (downgradeDoubleResult) {
              return (total_template_generic<DDoubleGDL>(static_cast<DDoubleGDL*> (p0), nan))->Convert2(GDL_FLOAT, BaseGDL::COPY);
            } else return total_template_generic<DDoubleGDL>(static_cast<DDoubleGDL*> (p0), nan);
          }
          case GDL_COMPLEX: return total_template_generic<DComplexGDL>(static_cast<DComplexGDL*> (p0), nan);
          case GDL_COMPLEXDBL: if (downgradeDoubleResult) {
              return (total_template_generic<DComplexDblGDL>(static_cast<DComplexDblGDL*> (p0), nan))->Convert2(GDL_COMPLEX, BaseGDL::COPY);
            } else return total_template_generic<DComplexDblGDL>(static_cast<DComplexDblGDL*> (p0), nan);
            // convert to double, total then return double or float...
          case GDL_ULONG64:
          {
            DDoubleGDL* res = total_template_double<DULong64GDL>(static_cast<DULong64GDL*> (p0), false);
            if (downgradeDoubleResult) {
              return res->Convert2(GDL_FLOAT, BaseGDL::CONVERT);
            } else return res;
          }
          case GDL_LONG64:
          {
            DDoubleGDL* res = total_template_double<DLong64GDL>(static_cast<DLong64GDL*> (p0), false);
            if (downgradeDoubleResult) {
              return res->Convert2(GDL_FLOAT, BaseGDL::CONVERT);
            } else return res;
          }
            // We use GDL_FLOAT for others
          case GDL_BYTE:
            return total_template_single<DByteGDL>(static_cast<DByteGDL*> (p0), false);
          case GDL_INT:
            return total_template_single<DIntGDL>(static_cast<DIntGDL*> (p0), false);
          case GDL_UINT:
            return total_template_single<DUIntGDL>(static_cast<DUIntGDL*> (p0), false);
          case GDL_LONG:
            return total_template_single<DLongGDL>(static_cast<DLongGDL*> (p0), false);
          case GDL_ULONG:
            return total_template_single<DULongGDL>(static_cast<DULongGDL*> (p0), false);
          default: assert(false);
          }
        } else {
          switch (p0->Type()) {
          case GDL_FLOAT: return total_cu_template<DFloatGDL, DFloat>(static_cast<DFloatGDL*> (p0->Dup()), nan);
          case GDL_DOUBLE:
          {
            if (downgradeDoubleResult) {
              DDoubleGDL* p0Double = static_cast<DDoubleGDL*> (total_cu_template<DDoubleGDL, DDouble>(static_cast<DDoubleGDL*> (p0->Dup()), nan));
              Guard<DDoubleGDL> guard(p0Double);
              return (p0Double)->Convert2(GDL_FLOAT, BaseGDL::COPY);
            } else
              return total_cu_template<DDoubleGDL, DDouble>(static_cast<DDoubleGDL*> (p0->Dup()), nan);
          }
          case GDL_COMPLEX: return total_cu_template<DComplexGDL, DComplex>(static_cast<DComplexGDL*> (p0->Dup()), nan);
          case GDL_COMPLEXDBL: if (downgradeDoubleResult) {
              DComplexGDL* p0Cpx = static_cast<DComplexGDL*> (total_cu_template<DComplexDblGDL, DComplexDbl>(static_cast<DComplexDblGDL*> (p0->Dup()), nan));
              Guard<DComplexGDL> guard(p0Cpx);
              return (p0Cpx)->Convert2(GDL_COMPLEX, BaseGDL::COPY);
            } else
              return total_cu_template<DComplexDblGDL, DComplexDbl>(static_cast<DComplexDblGDL*> (p0->Dup()), nan);
            // convert to double, total then return double or float...
          case GDL_ULONG64:
          case GDL_LONG64:
          {
            DDoubleGDL* p0Double = static_cast<DDoubleGDL*> (p0->Convert2(GDL_DOUBLE, BaseGDL::COPY));
            if (downgradeDoubleResult) {
              DDoubleGDL* tmp = static_cast<DDoubleGDL*> (total_cu_template<DDoubleGDL, DDouble>(p0Double, false));
              Guard<DDoubleGDL> guard(tmp);
              return (tmp)->Convert2(GDL_FLOAT, BaseGDL::COPY);
            } else
              return total_cu_template<DDoubleGDL, DDouble>(p0Double, false);
          }
            // We use GDL_FLOAT for others
          case GDL_BYTE:
          case GDL_INT:
          case GDL_UINT:
          case GDL_LONG:
          case GDL_ULONG:
          {
            DFloatGDL* p0Single = static_cast<DFloatGDL*> (p0->Convert2(GDL_FLOAT, BaseGDL::COPY));
            return total_cu_template<DFloatGDL, DFloat>(p0Single, false);
          }
          default: assert(false);
          }
        }
      }
      assert(false);
    }

    // SUM Over a dimension.

    // total over sumDim
    dimension srcDim = p0->Dim();
    SizeT srcRank = srcDim.Rank();

    if (sumDim < 1 || sumDim > srcRank)
      e->Throw(
      "Array must have " + i2s(sumDim) +
      " dimensions: " + e->GetParString(0));

    // Preserve , fast , has preference .
    if (preserve) {
      if (!cumulative) {
        switch (p0->Type()) {
        case GDL_BYTE: return total_over_dim_template<DByteGDL>(static_cast<DByteGDL*> (p0), srcDim, sumDim - 1, false);
        case GDL_INT: return total_over_dim_template<DIntGDL>(static_cast<DIntGDL*> (p0), srcDim, sumDim - 1, false);
        case GDL_UINT: return total_over_dim_template<DUIntGDL>(static_cast<DUIntGDL*> (p0), srcDim, sumDim - 1, false);
        case GDL_LONG: return total_over_dim_template<DLongGDL>(static_cast<DLongGDL*> (p0), srcDim, sumDim - 1, false);
        case GDL_ULONG: return total_over_dim_template<DULongGDL>(static_cast<DULongGDL*> (p0), srcDim, sumDim - 1, false);
        case GDL_LONG64: return total_over_dim_template<DLong64GDL>(static_cast<DLong64GDL*> (p0), srcDim, sumDim - 1, false);
        case GDL_ULONG64: return total_over_dim_template<DULong64GDL>(static_cast<DULong64GDL*> (p0), srcDim, sumDim - 1, false);
        case GDL_FLOAT: return total_over_dim_template<DFloatGDL>(static_cast<DFloatGDL*> (p0), srcDim, sumDim - 1, nan);
        case GDL_DOUBLE: return total_over_dim_template<DDoubleGDL>(static_cast<DDoubleGDL*> (p0), srcDim, sumDim - 1, nan);
        case GDL_COMPLEX: return total_over_dim_template<DComplexGDL>(static_cast<DComplexGDL*> (p0), srcDim, sumDim - 1, nan);
        case GDL_COMPLEXDBL: return total_over_dim_template<DComplexDblGDL>(static_cast<DComplexDblGDL*> (p0), srcDim, sumDim - 1, nan);
        default: assert(false);
        }
      } else {
        switch (p0->Type()) {
        case GDL_BYTE: return total_over_dim_cu_template<DByteGDL, DByte>(static_cast<DByteGDL*> (p0->Dup()), sumDim - 1, false);
        case GDL_INT: return total_over_dim_cu_template<DIntGDL, DInt>(static_cast<DIntGDL*> (p0->Dup()), sumDim - 1, false);
        case GDL_UINT: return total_over_dim_cu_template<DUIntGDL, DUInt>(static_cast<DUIntGDL*> (p0->Dup()), sumDim - 1, false);
        case GDL_LONG: return total_over_dim_cu_template<DLongGDL, DLong>(static_cast<DLongGDL*> (p0->Dup()), sumDim - 1, false);
        case GDL_ULONG: return total_over_dim_cu_template<DULongGDL, DULong>(static_cast<DULongGDL*> (p0->Dup()), sumDim - 1, false);
        case GDL_LONG64: return total_over_dim_cu_template<DLong64GDL, DLong64>(static_cast<DLong64GDL*> (p0->Dup()), sumDim - 1, false);
        case GDL_ULONG64: return total_over_dim_cu_template<DULong64GDL, DULong64>(static_cast<DULong64GDL*> (p0->Dup()), sumDim - 1, false);
        case GDL_FLOAT: return total_over_dim_cu_template<DFloatGDL, DFloat>(static_cast<DFloatGDL*> (p0->Dup()), sumDim - 1, nan);
        case GDL_DOUBLE: return total_over_dim_cu_template<DDoubleGDL, DDouble>(static_cast<DDoubleGDL*> (p0->Dup()), sumDim - 1, nan);
        case GDL_COMPLEX: return total_over_dim_cu_template<DComplexGDL, DComplex>(static_cast<DComplexGDL*> (p0->Dup()), sumDim - 1, nan);
        case GDL_COMPLEXDBL: return total_over_dim_cu_template<DComplexDblGDL, DComplexDbl>(static_cast<DComplexDblGDL*> (p0->Dup()), sumDim - 1, nan);
        default: assert(false);
        }
      }
    }
    // Next, Integer Aritmetic
    if (useIntegerArithmetic) {
      if (!cumulative) {
        switch (p0->Type()) {
        case GDL_ULONG64: return total_over_dim_template<DULong64GDL>(static_cast<DULong64GDL*> (p0), srcDim, sumDim - 1, false);
        case GDL_LONG64: return total_over_dim_template<DLong64GDL>(static_cast<DLong64GDL*> (p0), srcDim, sumDim - 1, false);
          // We use GDL_LONG64 unless the input is GDL_ULONG64
        case GDL_BYTE:
        case GDL_INT:
        case GDL_UINT:
        case GDL_LONG:
        case GDL_ULONG:
        case GDL_FLOAT:
        case GDL_DOUBLE:
        case GDL_COMPLEX:
        case GDL_COMPLEXDBL:
          // Conver to Long64
        {
          DLong64GDL* p0L64 = static_cast<DLong64GDL*> (p0->Convert2(GDL_LONG64, BaseGDL::COPY));
          Guard<DLong64GDL> guard(p0L64);
          return total_over_dim_template<DLong64GDL>(p0L64, srcDim, sumDim - 1, false);
        }
        default: assert(false);
        }

      } else {
        switch (p0->Type()) {
        case GDL_ULONG64: return total_over_dim_cu_template<DULong64GDL,DULong64>(static_cast<DULong64GDL*> (p0->Dup()), sumDim - 1, false);
        case GDL_LONG64: return total_over_dim_cu_template<DLong64GDL,DLong64>(static_cast<DLong64GDL*> (p0->Dup()), sumDim - 1, false);
        case GDL_BYTE:
        case GDL_INT:
        case GDL_UINT:
        case GDL_LONG:
        case GDL_ULONG:
        case GDL_FLOAT:
        case GDL_DOUBLE:
        case GDL_COMPLEX:
        case GDL_COMPLEXDBL:
        {
          DLong64GDL* p0L64 = static_cast<DLong64GDL*> (p0->Convert2(GDL_LONG64, BaseGDL::COPY));
          return total_over_dim_cu_template<DLong64GDL, DLong64>(p0L64, sumDim - 1, false);
        }
        default: assert(false);
        }
      }
    } // integer result

    // Next, upgrade single values, and downgrade result if needed
    if (doublePrecision) {
        if (!cumulative) {
        switch (p0->Type()) {
        case GDL_DOUBLE: return total_over_dim_template<DDoubleGDL>(static_cast<DDoubleGDL*> (p0), srcDim, sumDim - 1, nan);
        case GDL_COMPLEXDBL: return total_over_dim_template<DComplexDblGDL>(static_cast<DComplexDblGDL*> (p0), srcDim, sumDim - 1, nan);
          // We use GDL_DOUBLE for others
        case GDL_FLOAT:
          // Conver to Double
        {
          DDoubleGDL* p0Double = static_cast<DDoubleGDL*> (p0->Convert2(GDL_DOUBLE, BaseGDL::COPY));
          Guard<DDoubleGDL> guard(p0Double);
          return total_over_dim_template<DDoubleGDL>(p0Double, srcDim, sumDim - 1, nan);
        }
        case GDL_ULONG64:
        case GDL_LONG64:
        case GDL_BYTE:
        case GDL_INT:
        case GDL_UINT:
        case GDL_LONG:
        case GDL_ULONG:
          // Conver to Double
        {
          DDoubleGDL* p0Double = static_cast<DDoubleGDL*> (p0->Convert2(GDL_DOUBLE, BaseGDL::COPY));
          Guard<DDoubleGDL> guard(p0Double);
          return total_over_dim_template<DDoubleGDL>(p0Double, srcDim, sumDim - 1, false);
        }
        case GDL_COMPLEX:
        {
          DComplexDblGDL* p0Double = static_cast<DComplexDblGDL*> (p0->Convert2(GDL_COMPLEXDBL, BaseGDL::COPY));
          Guard<DComplexDblGDL> guard(p0Double);
          return total_over_dim_template<DComplexDblGDL>(p0Double, srcDim, sumDim - 1, nan);
        }
        default: assert(false);
        }
      } else {
        switch (p0->Type()) {
        case GDL_DOUBLE: return total_over_dim_cu_template<DDoubleGDL, DDouble>(static_cast<DDoubleGDL*> (p0->Dup()), sumDim - 1, nan);
        case GDL_COMPLEXDBL: return total_over_dim_cu_template<DComplexDblGDL, DComplexDbl>(static_cast<DComplexDblGDL*> (p0->Dup()), sumDim - 1, nan);
          // We use GDL_DOUBLE for others
        case GDL_FLOAT:
          // Conver to Double
        {
          DDoubleGDL* p0Double = static_cast<DDoubleGDL*> (p0->Convert2(GDL_DOUBLE, BaseGDL::COPY));
          return total_over_dim_cu_template<DDoubleGDL, DDouble>(p0Double, sumDim - 1, nan);
        }
        case GDL_ULONG64:
        case GDL_LONG64:
        case GDL_BYTE:
        case GDL_INT:
        case GDL_UINT:
        case GDL_LONG:
        case GDL_ULONG:
          // Conver to Double
        {
          DDoubleGDL* p0Double = static_cast<DDoubleGDL*> (p0->Convert2(GDL_DOUBLE, BaseGDL::COPY));
          return total_over_dim_cu_template<DDoubleGDL, DDouble>(p0Double, sumDim - 1, false);
        }
        case GDL_COMPLEX:
        {
          DComplexDblGDL* p0Cpx = static_cast<DComplexDblGDL*> (p0->Convert2(GDL_COMPLEXDBL, BaseGDL::COPY));
          return total_over_dim_cu_template<DComplexDblGDL, DComplexDbl>(p0Cpx, sumDim - 1, nan);
        }
        default: assert(false);
        }
      }
    }// promote to double
    else { //does not promote, but eventually downgrade double results if downgradeDoubleResult is true
      if (!cumulative) {
        switch (p0->Type()) {
        case GDL_FLOAT: return total_over_dim_template<DFloatGDL>(static_cast<DFloatGDL*> (p0), srcDim, sumDim - 1, nan);
        case GDL_DOUBLE:
        {
          if (downgradeDoubleResult) {
            return (total_over_dim_template<DDoubleGDL>(static_cast<DDoubleGDL*> (p0), srcDim, sumDim - 1, nan))->Convert2(GDL_FLOAT, BaseGDL::COPY);
          } else return total_over_dim_template<DDoubleGDL>(static_cast<DDoubleGDL*> (p0), srcDim, sumDim - 1, nan);
        }
        case GDL_COMPLEX: return total_over_dim_template<DComplexGDL>(static_cast<DComplexGDL*> (p0), srcDim, sumDim - 1, nan);
        case GDL_COMPLEXDBL: if (downgradeDoubleResult) {
            return (total_over_dim_template<DComplexDblGDL>(static_cast<DComplexDblGDL*> (p0), srcDim, sumDim - 1, nan))->Convert2(GDL_COMPLEX, BaseGDL::COPY);
          } else return total_over_dim_template<DComplexDblGDL>(static_cast<DComplexDblGDL*> (p0), srcDim, sumDim - 1, nan);
          // convert to double, total_over_dim then return double or float...
        case GDL_ULONG64:
        case GDL_LONG64:
        {
          DDoubleGDL* p0Double = static_cast<DDoubleGDL*> (p0->Convert2(GDL_DOUBLE, BaseGDL::COPY));
          Guard<DDoubleGDL> guard(p0Double);
          if (downgradeDoubleResult) {
            return (total_over_dim_template<DDoubleGDL>(p0Double, srcDim, sumDim - 1, false))->Convert2(GDL_FLOAT, BaseGDL::COPY);
          } else return total_over_dim_template<DDoubleGDL>(p0Double, srcDim, sumDim - 1, false);
        }
          // We use GDL_FLOAT for others
        case GDL_BYTE:
        case GDL_INT:
        case GDL_UINT:
        case GDL_LONG:
        case GDL_ULONG:
        {
          DFloatGDL* p0Single = static_cast<DFloatGDL*> (p0->Convert2(GDL_FLOAT, BaseGDL::COPY));
          Guard<DFloatGDL> guard(p0Single);
          return total_over_dim_template<DFloatGDL>(p0Single, srcDim, sumDim - 1, false);
        }
        default: assert(false);
        }
      } else {
        switch (p0->Type()) {
        case GDL_FLOAT: return total_over_dim_cu_template<DFloatGDL, DFloat>(static_cast<DFloatGDL*> (p0->Dup()), sumDim - 1, nan);
        case GDL_DOUBLE:
        {
          if (downgradeDoubleResult) {
            DDoubleGDL* tmp = static_cast<DDoubleGDL*> (total_over_dim_cu_template<DDoubleGDL, DDouble>(static_cast<DDoubleGDL*> (p0->Dup()), sumDim - 1, nan));
            Guard<DDoubleGDL> guard(tmp);
            return tmp->Convert2(GDL_FLOAT, BaseGDL::COPY);
          } else return total_over_dim_cu_template<DDoubleGDL, DDouble>(static_cast<DDoubleGDL*> (p0->Dup()), sumDim - 1, nan);
        }
        case GDL_COMPLEX: return total_over_dim_cu_template<DComplexGDL, DComplex>(static_cast<DComplexGDL*> (p0->Dup()), sumDim - 1, nan);
        case GDL_COMPLEXDBL: if (downgradeDoubleResult) {
            DComplexDblGDL* tmp = static_cast<DComplexDblGDL*> (total_over_dim_cu_template<DComplexDblGDL, DComplexDbl>(static_cast<DComplexDblGDL*> (p0->Dup()), sumDim - 1, nan));
            Guard<DComplexDblGDL> guard(tmp);
            return tmp->Convert2(GDL_COMPLEX, BaseGDL::COPY);
          } else return total_over_dim_cu_template<DComplexDblGDL, DComplexDbl>(static_cast<DComplexDblGDL*> (p0->Dup()), sumDim - 1, nan);
          // convert to double, total_over_dim then return double or float...
        case GDL_ULONG64:
        case GDL_LONG64:
        {
          DDoubleGDL* p0Double = static_cast<DDoubleGDL*> (p0->Convert2(GDL_DOUBLE, BaseGDL::COPY));
          if (downgradeDoubleResult) {
            Guard<DDoubleGDL> guard(p0Double);
            return (total_over_dim_cu_template<DDoubleGDL, DDouble>(p0Double, sumDim - 1, false))->Convert2(GDL_FLOAT, BaseGDL::COPY);
          } else return total_over_dim_cu_template<DDoubleGDL, DDouble>(p0Double, sumDim - 1, false);
        }
          // We use GDL_FLOAT for others
        case GDL_BYTE:
        case GDL_INT:
        case GDL_UINT:
        case GDL_LONG:
        case GDL_ULONG:
        {
          DFloatGDL* p0Single = static_cast<DFloatGDL*> (p0->Convert2(GDL_FLOAT, BaseGDL::COPY));
          return total_over_dim_cu_template<DFloatGDL, DFloat>(p0Single, sumDim - 1, false);
        }
        default: assert(false);
        }
      }
    }
    assert(false);
    return NULL;
  }


  // PRODUCT performance priorities, which decide the trade-offs below:
  // - Tune for AVX2 (x86-64-v3) and AArch64 NEON. A choice that is faster
  //   there wins even if a build for plain x86-64 (SSE2 only) gets slower.
  // - Clean data first: NaN and Inf are exceptions. /NAN should cost clean
  //   data (almost) nothing; data with missing values may take a slower path.
  // - The result must not depend on the number of threads.
  // Real products are free of FMA contraction (nothing to fuse). Complex
  // multiplication may be contracted (gcc's default where FMA exists), and
  // not alike in every kernel: complex /NAN may then differ in the last bit
  // from PRODUCT of the data with ones for the missing values. On clean
  // data, lazy /NAN runs only the plain kernel, as PRODUCT without /NAN does
  // (cumulative products in place or along long contiguous lines skip
  // missing values at once).

  // Keeps a kernel out of line where, inlined, the loop around it would leave
  // its multiplications too few registers.
#if defined(__GNUC__)
#define PRODUCT_NOINLINE __attribute__((noinline))
#else
#define PRODUCT_NOINLINE
#endif

  // All ones if x is finite, else zero: an integer compare of the exponent
  // field, the fastest form with AVX2 and NEON. A finiteness test can still
  // become a vector FP compare that raises FE_INVALID on a quiet NaN: gcc's
  // CMPNLEPD for std::isfinite, and LLVM's FCMGT on AArch64 for any form of
  // this bit test (the shift/add form included). product_nan clears it.
  template<class T>
  using ProductBits = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;

  template<class T>
  std::enable_if_t<std::is_floating_point<T>::value, ProductBits<T>> product_finite_mask(T x) {
    static_assert(std::numeric_limits<T>::is_iec559, "IEEE 754 floating point expected");
    using Bits = ProductBits<T>;
    constexpr int fraction = std::numeric_limits<T>::digits - 1;
    constexpr Bits exponent = ((Bits(1) << (8 * sizeof(T) - 1 - fraction)) - 1) << fraction;
    Bits bits;
    std::memcpy(&bits, &x, sizeof(bits));
    return -static_cast<Bits>((bits & exponent) != exponent);
  }

  template<class T>
  ProductBits<T> product_finite_mask(std::complex<T> x) {
    return product_finite_mask(x.real()) & product_finite_mask(x.imag());
  }

  template<class T>
  bool product_finite(T x) {
    return product_finite_mask(x) != 0;
  }

  // The bits of x where keep is set, else those of other.
  template<class T, class Bits>
  T product_select(T x, Bits keep, T other) {
    static_assert(sizeof(T) == sizeof(Bits), "mask must match the floating-point representation");
    Bits bits, replacement;
    std::memcpy(&bits, &x, sizeof(bits));
    std::memcpy(&replacement, &other, sizeof(replacement));
    bits = (bits & keep) | (replacement & ~keep);
    std::memcpy(&x, &bits, sizeof(bits));
    return x;
  }

  // /NAN: a nonfinite factor counts as 1.
  template<class T>
  T product_factor(T x) {
    return product_select(x, product_finite_mask(x), T(1));
  }

  // A complex factor counts as 1 if either component is nonfinite.
  template<class T>
  std::complex<T> product_factor(std::complex<T> x) {
    const auto keep = product_finite_mask(x);
    return {product_select(x.real(), keep, T(1)), product_select(x.imag(), keep, T(0))};
  }

  template<class T>
  std::enable_if_t<!std::is_integral<T>::value, T> product_multiply(T a, T b) {
    return a * b;
  }

  template<class T>
  std::enable_if_t<std::is_integral<T>::value, T> product_multiply(T a, T b) {
    // Keep the low bits on overflow, including after promotion of 16-bit operands.
    using Word = std::make_unsigned_t<decltype(+a)>;
    return static_cast<T>(static_cast<Word>(a) * static_cast<Word>(b));
  }

  // For a lazy /NAN reduction, first multiply every value as if none were
  // missing (plain), with the code of a product without /NAN. A finite
  // product proves all its factors were finite, since NaN and infinity
  // propagate through multiplication. Retry nonfinite blocks with each
  // missing factor replaced by one, in the same order: to the bit for real
  // data, and for complex data where both kernels contract alike.
  template<class Plain, class Skip>
  struct ProductLazy {
    Plain plain;
    Skip skip;
  };

  template<class Plain, class Skip>
  ProductLazy<Plain, Skip> product_lazy(Plain plain, Skip skip) {
    return {plain, skip};
  }

  // value(i): element i of the input, as a factor of the result type.
  template<class Value, class Data, class Factor>
  auto product_loader(const Data* data, Factor factor) {
    return [data, factor](SizeT i) { return static_cast<Value>(factor(data[i])); };
  }

  template<class Value, class Data, class Plain, class Skip>
  auto product_loader(const Data* data, ProductLazy<Plain, Skip> factor) {
    return product_lazy(product_loader<Value>(data, factor.plain), product_loader<Value>(data, factor.skip));
  }

  // 1 * x, to the bit as product_multiply(Value(1), x) gives it, so that a
  // product can start from its first factor: a multiplication fewer in each
  // short product.
  template<class T>
  T product_one_times(T x) {
    return x;
  }

  // (1 + 0i)(c + di) is (1c - 0d) + (1d + 0c)i, with the recovery of C99
  // Annex G where both parts are NaN.
  template<class T>
  std::complex<T> product_one_times(std::complex<T> x) {
    const T re = x.real() - T(0) * x.imag();
    const T im = x.imag() + T(0) * x.real();
    if (std::isnan(re) && std::isnan(im)) return std::complex<T>(1) * x;
    return {re, im};
  }

  template<class Value, class Load>
  Value product_serial(SizeT first, SizeT end, const Load& value) {
    if (first == end) return Value(1);
    Value product = product_one_times(value(first));
    for (SizeT i = first + 1; i < end; ++i) product = product_multiply(product, value(i));
    return product;
  }

  // The products of short contiguous lines first ... end - 1, four lines at
  // a time: the same products as product_serial gives, with a quarter of the
  // loop branches and four chains of multiplications to overlap. note(p)
  // sees each product p.
  template<class Value, class Load, class Note>
  void product_short_lines(Value* dest, SizeT first, SizeT end, SizeT length, const Load& value, const Note& note) {
    SizeT i = first;
    for (; end - i >= 4; i += 4) {
      const SizeT s = i * length;
      Value a = product_one_times(value(s));
      Value b = product_one_times(value(s + length));
      Value c = product_one_times(value(s + 2 * length));
      Value d = product_one_times(value(s + 3 * length));
      for (SizeT k = 1; k < length; ++k) {
        a = product_multiply(a, value(s + k));
        b = product_multiply(b, value(s + length + k));
        c = product_multiply(c, value(s + 2 * length + k));
        d = product_multiply(d, value(s + 3 * length + k));
      }
      dest[i] = a;
      dest[i + 1] = b;
      dest[i + 2] = c;
      dest[i + 3] = d;
      note(a);
      note(b);
      note(c);
      note(d);
    }
    for (; i < end; ++i) {
      dest[i] = product_serial<Value>(i * length, (i + 1) * length, value);
      note(dest[i]);
    }
  }

  template<class Value, class Load>
  void product_short_lines(Value* dest, SizeT first, SizeT end, SizeT length, const Load& value) {
    product_short_lines(dest, first, end, length, value, [](const Value&) {});
  }

  // Integer products vectorize as written, from an aligned start.
  template<class Value, class Load>
  Value product_range(SizeT first, SizeT end, SizeT, const Load& value, std::true_type) {
    Value product(1);
    for (SizeT i = first; i < end; ++i) product = product_multiply(product, value(i));
    return product;
  }

  // Floating-point multiplication is not associative, so a single running
  // product is one long chain of dependent multiplications. Sixteen partial
  // products let the multiplications overlap and fill the vector registers
  // on long lines. The tail gets four products of its own. Short lines keep
  // their input order, including intermediate rounding and overflow.
  constexpr int productLanes = 16;

  template<class Value, class Load>
  void product_lanes(Value (&part)[productLanes], SizeT first, SizeT end, const Load& value) {
    for (SizeT i = first; i < end; i += productLanes) {
      // Without this, gcc -O2 keeps part[] in memory.
#pragma GCC unroll 16
      for (int k = 0; k < productLanes; ++k) part[k] *= value(i + k);
    }
  }

  // Constant lane indices only: a lane picked at run time keeps the lanes in
  // memory, a store-forwarding stall on every short line.
  template<class Value>
  Value product_combine(Value (&part)[productLanes]) {
#pragma GCC unroll 4
    for (int width = productLanes / 2; width > 0; width /= 2) {
#pragma GCC unroll 8
      for (int k = 0; k < width; ++k) part[k] *= part[k + width];
    }
    return part[0];
  }

  template<class Value, class Load>
  Value product_four(SizeT first, SizeT end, const Load& value) {
    Value a(1), b(1), c(1), d(1);
    SizeT i = first;
    for (; end - i >= 4; i += 4) {
      a *= value(i);
      b *= value(i + 1);
      c *= value(i + 2);
      d *= value(i + 3);
    }
    for (; i < end; ++i) a *= value(i);
    return (a * b) * (c * d);
  }

  template<class Value, class Load>
  Value product_range(SizeT first, SizeT end, SizeT serialLimit, const Load& value, std::false_type) {
    if (end - first < serialLimit) return product_serial<Value>(first, end, value);
    Value part[productLanes];
#pragma GCC unroll 16
    for (int k = 0; k < productLanes; ++k) part[k] = Value(1);
    const SizeT whole = end - (end - first) % productLanes;
    product_lanes(part, first, whole, value);
    const Value lanes = product_combine(part);
    if (whole == end) return lanes;
    return lanes * product_four<Value>(whole, end, value);
  }

  template<class Value, int N>
  bool product_all_finite(const Value (&part)[N]) {
    auto keep = product_finite_mask(part[0]);
#pragma GCC unroll 16
    for (int k = 1; k < N; ++k) keep &= product_finite_mask(part[k]);
    return keep != 0;
  }

  // The same products as the range above (see ProductLazy). The partial
  // products are checked after every block of productBlockSize values, so a
  // missing value costs that block again, not the whole range.
  constexpr SizeT productBlockSize = 1024;
  static_assert(productBlockSize % productLanes == 0, "blocks must hold whole groups of lanes");
  // Sparse missing values seldom fill this many blocks in a row: a block of
  // 1024 values with one missing in 3000 has a missing value 29% of the time.
  // Complex data give up sooner: a plain pass through missing values is slow
  // there (see product_nan), and skipping them costs about 1.6 times a plain
  // pass, where real data pay about 4 times.
  template<class Value>
  constexpr int productMissingRun = std::is_arithmetic<Value>::value ? 8 : 2;

  template<class Value, class Plain, class Skip>
  Value product_range(SizeT first, SizeT end, SizeT serialLimit, const ProductLazy<Plain, Skip>& lazy, std::false_type) {
    if (end - first < serialLimit) {
      const Value product = product_serial<Value>(first, end, lazy.plain);
      if (product_finite(product)) return product;
      return product_serial<Value>(first, end, lazy.skip);
    }
    Value part[productLanes];
#pragma GCC unroll 16
    for (int k = 0; k < productLanes; ++k) part[k] = Value(1);
    const SizeT whole = end - (end - first) % productLanes;
    // Once set, the rest skips missing values at once instead of trying
    // every block twice. Set when a block still has a nonfinite partial
    // product after skipping its missing values (an overflow: the product is
    // not finite), or after productMissingRun blocks in a row held missing
    // values (dense missing data, where every block is multiplied twice).
    bool masked = false;
    int run = 0;
    for (SizeT i = first; i < whole;) {
      const SizeT stop = masked ? whole : i + std::min(productBlockSize, whole - i);
      if (masked) {
        product_lanes(part, i, stop, lazy.skip);
      } else {
        Value saved[productLanes];
#pragma GCC unroll 16
        for (int k = 0; k < productLanes; ++k) saved[k] = part[k];
        product_lanes(part, i, stop, lazy.plain);
        if (product_all_finite(part)) {
          run = 0;
        } else {
#pragma GCC unroll 16
          for (int k = 0; k < productLanes; ++k) part[k] = saved[k];
          product_lanes(part, i, stop, lazy.skip);
          masked = ++run == productMissingRun<Value> || !product_all_finite(part);
        }
      }
      i = stop;
    }
    const Value lanes = product_combine(part);
    if (whole == end) return lanes;
    if (masked) return lanes * product_four<Value>(whole, end, lazy.skip);
    Value rest = product_four<Value>(whole, end, lazy.plain);
    if (!product_finite(rest)) rest = product_four<Value>(whole, end, lazy.skip);
    return lanes * rest;
  }

  // Run work(0) ... work(count - 1) on the threads. PRODUCT's exception guard
  // observes only the calling thread: collect the exceptions of the workers,
  // leaving their previous flags intact.
  template<class Work>
  void product_parallel_for(SizeT count, int threads, const Work& work) {
    if (threads == 1) {
      for (SizeT i = 0; i < count; ++i) work(i);
      return;
    }
    constexpr int mask = FE_INVALID | FE_OVERFLOW | FE_UNDERFLOW;
    int raised = 0;
    TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel num_threads(threads) reduction(|:raised)
    {
      std::fexcept_t saved;
      std::fegetexceptflag(&saved, mask);
      std::feclearexcept(mask);
#pragma omp for
      for (OMPInt i = 0; i < static_cast<OMPInt>(count); ++i) work(i);
      raised |= std::fetestexcept(mask);
      std::fesetexceptflag(&saved, mask);
    }
    if (raised) std::feraiseexcept(raised);
  }

  // Chunks of a fixed size, combined in order: the threads share them, and
  // the product is the same on any number of threads (chunks sized by the
  // thread count would round, and overflow, differently on each).
  constexpr SizeT productChunkSize = 16 * productBlockSize;
  static_assert(productChunkSize % productBlockSize == 0, "chunks must hold whole blocks");

  template<class Value, class RangeProduct>
  Value product_chunks(SizeT count, const RangeProduct& multiply) {
    const SizeT chunks = (count + productChunkSize - 1) / productChunkSize;
    if (chunks == 1) return multiply(0, count);

    std::vector<Value> partials(chunks);
    const int threads = static_cast<int>(std::min<SizeT>(parallelize(count), chunks));
    product_parallel_for(chunks, threads, [&](SizeT i) {
      const SizeT first = i * productChunkSize;
      partials[i] = multiply(first, std::min(first + productChunkSize, count));
    });
    Value product = partials[0];
    for (SizeT i = 1; i < chunks; ++i) product = product_multiply(product, partials[i]);
    return product;
  }

  // The product of each contiguous line. Lines are independent: many lines
  // share the threads, and each line gives the same result on any number.
  template<class Value, class Load>
  void product_reduce_lines(Value* dest, SizeT lines, SizeT length, int threads, SizeT serialLimit, const Load& value) {
    const auto line = [&](SizeT i) {
      dest[i] = product_range<Value>(i * length, (i + 1) * length, serialLimit, value, std::is_integral<Value>());
    };
    product_parallel_for(lines, threads, line);
  }

  template<class Value, class Load>
  void product_lines(Value* dest, SizeT lines, SizeT length, int threads, SizeT serialLimit, const Load& value) {
    if (length >= serialLimit) return product_reduce_lines(dest, lines, length, threads, serialLimit, value);
    // Blocks of short lines (about productBlockSize values) share the threads.
    const SizeT block = std::max<SizeT>(4, productBlockSize / length);
    const SizeT blocks = (lines + block - 1) / block;
    product_parallel_for(blocks, static_cast<int>(std::min<SizeT>(threads, blocks)), [&](SizeT b) {
      product_short_lines(dest, b * block, std::min(lines, (b + 1) * block), length, value);
    });
  }

  constexpr SizeT productProbeSize = 64;

  // Whether some value of first ... end - 1 is missing.
  template<class Value, class Load>
  bool product_missing(SizeT first, SizeT end, const Load& value) {
    auto keep = product_finite_mask(Value(1));
    for (SizeT i = first; i < end; ++i) keep &= product_finite_mask(value(i));
    return !keep;
  }

  // /NAN along contiguous lines (see ProductLazy), a block of lines (about
  // productBlockSize values) at a time: multiply them plainly, then again
  // those whose product is not finite, one by one if they are few, else all.
  // Testing every line as it is multiplied would cost short lines more.
  // Chunks of blocks share the threads, and as in product_range the rest of
  // a chunk skips missing values at once after productMissingRun blocks in a
  // row with missing values. A complex chunk skips them from its start if
  // its first productMissingRun blocks have missing values, tested on their
  // input just before multiplying it: a plain pass through missing complex
  // values is slow (see product_nan), much slower than the test, while real
  // values cost no more there than in the test. The input alone decides,
  // and a line gives the same result on any number of threads.
  template<class Value, class Plain, class Skip>
  void product_lines(Value* dest, SizeT lines, SizeT length, int threads, SizeT serialLimit,
                     const ProductLazy<Plain, Skip>& lazy) {
    // Long lines check one block at a time already.
    if (length > productBlockSize)
      return product_reduce_lines(dest, lines, length, threads, serialLimit, lazy);
    const auto multiply = [&](SizeT first, SizeT end, const auto& value) {
      if (length < serialLimit) return product_short_lines(dest, first, end, length, value);
      for (SizeT i = first; i < end; ++i)
        dest[i] = product_range<Value>(i * length, (i + 1) * length, serialLimit, value, std::false_type());
    };
    // Multiply plainly; whether every product is finite.
    const auto finite = [&](SizeT first, SizeT end) {
      if (length >= serialLimit) {
        multiply(first, end, lazy.plain);
        return !product_missing<Value>(first, end, [&](SizeT i) { return dest[i]; });
      }
      auto keep = product_finite_mask(Value(1));
      product_short_lines(dest, first, end, length, lazy.plain, [&](const Value& p) { keep &= product_finite_mask(p); });
      return keep != 0;
    };
    const SizeT block = productBlockSize / length;
    const SizeT chunk = block * (productChunkSize / productBlockSize);
    const SizeT chunks = (lines + chunk - 1) / chunk;
    // Only a missing value among the first values of a chunk tests its blocks.
    product_parallel_for(chunks, static_cast<int>(std::min<SizeT>(threads, chunks)), [&](SizeT c) {
      const SizeT start = c * chunk;
      const SizeT last = std::min(lines, start + chunk);
      if (!std::is_arithmetic<Value>::value && product_missing<Value>(
            start * length, std::min(last * length, start * length + productProbeSize), lazy.plain)) {
        SizeT first = start;
        int dense = 0;
        for (; first < last && dense < productMissingRun<Value>; first += block, ++dense)
          if (!product_missing<Value>(first * length, std::min(last, first + block) * length, lazy.plain)) break;
        if (dense == productMissingRun<Value> || first >= last) return multiply(start, last, lazy.skip);
      }
      int run = 0;
      for (SizeT first = start; first < last; first += block) {
        if (run == productMissingRun<Value>) return multiply(first, last, lazy.skip);
        const SizeT end = std::min(last, first + block);
        if (finite(first, end)) {
          run = 0;
          continue;
        }
        SizeT missing = 0;
        for (SizeT i = first; i < end; ++i) missing += !product_finite(dest[i]);
        run = missing ? run + 1 : 0;
        if (missing > (end - first) / 8) {
          multiply(first, end, lazy.skip);
        } else if (missing) {
          for (SizeT i = first; i < end; ++i)
            if (!product_finite(dest[i])) multiply(i, i + 1, lazy.skip);
        }
      }
    });
  }

  // Calls work(std::integral_constant<int, Stride>()) for a stride short
  // enough to keep a row in registers, else work(std::integral_constant<int, 0>()).
  template<bool Cumulative, int Stride = 2, class Work>
  std::enable_if_t<(Stride > (Cumulative ? 4 : 8))> product_with_stride(SizeT, const Work& work) {
    work(std::integral_constant<int, 0>());
  }

  template<bool Cumulative, int Stride = 2, class Work>
  std::enable_if_t<(Stride <= (Cumulative ? 4 : 8))> product_with_stride(SizeT stride, const Work& work) {
    if (stride == Stride) return work(std::integral_constant<int, Stride>());
    product_with_stride<Cumulative, Stride + 1>(stride, work);
  }

  // A fresh slab starts each running product at its first factor (times one,
  // for a reduction): filling the accumulators with one instead becomes a
  // call to memset_pattern16 per slab on macOS. A later span continues from
  // the previous output row.
  template<bool Cumulative, bool Fresh, class Value, class Load, int Stride>
  void product_rows_run(Value* dest, SizeT out, SizeT row, SizeT end, SizeT, const Load& value,
                        std::integral_constant<int, Stride>) {
    Value product[Stride];
#pragma GCC unroll 8
    for (int j = 0; j < Stride; ++j) {
      if (Fresh) {
        product[j] = Cumulative ? value(row + j) : product_one_times(value(row + j));
        if (Cumulative) dest[row + j] = product[j];
      } else {
        product[j] = Cumulative ? dest[row - Stride + j] : dest[out + j];
      }
    }
    if (Fresh) row += Stride;
    for (; row < end; row += Stride) {
#pragma GCC unroll 8
      for (int j = 0; j < Stride; ++j) {
        product[j] = product_multiply(product[j], value(row + j));
        if (Cumulative) dest[row + j] = product[j];
      }
    }
    if (!Cumulative) {
#pragma GCC unroll 8
      for (int j = 0; j < Stride; ++j) dest[out + j] = product[j];
    }
  }

  template<bool Cumulative, class Value, class Load>
  void product_rows_run(Value* dest, SizeT out, SizeT row, SizeT end, SizeT stride, const Load& value,
                        std::integral_constant<int, 0>) {
    // Complex prefixes up to stride 31 also stay in registers below: a store
    // and a load of each one on its chain cost more than the stores lost in
    // storage order, and leave the speed to how loads are predicted to alias.
    if (Cumulative && stride >= (std::is_arithmetic<Value>::value ? 16 : 32)) {
      // Write wide prefixes in storage order so stores stay contiguous.
      for (SizeT i = row; i < end; ++i) dest[i] = product_multiply(dest[i - stride], value(i));
      return;
    }
    // Keep each running product in a register for four rows: one row at a
    // time, a store and a load of it lie on the chain of multiplications.
    const SizeT batchEnd = end - ((end - row) / stride % 4) * stride;
    for (; row < batchEnd; row += 4 * stride) {
      Value* running = Cumulative ? dest + row - stride : dest + out;
      for (SizeT j = 0; j < stride; ++j) {
        Value product = running[j];
        for (SizeT k = 0; k < 4; ++k) {
          const SizeT i = row + k * stride + j;
          product = product_multiply(product, value(i));
          if (Cumulative) dest[i] = product;
        }
        if (!Cumulative) running[j] = product;
      }
    }
    for (; row < end; row += stride) {
      const Value* running = Cumulative ? dest + row - stride : dest + out;
      Value* next = Cumulative ? dest + row : dest + out;
      for (SizeT j = 0; j < stride; ++j) next[j] = product_multiply(running[j], value(row + j));
    }
  }

  // Rows [row, end) of the slab that starts at element start. Its first row
  // starts the running products.
  template<bool Cumulative, class Value, class Load>
  void product_rows_part(Value* dest, SizeT start, SizeT out, SizeT row, SizeT end, SizeT stride,
                         const Load& value, std::integral_constant<int, 0> wide) {
    if (row == start) {
      if (Cumulative) {
        for (SizeT j = 0; j < stride; ++j) dest[start + j] = value(start + j);
        row += stride;
      } else {
        std::fill_n(dest + out, stride, Value(1));
      }
    }
    product_rows_run<Cumulative>(dest, out, row, end, stride, value, wide);
  }

  // Intersect [first, last) with each slab it touches. Wide rows keep their
  // running products in the output array between groups of rows.
  template<bool Cumulative, class Value, class Load>
  PRODUCT_NOINLINE void product_rows_span(Value* dest, SizeT first, SizeT last, SizeT slab, SizeT stride,
                                          const Load& value, std::integral_constant<int, 0> wide) {
    const SizeT begin = first - first % slab;
    for (SizeT start = begin, out = begin / slab * stride; start < last; start += slab, out += stride)
      product_rows_part<Cumulative>(dest, start, out, std::max(first, start), std::min(last, start + slab),
                                    stride, value, wide);
  }

  // Short rows fit in registers. Peel a partial slab at each end so the
  // inner loop for whole slabs starts with fresh accumulators every time.
  template<bool Cumulative, class Value, class Load, int Stride>
  PRODUCT_NOINLINE void product_rows_span(Value* dest, SizeT first, SizeT last, SizeT slab, SizeT stride,
                                          const Load& value, std::integral_constant<int, Stride> narrow) {
    SizeT out = first / slab * Stride;
    const SizeT offset = first % slab;
    if (offset) {
      const SizeT end = std::min(last, first - offset + slab);
      product_rows_run<Cumulative, false>(dest, out, first, end, stride, value, narrow);
      if (end == last) return;
      first = end;
      out += Stride;
    }
    const SizeT wholeEnd = last - last % slab;
    for (; first < wholeEnd; first += slab, out += Stride)
      product_rows_run<Cumulative, true>(dest, out, first, first + slab, stride, value, narrow);
    if (first < last)
      product_rows_run<Cumulative, true>(dest, out, first, last, stride, value, narrow);
  }

  template<bool Cumulative, class Value, class Load>
  void product_rows(Value* dest, SizeT count, SizeT length, SizeT stride, const Load& value) {
    product_with_stride<Cumulative>(stride, [&](auto narrow) {
      product_rows_span<Cumulative>(dest, 0, count, stride * length, stride, value, narrow);
    });
  }

  // /NAN along strided lines (see ProductLazy), a span at a time: a block of
  // rows of a slab, or whole slabs adding up to about a block. A missing
  // value costs its span again, not the rest of its line, which for complex
  // data would multiply a NaN all along (see product_nan). The lines of a
  // span whose running product is not finite are multiplied again, skipping
  // missing values: one by one if they are few (a strided line alone touches
  // a cache line per element), else all with the vector code. As for
  // contiguous data, an overflow in a retried span or productMissingRun
  // consecutive retries makes the rest filter missing values from the start.
  template<bool Cumulative, class Value, class Plain, class Skip>
  void product_rows(Value* dest, SizeT count, SizeT length, SizeT stride, const ProductLazy<Plain, Skip>& lazy) {
    product_with_stride<Cumulative>(stride, [&](auto narrow) {
      const SizeT slab = stride * length;
      // About productBlockSize values, and enough rows that checking and
      // saving the running products of wide rows costs little. A span of
      // cumulative lines starts from the products the span before has just
      // stored, which costs about as much as multiplying 200 values: their
      // spans are longer.
      const SizeT size = Cumulative ? productChunkSize : productBlockSize;
      const SizeT block = std::max<SizeT>(size / stride, 64) * stride;
      const SizeT slabs = slab < block ? block / slab : 1;
      std::vector<Value> saved(!Cumulative && block < slab ? stride : 0);
      int run = 0;
      for (SizeT first = 0; first < count;) {
        const SizeT start = first - first % slab;
        const SizeT last = slab < block ? std::min(count, first + slabs * slab) : std::min(first + block, start + slab);
        // A plain pass can propagate a missing complex factor down a whole
        // line. If both halves of a short input probe contain missing values,
        // filter this span on the first pass. A clean probe still uses the
        // output check below, so a missing factor anywhere is handled.
        if (!std::is_arithmetic<Value>::value && stride >= productProbeSize && last - first >= productBlockSize) {
          const SizeT middle = first + productProbeSize / 2;
          if (product_missing<Value>(first, middle, lazy.plain) &&
              product_missing<Value>(middle, first + productProbeSize, lazy.plain)) {
            product_rows_span<Cumulative>(dest, first, last, slab, stride, lazy.skip, narrow);
            first = last;
            run = 0;
            continue;
          }
        }
        // Within a slab, the products of the rows before the span.
        if (!Cumulative && first != start) std::copy_n(dest + start / length, stride, saved.begin());
        product_rows_span<Cumulative>(dest, first, last, slab, stride, lazy.plain, narrow);
        bool missing = false;
        bool overflow = false;
        for (SizeT begin = start, out = start / length; begin < last; begin += slab, out += stride) {
          const SizeT row = std::max(first, begin);
          const SizeT end = std::min(last, begin + slab);
          Value* ends = dest + (Cumulative ? end - stride : out);
          SizeT lines = 0;
          for (SizeT j = 0; j < stride; ++j) lines += !product_finite(ends[j]);
          if (!lines) continue;
          missing = true;
          if (lines > stride / 8) {
            if (!Cumulative && row != begin) std::copy(saved.begin(), saved.end(), dest + out);
            product_rows_span<Cumulative>(dest, row, end, slab, stride, lazy.skip, narrow);
          } else {
            for (SizeT j = 0; j < stride; ++j) {
              if (product_finite(ends[j])) continue;
              SizeT i = row + j;
              Value product(1);
              if (row != begin) {
                product = Cumulative ? dest[i - stride] : saved[j];
              } else if (Cumulative) {
                product = dest[i] = lazy.skip(i);
                i += stride;
              }
              for (; i < end; i += stride) {
                product = product_multiply(product, lazy.skip(i));
                if (Cumulative) dest[i] = product;
              }
              if (!Cumulative) ends[j] = product;
            }
          }
          for (SizeT j = 0; j < stride; ++j) overflow |= !product_finite(ends[j]);
        }
        first = last;
        run = missing ? run + 1 : 0;
        if (overflow || run == productMissingRun<Value>) {
          if (first < count) product_rows_span<Cumulative>(dest, first, count, slab, stride, lazy.skip, narrow);
          break;
        }
      }
    });
  }

  template<class Value, class Load>
  Value product_prefix(Value* dest, SizeT first, SizeT length, const Load& value) {
    Value prefix = dest[first] = value(first);
    for (SizeT i = first + 1; i < first + length; ++i) {
      prefix = product_multiply(prefix, value(i));
      dest[i] = prefix;
    }
    return prefix;
  }

  template<class Value, class Load>
  void product_prefixes(Value* dest, SizeT count, SizeT length, const Load& value) {
    for (SizeT first = 0; first < count; first += length)
      product_prefix(dest, first, length, value);
  }

  // Check the ends of a block of short prefixes together. All inputs remain
  // available here because in-place prefixes always use the masked kernel.
  // As in product_range, the rest skips missing values at once after
  // productMissingRun blocks in a row with missing values.
  template<int Length, class Value, class Plain, class Skip>
  void product_short_prefixes(Value* dest, SizeT count, const ProductLazy<Plain, Skip>& lazy) {
    constexpr SizeT block = productBlockSize / Length * Length;
    int run = 0;
    for (SizeT first = 0; first < count; first += block) {
      if (run == productMissingRun<Value>) {
        for (SizeT i = first; i < count; i += Length) product_prefix(dest, i, Length, lazy.skip);
        return;
      }
      const SizeT end = first + std::min(block, count - first);
      bool clean = true;
      for (SizeT i = first; i < end; i += Length)
        clean &= product_finite(product_prefix(dest, i, Length, lazy.plain));
      run = clean ? 0 : run + 1;
      if (!clean) {
        for (SizeT i = first; i < end; i += Length)
          product_prefix(dest, i, Length, lazy.skip);
      }
    }
  }

  template<class Value, class Plain, class Skip>
  void product_prefixes(Value* dest, SizeT count, SizeT length, const ProductLazy<Plain, Skip>& lazy) {
    switch (length) {
    case 2: return product_short_prefixes<2>(dest, count, lazy);
    case 3: return product_short_prefixes<3>(dest, count, lazy);
    case 4: return product_short_prefixes<4>(dest, count, lazy);
    case 5: return product_short_prefixes<5>(dest, count, lazy);
    case 6: return product_short_prefixes<6>(dest, count, lazy);
    case 7: return product_short_prefixes<7>(dest, count, lazy);
    case 8: return product_short_prefixes<8>(dest, count, lazy);
    }
    // Medium-length lines fit in a block. Check just their final prefix, and
    // count blocks of lines in a row with missing values (see above).
    const SizeT block = productBlockSize / length * length;
    int run = 0;
    for (SizeT start = 0; start < count; start += block) {
      const SizeT end = start + std::min(block, count - start);
      if (run == productMissingRun<Value>) {
        for (SizeT first = start; first < count; first += length) product_prefix(dest, first, length, lazy.skip);
        return;
      }
      bool clean = true;
      for (SizeT first = start; first < end; first += length) {
        if (product_finite(product_prefix(dest, first, length, lazy.plain))) continue;
        clean = false;
        product_prefix(dest, first, length, lazy.skip);
      }
      run = clean ? 0 : run + 1;
    }
  }

  template<class Result, class Input, class Factor>
  BaseGDL* product_result(EnvT* e, Input* src, DLong dim, bool cumulative, Factor factor, bool reuse = true) {
    using Value = typename Result::Ty;
    const SizeT count = src->N_Elements();
    constexpr SizeT serialLimit = sizeof(typename Input::Ty) == 4 ? 32 : 64;
    const auto value = product_loader<Value>(&(*src)[0], factor);
    if (!dim && !cumulative) {
      const auto reduce = [&](SizeT first, SizeT end) {
        return product_range<Value>(first, end, serialLimit, value, std::is_integral<Value>());
      };
      if (count < serialLimit) return new Result(reduce(0, count));
      return new Result(product_chunks<Value>(count, reduce));
    }

    dimension shape = src->Dim();
    const SizeT stride = dim ? shape.Stride(dim - 1) : 1;
    const SizeT slab = dim ? shape.Stride(dim) : count;
    const SizeT length = slab / stride;
    if (!cumulative) shape.Remove(dim - 1);
    if (cumulative && count == 1) shape = dimension();

    // IDL reuses same-type temporaries, including mapped SHMVAR() views.
    std::unique_ptr<Result, GDLValueDeleter> result;
    if (reuse && cumulative && std::is_same<Input, Result>::value && e->StealLocalPar(0)) {
      BaseGDL* input = src;
      result.reset(static_cast<Result*>(input));
      result->SetDim(shape);
    } else {
      result.reset(new Result(shape, BaseGDL::NOZERO));
    }
    auto* dest = &(*result)[0];
    if (!cumulative) {
      if (stride == 1) {
        const SizeT lines = count / length;
        const int threads = static_cast<int>(std::min<SizeT>(parallelize(count), lines));
        product_lines(dest, lines, length, threads, serialLimit, value);
      } else {
        product_rows<false>(dest, count, length, stride, value);
      }
    } else if (stride != 1) {
      product_rows<true>(dest, count, length, stride, value);
    } else {
      product_prefixes(dest, count, length, value);
    }
    return result.release();
  }

  template<class Factor>
  struct ProductIsLazy : std::false_type {};
  template<class Plain, class Skip>
  struct ProductIsLazy<ProductLazy<Plain, Skip>> : std::true_type {};

  // /NAN must not report an exception that skipping the missing values would
  // not raise. Finiteness tests can raise FE_INVALID on a quiet NaN (see
  // product_finite_mask). The speculative pass of a lazy product multiplies
  // the missing values too: Inf * 0, and for complex data the finite part of
  // a missing value, which can overflow or underflow. Multiplying finite
  // values raises FE_INVALID only after an overflow, so FE_INVALID without an
  // overflow is cleared. Any other doubtful exception is settled by computing
  // again from a copy without the missing values, if there are any.
  // calculate(input, factor, reuse) returns the product.
  template<class Input, class Calculate, class Factor>
  BaseGDL* product_nan(Input* src, const Calculate& calculate, Factor factor, bool inPlace) {
    using Value = typename Input::Ty;
    constexpr int mask = FE_INVALID | FE_OVERFLOW | FE_UNDERFLOW;
    // Real arithmetic on Inf and NaN raises no range error, and skipping the
    // missing values makes every other multiplication too.
    constexpr int doubtful = Input::IS_COMPLEX && ProductIsLazy<Factor>::value ? mask : FE_INVALID;
    std::fexcept_t saved;
    std::fegetexceptflag(&saved, mask);
    std::unique_ptr<BaseGDL, GDLValueDeleter> result(calculate(src, factor, true));
    int raised = std::fetestexcept(mask);
    if ((raised & FE_INVALID) && !(raised & FE_OVERFLOW)) {
      std::fesetexceptflag(&saved, FE_INVALID);
      raised &= ~FE_INVALID;
    }
    // A stolen input is gone (and skipped its missing values): keep the flags.
    if (!(raised & doubtful) || inPlace) return result.release();
    // With no missing value, every multiplication was genuine.
    const SizeT count = src->N_Elements();
    const Value* data = &(*src)[0];
    if (std::all_of(data, data + count, [](Value x) { return product_finite(x); }))
      return result.release();
    // For the exact exceptions, multiply a copy with the missing values
    // replaced by one, with the plain kernel, which tests nothing.
    result.reset();
    auto filtered = std::make_unique<Input>(src->Dim(), BaseGDL::NOZERO);
    std::transform(data, data + count, &(*filtered)[0], [](Value x) { return product_factor(x); });
    std::fesetexceptflag(&saved, mask);
    return calculate(filtered.get(), [](Value x) { return x; }, false);
  }

  BaseGDL* product_fun(EnvT* e) {
    GDLStartRegisteringFPExceptions();
    ReportFPExceptionsGuard fpExceptions;
    const SizeT nParam = e->NParam(1);
    BaseGDL* src = e->GetParDefined(0);
    if (src->N_Elements() == 0) e->Throw("Variable is undefined: " + e->GetParString(0));
    if (src->Type() == GDL_STRING)
      e->Throw("String expression not allowed in this context: " + e->GetParString(0));

    DLong dim = 0;
    if (nParam == 2) e->AssureLongScalarPar(1, dim);
    if (dim < 0 || static_cast<SizeT>(dim) > src->Rank())
      e->Throw("Array must have " + i2s(dim) + " dimensions: " + e->GetParString(0));

    static const int cumIx = e->KeywordIx("CUMULATIVE");
    static const int nanIx = e->KeywordIx("NAN");
    static const int intIx = e->KeywordIx("INTEGER");
    static const int preIx = e->KeywordIx("PRESERVE_TYPE");
    const bool cumulative = e->KeywordSet(cumIx);
    const bool nan = e->KeywordSet(nanIx);
    const bool preserve = e->KeywordSet(preIx);
    const bool integer = e->KeywordSet(intIx) && !preserve;
    const auto keep = [](auto x) { return x; };
    const auto integerInput = [&](auto* input) {
      using Input = std::remove_pointer_t<decltype(input)>;
      if (preserve) return product_result<Input>(e, input, dim, cumulative, keep);
      if (integer) {
        using Result = std::conditional_t<std::is_same<Input, DULong64GDL>::value, DULong64GDL, DLong64GDL>;
        return product_result<Result>(e, input, dim, cumulative, keep);
      }
      return product_result<DDoubleGDL>(e, input, dim, cumulative, keep);
    };
    const auto floatingInput = [&](auto* input) {
      using Input = std::remove_pointer_t<decltype(input)>;
      if (integer) {
        const auto asInteger = [nan](auto x) {
          const auto real = std::real(x);
          return nan && !product_finite(real) ? DLong64(1) : Real2Int<DLong64>(real);
        };
        return product_result<DLong64GDL>(e, input, dim, cumulative, asInteger);
      }
      using Value = typename Input::Ty;
      using Wide = std::conditional_t<Input::IS_COMPLEX, DComplexDblGDL, DDoubleGDL>;
      const auto calculate = [&](Input* in, auto factor, bool reuse) {
        if (preserve) return product_result<Input>(e, in, dim, cumulative, factor, reuse);
        return product_result<Wide>(e, in, dim, cumulative, factor, reuse);
      };
      if (!nan) return calculate(input, keep, true);
      const auto skip = [](Value x) { return product_factor(x); };
      if (cumulative) {
        // A stolen input is overwritten before a lazy pass could retry.
        const bool inPlace = (preserve || std::is_same<Input, Wide>::value) && e->LocalPar(0);
        const SizeT stride = dim ? input->Dim().Stride(dim - 1) : 1;
        const SizeT length = dim ? input->Dim()[dim - 1] : input->N_Elements();
        if (inPlace || (stride == 1 && (length < 2 || length > productBlockSize)))
          return product_nan(input, calculate, skip, inPlace);
      }
      return product_nan(input, calculate, product_lazy([](Value x) { return x; }, skip), false);
    };
    const char* kind;
    switch (src->Type()) {
    case GDL_BYTE:       return integerInput(static_cast<DByteGDL*>(src));
    case GDL_INT:        return integerInput(static_cast<DIntGDL*>(src));
    case GDL_UINT:       return integerInput(static_cast<DUIntGDL*>(src));
    case GDL_LONG:       return integerInput(static_cast<DLongGDL*>(src));
    case GDL_ULONG:      return integerInput(static_cast<DULongGDL*>(src));
    case GDL_LONG64:     return integerInput(static_cast<DLong64GDL*>(src));
    case GDL_ULONG64:    return integerInput(static_cast<DULong64GDL*>(src));
    case GDL_FLOAT:      return floatingInput(static_cast<DFloatGDL*>(src));
    case GDL_DOUBLE:     return floatingInput(static_cast<DDoubleGDL*>(src));
    case GDL_COMPLEX:    return floatingInput(static_cast<DComplexGDL*>(src));
    case GDL_COMPLEXDBL: return floatingInput(static_cast<DComplexDblGDL*>(src));
    case GDL_STRUCT: kind = "Struct"; break;
    case GDL_PTR:    kind = "Ptr";    break;
    case GDL_OBJ:    kind = "Object"; break;
    default:
      e->Throw("Numeric expression required.");
      return nullptr;
    }
    e->Throw(std::string(kind) + " expression not allowed in this context: " + e->GetParString(0));
    return nullptr;
  }

#undef PRODUCT_NOINLINE

  //  servicing array_equal and also gdl_container::equals

bool array_equal_bool(BaseGDL* p0, BaseGDL* p1,
    bool notypeconv = false, bool not_equal = false,
    bool quiet = true, bool different_lengths = false) {

    if (p0 == p1) return true;
    if (p0 == 0 or p1 == 0) return false;

    SizeT nEl0 = p0->N_Elements();
    SizeT nEl1 = p1->N_Elements();

    Guard<BaseGDL> p0_guard;
    Guard<BaseGDL> p1_guard;
    Guard<BaseGDL> p0_common;
    Guard<BaseGDL> p1_common;

    bool emptyCommon = false;

    // Compare only the common elements when DIFFERENT_LENGTHS is set.
    if (nEl0 != nEl1 && nEl0 != 1 && nEl1 != 1) {
      if (!different_lengths)
        return false;

      SizeT nCommon = (nEl0 < nEl1) ? nEl0 : nEl1;

      if (nCommon == 0) {
        emptyCommon = true;
      } else {
        if (nEl0 > nCommon) {
          BaseGDL* temp = p0->NewIxFrom(0, nCommon - 1);
          p0_common.Reset(temp);
          p0 = temp;
        }

        if (nEl1 > nCommon) {
          BaseGDL* temp = p1->NewIxFrom(0, nCommon - 1);
          p1_common.Reset(temp);
          p1 = temp;
        }
      }
    }

	// Preserve existing scalar-versus-one-element-array behaviour.
if (nEl0 != nEl1) {
    if (nEl0 == 1 && nEl1 != 1) {
        if (!p0->StrictScalar()) return false;
    }
    if (nEl0 != 1 && nEl1 == 1) {
        if (!p1->StrictScalar()) return false;
    }
}

    DType aTy = p0->Type();
    DType bTy = p1->Type();

    if (aTy == GDL_STRUCT or bTy == GDL_STRUCT) {
      if (quiet) return false;
      throw GDLException("array_equal: inconvertable GDL_STRUCT");
    }

    if ((aTy == GDL_PTR and bTy == GDL_PTR) or
        (aTy == GDL_OBJ and bTy == GDL_OBJ)) {
      if (emptyCommon) return true;

      Data_<SpDULong64>* p0t =
        static_cast<Data_<SpDULong64>*> (p0);

      if (not_equal) return p0t->ArrayNeverEqual(p1);
      else return p0t->ArrayEqual(p1);

    } else if (aTy == GDL_PTR or bTy == GDL_PTR) {
      if (quiet) return false;
      throw GDLException("array_equal: GDL_PTR only with PTR");

    } else if (aTy == GDL_OBJ or bTy == GDL_OBJ) {
      if (quiet) return false;
      throw GDLException("array_equal: GDL_OBJ only with OBJ");

    } else if (aTy != bTy) {
      if (notypeconv)
        return false;
      else {
        if (!ConvertableType(aTy) or !ConvertableType(bTy)) {
          if (quiet) return false;
          throw GDLException("array_equal: inconvertable type");

        } else if (DTypeOrder[aTy] >= DTypeOrder[bTy]) {
          p1 = p1->Convert2(aTy, BaseGDL::COPY);
          p1_guard.Reset(p1);

        } else {
          p0 = p0->Convert2(bTy, BaseGDL::COPY);
          p0_guard.Reset(p0);
        }
      }
    }

    if (emptyCommon) return true;

    if (not_equal) return p0->ArrayNeverEqual(p1);
    else return p0->ArrayEqual(p1);
}


  BaseGDL* array_equal(EnvT* e) {
    e->NParam(2);
    //   trace_me = trace_arg();
    static int notypeconvIx = e->KeywordIx("NO_TYPECONV");
    static int notequalIx = e->KeywordIx("NOT_EQUAL");
    static int quietIx = e->KeywordIx("QUIET");
	static int differentLengthsIx = e->KeywordIx("DIFFERENT_LENGTHS");
    //  if(trace_me) cout << " array=? ";
    BaseGDL* p0 = e->GetParDefined(0);
    BaseGDL* p1 = e->GetParDefined(1);

	bool result = array_equal_bool(p0, p1,
    e->KeywordSet(notypeconvIx), e->KeywordSet(notequalIx),
    e->KeywordSet(quietIx), e->KeywordSet(differentLengthsIx));
    //   if(trace_me) cout << result<< endl;
    return new DByteGDL(result ? 1 : 0);
  }

  BaseGDL* min_fun(EnvT* e) {
    SizeT nParam = e->NParam(1);
    BaseGDL* searchArr = e->GetParDefined(0);

    static int omitNaNIx = e->KeywordIx("NAN");
    bool omitNaN = e->BooleanKeywordAbsentOrSet(omitNaNIx);

    static int subIx = e->KeywordIx("SUBSCRIPT_MAX");
    bool subMax = e->WriteableKeywordPresent(subIx); //insure the output variable exist and is of 'good' type

    static int dimIx = e->KeywordIx("DIMENSION");
    bool dimSet = e->KeywordSet(dimIx);

    static int maxIx = e->KeywordIx("MAX");
    bool maxSet = e->WriteableKeywordPresent(maxIx); //insure the output variable exist and is of 'good' type

    static int absIx = e->KeywordIx("ABSOLUTE");
    bool absSet = e->KeywordSet(absIx); // not KeywordPresent as it should be ignored if not set.

    DLong searchDim;
    if (dimSet) {
      e->AssureLongScalarKW(dimIx, searchDim);
      if (searchDim < 0 || searchDim > searchArr->Rank())
        e->Throw("Illegal keyword value for DIMENSION");
    }

    if (dimSet && searchArr->Rank() > 1) {
      searchDim -= 1; // user-supplied dimensions start with 1!

      // here destDim is in fact the srcDim...
      dimension destDim = searchArr->Dim();
      SizeT searchStride = destDim.Stride(searchDim);
      SizeT outerStride = destDim.Stride(searchDim + 1);
      // ... and now becomes the destDim
      SizeT nSearch = destDim.Remove(searchDim);
      SizeT searchLimit = nSearch * searchStride;
      SizeT nEl = searchArr->N_Elements();

      // memory allocation
      BaseGDL *maxVal, *resArr = searchArr->New(destDim, BaseGDL::NOZERO);
      DLongGDL *minElArr = NULL, *maxElArr = NULL;

      if (maxSet) {
        maxVal = searchArr->New(destDim, BaseGDL::NOZERO);
      }

      if (subMax) {
        maxElArr = new DLongGDL(destDim);
      }

      if (nParam == 2) {
        e->AssureGlobalPar(1); // instead of using a guard pointer
        minElArr = new DLongGDL(destDim);
      }

      SizeT rIx = 0;
      for (SizeT o = 0; o < nEl; o += outerStride) {
        SizeT rIx = (o / outerStride) * searchStride;
        for (SizeT i = 0; i < searchStride; ++i) {
          searchArr->MinMax(
            (nParam == 2 ? &((*minElArr)[rIx]) : NULL),
            (subMax ? &((*maxElArr)[rIx]) : NULL),
            &resArr,
            (maxSet ? &maxVal : NULL),
            omitNaN, o + i, searchLimit + o + i, searchStride, rIx, absSet
            );
          rIx++;
        }
      }
      if (nParam == 2) e->SetPar(1, minElArr);
      if (subMax) e->SetKW(subIx, maxElArr);
      if (maxSet) e->SetKW(maxIx, maxVal);

      return resArr;
    } else {
      DLong minEl;
      BaseGDL* res;

      if (maxSet) // MAX keyword given
      {
        e->AssureGlobalKW(0);
        GDLDelete(e->GetTheKW(0)); //TheKW to keep old behaviour, OK since GlobalPar is assured.
        DLong maxEl;
        searchArr->MinMax(&minEl, &maxEl, &res, &e->GetTheKW(0), omitNaN, 0, 0, 1, -1, absSet);
        if (subMax) e->SetKW(subIx, new DLongGDL(maxEl));
      } else // no MAX keyword
      {
        if (subMax) {
          DLong maxEl;
          searchArr->MinMax(&minEl, &maxEl, &res, NULL, omitNaN, 0, 0, 1, -1, absSet);
          e->SetKW(subIx, new DLongGDL(maxEl));
        } else searchArr->MinMax(&minEl, NULL, &res, NULL, omitNaN, 0, 0, 1, -1, absSet);
      }

      // handle index
      if (nParam == 2) e->SetPar(1, new DLongGDL(minEl));
      else SysVar::SetC(minEl);
      return res;
    }
  }

  BaseGDL* max_fun(EnvT* e) {
    SizeT nParam = e->NParam(1);
    BaseGDL* searchArr = e->GetParDefined(0);

    static int omitNaNIx = e->KeywordIx("NAN");
    bool omitNaN = e->BooleanKeywordAbsentOrSet(omitNaNIx);

    static int subIx = e->KeywordIx("SUBSCRIPT_MIN");
    bool subMin = e->WriteableKeywordPresent(subIx);

    static int dimIx = e->KeywordIx("DIMENSION");
    bool dimSet = e->KeywordSet(dimIx);

    static int minIx = e->KeywordIx("MIN");
    bool minSet = e->WriteableKeywordPresent(minIx);

    static int absIx = e->KeywordIx("ABSOLUTE");
    bool absSet = e->KeywordSet(absIx); // not KeywordPresent as it should be ignored if not set.

    DLong searchDim;
    if (dimSet) {
      e->AssureLongScalarKW(dimIx, searchDim);
      if (searchDim < 0 || searchDim > searchArr->Rank())
        e->Throw("Illegal keyword value for DIMENSION");
    }

    if (dimSet && searchArr->Rank() > 1) {
      searchDim -= 1; // user-supplied dimensions start with 1!

      // here destDim is in fact the srcDim...
      dimension destDim = searchArr->Dim();
      SizeT searchStride = destDim.Stride(searchDim);
      SizeT outerStride = destDim.Stride(searchDim + 1);
      // ... and now becomes the destDim
      SizeT nSearch = destDim.Remove(searchDim);
      SizeT searchLimit = nSearch * searchStride;
      SizeT nEl = searchArr->N_Elements();

      // memory allocation
      BaseGDL *minVal, *resArr = searchArr->New(destDim, BaseGDL::NOZERO);
      DLongGDL *minElArr = NULL, *maxElArr = NULL;

      if (minSet) {
        minVal = searchArr->New(destDim, BaseGDL::NOZERO);
      }

      if (subMin) {
        minElArr = new DLongGDL(destDim);
      }

      if (nParam == 2) {
        e->AssureGlobalPar(1); // instead of using a guard pointer
        maxElArr = new DLongGDL(destDim);
      }
      for (SizeT o = 0; o < nEl; o += outerStride) {
        SizeT rIx = (o / outerStride) * searchStride;
        for (SizeT i = 0; i < searchStride; ++i) {
          searchArr->MinMax(
            (subMin ? &((*minElArr)[rIx]) : NULL),
            (nParam == 2 ? &((*maxElArr)[rIx]) : NULL),
            (minSet ? &minVal : NULL),
            &resArr,
            omitNaN, o + i, searchLimit + o + i, searchStride, rIx, absSet
            );
          rIx++;
        }
      }
      if (nParam == 2) e->SetPar(1, maxElArr);
      if (subMin) e->SetKW(subIx, minElArr);
      if (minSet) e->SetKW(minIx, minVal);

      return resArr;
    } else {
      DLong maxEl;
      BaseGDL* res;

      if (minSet) // MIN keyword given
      {
        e->AssureGlobalKW(0);
        GDLDelete(e->GetTheKW(0)); //TheKW to keep old behaviour, OK since GlobalPar is assured.
        DLong minEl;
        searchArr->MinMax(&minEl, &maxEl, &e->GetTheKW(0), &res, omitNaN, 0, 0, 1, -1, absSet);
        if (subMin) e->SetKW(subIx, new DLongGDL(minEl));
      } else // no MIN keyword
      {
        if (subMin) {
          DLong minEl;
          searchArr->MinMax(&minEl, &maxEl, NULL, &res, omitNaN, 0, 0, 1, -1, absSet);
          e->SetKW(subIx, new DLongGDL(minEl));
        } else searchArr->MinMax(NULL, &maxEl, NULL, &res, omitNaN, 0, 0, 1, -1, absSet);
      }

      // handle index
      if (nParam == 2) e->SetPar(1, new DLongGDL(maxEl));
      else SysVar::SetC(maxEl);
      return res;
    }
  }

  BaseGDL* transpose(EnvT* e) {
    SizeT nParam = e->NParam(1);

    BaseGDL* p0 = e->GetParDefined(0);
    if (p0->Type() == GDL_STRUCT)
      e->Throw("Struct expression not allowed in this context: " +
      e->GetParString(0));

    SizeT inputRank = p0->Rank();
    if (inputRank == 0)
      e->Throw("Expression must be an array "
      "in this context: " + e->GetParString(0));

    if (nParam == 2) {
      bool differ=false;
      BaseGDL* p1 = e->GetParDefined(1);
      SizeT rank=p1->N_Elements(); // may be smaller than input array, see #2182
      if (rank > inputRank)
        e->Throw("Incorrect number of elements in permutation.");
      if (rank < inputRank) differ=true;
      DUInt* perm = new DUInt[rank];
      ArrayGuard<DUInt> perm_guard(perm);

      DUIntGDL* p1L = static_cast<DUIntGDL*>
        (p1->Convert2(GDL_UINT, BaseGDL::COPY));
      for (SizeT i = 0; i < rank; ++i) perm[i] = (*p1L)[ i];
      GDLDelete(p1L);

      // check permutation vector. Dimensions cannot be found twice and cannot be <0 or >inputRank-1
      int found[MAXRANK]={0};
      for (SizeT i = 0; i < rank; ++i) {
        if (perm[i] < 0 ||perm[i] > inputRank-1||found[perm[i]]) e->Throw("Value of "+e->GetParString(1)+" is out of allowed range");
        else found[perm[i]]=1;
      }
      //check we transpose something
      bool identical=!differ;
      for (SizeT i = 0; i < rank; ++i) if (perm[i] != i) identical=false;
      if (identical) return p0->Dup();
      
      return p0->Transpose(perm,differ?rank:0);
    }

    return p0->Transpose(NULL);
  }


  // start of highly-optimized median code. 1D and 2D fast medians are in medianfilter.cpp, gathered from
  // recent sources. see the include file for explanations & copyrights.
#include "medianfilter.cpp"
  // Numerical Recipes quick-select, originally adapted by Nicolas Devillard
  // and Gilles Duvert. The lower half is partitioned, not sorted: /EVEN must
  // select its maximum rather than use the element preceding the upper median.
  template <typename T>
  T median_select(T* array, SizeT count, bool even) {
    if (count == 0) return std::numeric_limits<T>::quiet_NaN();
    if (count == 1) return array[0];
    const SizeT middle = count / 2;
    SizeT low = 0, high = count - 1;
    for (;;) {
      if (high <= low + 1) {
        if (high == low + 1 && array[high] < array[low])
          std::swap(array[low], array[high]);
        if (even && count % 2 == 0)
          return (array[middle] + *std::max_element(array, array + middle)) / T(2);
        return array[middle];
      }
      const SizeT pivotIndex = low + (high - low) / 2;
      std::swap(array[pivotIndex], array[low + 1]);
      if (array[low] > array[high]) std::swap(array[low], array[high]);
      if (array[low + 1] > array[high]) std::swap(array[low + 1], array[high]);
      if (array[low] > array[low + 1]) std::swap(array[low], array[low + 1]);
      SizeT left = low + 1, right = high;
      const T pivot = array[low + 1];
      for (;;) {
        do ++left; while (array[left] < pivot);
        do --right; while (array[right] > pivot);
        if (right < left) break;
        std::swap(array[left], array[right]);
      }
      array[low + 1] = array[right];
      array[right] = pivot;
      if (right >= middle) high = right - 1;
      if (right <= middle) low = left;
    }
  }

  template <typename T>
  T median_slice(const T* input, SizeT count, T* scratch, bool even) {
    SizeT valid = 0;
    for (SizeT i = 0; i < count; ++i)
      if (!std::isnan(input[i])) scratch[valid++] = input[i];
    return median_select(scratch, valid, even);
  }

  template <typename GDL>
  BaseGDL* median_reduce(EnvT* e, DLong axis, bool even) {
    using T = typename GDL::Ty;
    // GetParAs() is borrowed; only a transpose or a newly allocated result
    // belongs to this function.
    GDL* input = e->GetParAs<GDL>(0);
    if (axis == 0 || input->Rank() == 1) {
      const SizeT count = input->N_Elements();
      std::unique_ptr<T[]> scratch(new T[count]);
      return new GDL(median_slice(static_cast<const T*>(input->DataAddr()),
                                 count, scratch.get(), even));
    }

    --axis;
    dimension resultDim = input->Dim();
    resultDim.Remove(axis);
    const SizeT stride = input->Dim(axis);
    std::unique_ptr<T[]> scratch(new T[stride]);
    std::unique_ptr<GDL> transposed;
    if (axis != 0) {
      std::array<DUInt, MAXRANK> perm;
      perm[0] = axis;
      for (SizeT i = 0, j = 1; i < input->Rank(); ++i)
        if (i != axis) perm[j++] = i;
      transposed.reset(static_cast<GDL*>(input->Transpose(perm.data())));
      input = transposed.get();
    }
    std::unique_ptr<GDL> result(new GDL(resultDim, BaseGDL::NOZERO));
    const T* data = static_cast<const T*>(input->DataAddr());
    for (SizeT i = 0; i < result->N_Elements(); ++i)
      (*result)[i] = median_slice(data + i * stride, stride, scratch.get(), even);
    return result.release();
  }

  template <typename GDL>
  BaseGDL* median_smooth(EnvT* e, int wx, int wy, bool even, bool byteResult) {
    using T = typename GDL::Ty;
    GDL* input = e->GetParAs<GDL>(0);
    const int width = input->Dim(0);
    const bool twoD = input->Rank() == 2;
    const int height = twoD ? input->Dim(1) : 1;
    std::unique_ptr<GDL> result;
    if (width <= 2 * (wx / 2) || (twoD && height <= 2 * (wy / 2))) {
      result.reset(input->Dup());
    } else {
      result.reset(new GDL(input->Dim(), BaseGDL::NOZERO));
      const T* data = static_cast<const T*>(input->DataAddr());
      T* out = static_cast<T*>(result->DataAddr());
      if (twoD)
        fastmedian::median_filter_2d(width, height, wx, wy, 0, data, out, even);
      else if (wx % 2 == 0 && std::none_of(data, data + width, [](T v) { return std::isnan(v); })) {
        // The heap filter is faster for even 1D windows without NaNs.
        // NaNs use the rank filter, which counts valid samples per window.
        std::copy(data, data + width, out);
        fastmedian::filter(out, width, wx, even);
      }
      else
        fastmedian::median_filter_1d(width, wx, 0, data, out, even);
    }
    // COPY keeps the owned intermediate alive if conversion throws.
    if (byteResult) return result->Convert2(GDL_BYTE, BaseGDL::COPY);
    return result.release();
  }

  BaseGDL* median(EnvT* e) {
    const SizeT nParam = e->NParam(1);
    BaseGDL* input = e->GetParDefined(0);
    if (input->Rank() == 0)
      e->Throw("Expression must be an array in this context: " + e->GetParString(0));
    if (input->Type() == GDL_PTR)
      e->Throw("Pointer expression not allowed in this context: " + e->GetParString(0));
    if (input->Type() == GDL_OBJ)
      e->Throw("Object expression not allowed in this context: " + e->GetParString(0));
    if (input->Type() == GDL_STRUCT)
      e->Throw("Struct expression not allowed in this context: " + e->GetParString(0));

    static int doubleIx = e->KeywordIx("DOUBLE");
    static int evenIx = e->KeywordIx("EVEN");
    const bool dbl = input->Type() == GDL_DOUBLE || input->Type() == GDL_COMPLEXDBL ||
                     e->KeywordSet(doubleIx);
    const bool even = e->KeywordSet(evenIx);
    if (nParam == 1) {
      static int dimIx = e->KeywordIx("DIMENSION");
      DLong axis = 0;
      e->AssureLongScalarKWIfPresent(dimIx, axis);
      if (axis < 0 || axis > input->Rank()) e->Throw("Illegal keyword value for DIMENSION");
      return dbl ? median_reduce<DDoubleGDL>(e, axis, even)
                 : median_reduce<DFloatGDL>(e, axis, even);
    }

    if (input->Rank() > 2)
      e->Throw("Only 1 or 2 dimensions allowed: " + e->GetParString(0));
    const bool twoD = input->Rank() == 2;
    DDoubleGDL* window = e->GetParAs<DDoubleGDL>(1);
    const SizeT nWidths = window->N_Elements();
    // Preserve GDL's rectangular-window extension, but reject extra elements.
    if (nWidths != 1 && (nWidths != 2 || !twoD))
      e->Throw("Width must be a scalar or a two-element array for a 2D input: " + e->GetParString(1));

    // The fast filters use int ranks and coordinates. Check before narrowing.
    if (input->N_Elements() > static_cast<SizeT>(std::numeric_limits<int>::max()))
      e->Throw("Array is too large for MEDIAN filtering.");
    const int width = input->Dim(0);
    const int height = twoD ? input->Dim(1) : 1;
    int sizes[2];
    for (SizeT i = 0; i < nWidths; ++i) {
      const DDouble value = (*window)[i];
      if (!std::isfinite(value)) e->Throw("NaN or Inf width used in this context: " + e->GetParString(1));
      const int limit = nWidths == 1 ? (twoD ? std::min(width, height) : width)
                                     : (i == 0 ? width : height);
      if (value < 2 || value > limit)
        e->Throw("Width must be > 1, and <= dimensions: <LONG (" + i2s(limit) + ")>.");
      sizes[i] = static_cast<int>(value);
    }
    const int wx = sizes[0];
    const int wy = nWidths == 2 ? sizes[1] : wx;
    const bool byteResult = input->Type() == GDL_BYTE && !dbl;

    // The constant-time byte filter has 16-bit counters. Larger windows use
    // the rank filter, whose storage depends on the array, not its value range.
    if (byteResult && twoD && wx == wy && wx % 2 == 1 && wx <= 255) {
      DByteGDL* data = e->GetParAs<DByteGDL>(0);
      std::unique_ptr<DByteGDL> result(new DByteGDL(data->Dim(), BaseGDL::NOZERO));
      fastmedian::ctmf(static_cast<const unsigned char*>(data->DataAddr()),
                       static_cast<unsigned char*>(result->DataAddr()),
                       width, height, width, width, wx / 2, 1, 32 * 1024);
      return result.release();
    }
    return dbl ? median_smooth<DDoubleGDL>(e, wx, wy, even, false)
               : median_smooth<DFloatGDL>(e, wx, wy, even, byteResult);
  }

  template <typename Ty> static inline Ty do_mean(const Ty* data, const SizeT sz) {
    Ty mean = 0;
    if ((GDL_NTHREADS=parallelize( sz))==1) {
      for (SizeT i = 0; i < sz; ++i) mean += data[i];
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:mean)
        for (OMPInt i = 0; i < sz; ++i) mean += data[i];
    }
    return mean / sz;
  }

  template <typename Ty, typename T2> static inline Ty do_mean_cpx(const Ty* data, const SizeT sz) {
    T2 meanr = 0;
    T2 meani = 0;
    if ((GDL_NTHREADS=parallelize( sz))==1) {
      for (SizeT i = 0; i < sz; ++i) {
        meanr += data[i].real();
        meani += data[i].imag();
      }
    } else {

      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:meanr,meani)
      for (OMPInt i = 0; i < sz; ++i) {
        meanr += data[i].real();
        meani += data[i].imag();
      }
    }
    return std::complex<T2>(meanr / sz, meani / sz);
  }

  template <typename Ty> static inline Ty do_mean_nan(const Ty* data, const SizeT sz) {
    Ty mean = 0;
    SizeT n = 0;
    if ((GDL_NTHREADS=parallelize( sz))==1) {
      for (SizeT i = 0; i < sz; ++i) {
        Ty v = data[i];
        if (std::isfinite(v)) {
            n++;
            mean += v;
        }
      }
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:mean,n)
      for (OMPInt i = 0; i < sz; ++i) {
        Ty v = data[i];
        if (std::isfinite(v)) {
            n++;
            mean += v;
        }
      }
    }
    return mean / n;
  }

  template <typename Ty, typename T2> static inline Ty do_mean_cpx_nan(const Ty* data, const SizeT sz) {
    T2 meanr = 0;
    T2 meani = 0;
    SizeT nr = 0;
    SizeT ni = 0;
    if ((GDL_NTHREADS=parallelize( sz))==1) {
      for (SizeT i = 0; i < sz; ++i) {
        T2 v = data[i].real();
        if (std::isfinite(v)) {
          nr++;
          meanr += v;
        }
        v = data[i].imag();
        if (std::isfinite(v)) {
          ni++;
          meani += v;
        }
      }
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:meanr,nr,meani,ni)
        for (OMPInt i = 0; i < sz; ++i) {
        T2 v = data[i].real();
        if (std::isfinite(v)) {
          nr++;
          meanr += v;
        }
        v = data[i].imag();
        if (std::isfinite(v)) {
          ni++;
          meani += v;
        }
      }
    }
    return std::complex<T2>(meanr / nr, meani / ni);
  }

  BaseGDL* mean_fun(EnvT* e) {
    BaseGDL* p0 = e->GetParDefined(0);

    if (p0->Type() == GDL_PTR)
      e->Throw("Pointer expression not allowed in this context: " + e->GetParString(0));
    if (p0->Type() == GDL_OBJ)
      e->Throw("Object expression not allowed in this context: " + e->GetParString(0));
    if (p0->Type() == GDL_STRUCT)
      e->Throw("Struct expression not allowed in this context: " + e->GetParString(0));

    static int doubleIx = e->KeywordIx("DOUBLE");
    bool dbl =
      (p0->Type() == GDL_DOUBLE ||
      p0->Type() == GDL_COMPLEXDBL ||
      e->KeywordSet(doubleIx));

    static int nanIx = e->KeywordIx("NAN");
    // Check possibility of Nan (not useful to speed down mean on integer data which
    // will never produce NaNs).
    bool possibleNaN = (p0->Type() == GDL_DOUBLE ||
      p0->Type() == GDL_FLOAT ||
      p0->Type() == GDL_COMPLEX ||
      p0->Type() == GDL_COMPLEXDBL);
    bool omitNaN = (e->BooleanKeywordAbsentOrSet(nanIx) && possibleNaN);

    //DIMENSION Kw
    static int dimIx = e->KeywordIx("DIMENSION");
    bool dimSet = e->KeywordSet(dimIx);

    DLong meanDim;
    if (dimSet) {
      e->AssureLongScalarKW(dimIx, meanDim);
      if (meanDim < 0 || meanDim > p0->Rank())
        e->Throw("Illegal keyword value for DIMENSION");
    }

    if (dimSet && p0->Rank() > 1) {
      meanDim -= 1; // user-supplied dimensions start with 1!

      // output dimension: copy srcDim to destDim
      dimension destDim = p0->Dim();
      // make array of dims for transpose
      DUInt* perm = new DUInt[p0->Rank()];
      ArrayGuard<DUInt> perm_guard(perm);
      //useful to reorder dims for transpose to order data in continuous order.
      DUInt i = 0, j = 0;
      for (i = 0; i < p0->Rank(); ++i) if (i != meanDim) {
          perm[j + 1] = i;
          j++;
        }
      perm[0] = meanDim;
      // resize destDim
      destDim.Remove(meanDim); //will be one dimension less
      //compute stride and number of elements of result:
      SizeT stride = p0->Dim(meanDim);

      SizeT nEl = destDim.NDimElementsConst();

      //transpose p0 to arrange dimensions if meanDim is > 0. Do not forget to remove transposed array.
      bool clean_array = false;
      if (p0->Type() == GDL_COMPLEXDBL || (p0->Type() == GDL_COMPLEX && dbl)) {
        DComplexDblGDL* input = e->GetParAs<DComplexDblGDL>(0);
        if (meanDim != 0) {
          input = static_cast<DComplexDblGDL*> (static_cast<BaseGDL*> (input)->Transpose(perm));
          clean_array = true;
        }
        DComplexDblGDL* res = new DComplexDblGDL(destDim, BaseGDL::NOZERO);
        if (omitNaN) {
          for (SizeT i = 0; i < nEl; ++i) (*res)[i] = do_mean_cpx_nan<DComplexDbl, double>(&(*input)[i * stride], stride);
        } else {
          for (SizeT i = 0; i < nEl; ++i) (*res)[i] = do_mean_cpx<DComplexDbl, double>(&(*input)[i * stride], stride);
        }
        if (clean_array) delete input;
        return res;
      } else if (p0->Type() == GDL_COMPLEX) {
        DComplexGDL* input = e->GetParAs<DComplexGDL>(0);
        if (meanDim != 0) {
          input = static_cast<DComplexGDL*> (static_cast<BaseGDL*> (input)->Transpose(perm));
          clean_array = true;
        }
        DComplexGDL* res = new DComplexGDL(destDim, BaseGDL::NOZERO);
        if (omitNaN) {
          for (SizeT i = 0; i < nEl; ++i) (*res)[i] = do_mean_cpx_nan<DComplex, float>(&(*input)[i * stride], stride);
        } else {
          for (SizeT i = 0; i < nEl; ++i) (*res)[i] = do_mean_cpx<DComplex, float>(&(*input)[i * stride], stride);
        }
        if (clean_array) delete input;
        return res;
      } else {
        if (dbl) {
          DDoubleGDL* input = e->GetParAs<DDoubleGDL>(0);
          if (meanDim != 0) {
            input = static_cast<DDoubleGDL*> (static_cast<BaseGDL*> (input)->Transpose(perm));
            clean_array = true;
          }
          DDoubleGDL* res = new DDoubleGDL(destDim, BaseGDL::NOZERO);
          if (omitNaN) {
            for (SizeT i = 0; i < nEl; ++i) (*res)[i] = do_mean_nan(&(*input)[i * stride], stride);
          } else {
            for (SizeT i = 0; i < nEl; ++i) (*res)[i] = do_mean(&(*input)[i * stride], stride);
          }
          if (clean_array) delete input;
          return res;
        } else {
          DFloatGDL* input = e->GetParAs<DFloatGDL>(0);

          if (meanDim != 0) {
            input = static_cast<DFloatGDL*> (static_cast<BaseGDL*> (input)->Transpose(perm));
            clean_array = true;
          }
          DFloatGDL* res = new DFloatGDL(destDim, BaseGDL::NOZERO);
          if (omitNaN) {
            for (SizeT i = 0; i < nEl; ++i) (*res)[i] = do_mean_nan(&(*input)[i * stride], stride);
          } else {
            for (SizeT i = 0; i < nEl; ++i) (*res)[i] = do_mean(&(*input)[i * stride], stride);
          }
          if (clean_array) delete input;
          return res;
        }
      }
    } else {
      if (p0->Type() == GDL_COMPLEXDBL || (p0->Type() == GDL_COMPLEX && dbl)) {
        DComplexDblGDL* input = e->GetParAs<DComplexDblGDL>(0);
        if (omitNaN) return new DComplexDblGDL(do_mean_cpx_nan<DComplexDbl, double>(&(*input)[0], input->N_Elements()));
        else return new DComplexDblGDL(do_mean_cpx<DComplexDbl, double>(&(*input)[0], input->N_Elements()));
      } else if (p0->Type() == GDL_COMPLEX) {
        DComplexGDL* input = e->GetParAs<DComplexGDL>(0);
        if (omitNaN) return new DComplexGDL(do_mean_cpx_nan<DComplex, float>(&(*input)[0], input->N_Elements()));
        else return new DComplexGDL(do_mean_cpx<DComplex, float>(&(*input)[0], input->N_Elements()));
      } else {
        if (dbl) {
          DDoubleGDL* input = e->GetParAs<DDoubleGDL>(0);
          if (omitNaN) return new DDoubleGDL(do_mean_nan(&(*input)[0], input->N_Elements()));
          else return new DDoubleGDL(do_mean(&(*input)[0], input->N_Elements()));
        } else {
          DFloatGDL* input = e->GetParAs<DFloatGDL>(0);
          if (omitNaN) return new DFloatGDL(do_mean_nan(&(*input)[0], input->N_Elements()));
          else return new DFloatGDL(do_mean(&(*input)[0], input->N_Elements()));
        }
      }
    }
  }

  template<typename Ty>
  static inline void do_moment(const Ty* data, const SizeT sz, Ty &mean, Ty &variance, Ty &skewness,
    Ty &kurtosis, Ty &mdev, Ty &sdev, const int maxmoment) {
    Ty meanl = do_mean(data, sz);
    mean = meanl;
    if (maxmoment == 1) {
      variance = skewness = kurtosis = mdev = sdev = std::numeric_limits<float>::quiet_NaN();
      return;
    }

    Ty var = 0;
    Ty md = 0;
    if ((GDL_NTHREADS=parallelize( sz))==1) {
      for (SizeT i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        var += cdata*cdata;
        md += fabs(cdata);
      }
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:var,md)
        for (OMPInt i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        var += cdata*cdata;
        md += fabs(cdata);
      }
    }
    var /= (sz - 1);
    variance = var;
    sdev = sqrt(var);
    mdev = md / sz;

    if (maxmoment == 2 || var == 0) {
      skewness = kurtosis = std::numeric_limits<float>::quiet_NaN();
      return;
    }
    Ty skew = 0;
    if ((GDL_NTHREADS=parallelize( sz))==1) {
      for (SizeT i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        skew += (cdata * cdata * cdata) / (var * sdev);
      }
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:skew)
        for (OMPInt i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        skew += (cdata * cdata * cdata) / (var * sdev);
      }
    }
    skewness = skew / sz;
    if (maxmoment == 3) {
      kurtosis = std::numeric_limits<float>::quiet_NaN();
      return;
    }
    Ty kurt = 0;
    if ((GDL_NTHREADS=parallelize(sz))==1) {
      for (SizeT i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        kurt += (cdata * cdata * cdata * cdata) / (var * var);
      }
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:kurt)
        for (OMPInt i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        kurt += (cdata * cdata * cdata * cdata) / (var * var);
      }
    }
    kurtosis = (kurt / sz) - 3;
  }

  template<typename Ty, typename T2>
  static inline void do_moment_cpx(const Ty* data, const SizeT sz, Ty &mean, Ty &variance, Ty &skewness,
    Ty &kurtosis, T2 &mdev, Ty &sdev, const int maxmoment) {
    Ty meanl = do_mean_cpx<Ty, T2>(data, sz);
    mean = meanl;
    if (maxmoment == 1) {
      variance = skewness = kurtosis = sdev =
        std::complex<T2>(std::numeric_limits<T2>::quiet_NaN(), std::numeric_limits<T2>::quiet_NaN());
      mdev = std::numeric_limits<T2>::quiet_NaN();
      return;
    }

    T2 mdr = 0;
    T2 varr = 0;
    T2 vari = 0;
    if ((GDL_NTHREADS=parallelize( sz))==1) {
      for (SizeT i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        T2 cdatar = cdata.real();
        T2 cdatai = cdata.imag();
        varr += (cdatar * cdatar)-(cdatai * cdatai);
        vari += 2 * cdatar*cdatai;
        mdr += sqrt(cdatar * cdatar + cdatai * cdatai);
      }
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:varr,vari,mdr)
        for (OMPInt i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        T2 cdatar = cdata.real();
        T2 cdatai = cdata.imag();
        varr += (cdatar * cdatar)-(cdatai * cdatai);
        vari += 2 * cdatar*cdatai;
        mdr += sqrt(cdatar * cdatar + cdatai * cdatai);
      }
    }
    varr /= (sz - 1);
    vari /= (sz - 1);
    mdr /= sz;
    variance = std::complex<T2>(varr, vari);
    sdev = sqrt(variance);
    mdev = mdr;

    if (maxmoment == 2) {
      skewness = kurtosis =
        std::complex<T2>(std::numeric_limits<T2>::quiet_NaN(), std::numeric_limits<T2>::quiet_NaN());
      return;
    }
    T2 skewr = 0;
    T2 skewi = 0;
    if ((GDL_NTHREADS=parallelize( sz))==1) {
      for (SizeT i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        T2 cdatar = cdata.real();
        T2 cdatai = cdata.imag();
        skewr += (cdatar * cdatar * cdatar - 3.0 * cdatar * cdatai * cdatai) *
          exp(-0.75 * log(varr * varr + vari * vari)) *
          cos(0.15E1 * atan2(vari, varr))+(3.0 * cdatar * cdatar * cdatai - cdatai * cdatai * cdatai) *
          exp(-0.75 * log(varr * varr + vari * vari)) * sin(1.5 * atan2(vari, varr));

        skewi += (3.0 * cdatar * cdatar * cdatai - cdatai * cdatai * cdatai) *
          exp(-0.75 * log(varr * varr + vari * vari)) * cos(1.5 * atan2(vari, varr))-
          (cdatar * cdatar * cdatar - 3.0 * cdatar * cdatai * cdatai) *
          exp(-0.75 * log(varr * varr + vari * vari)) * sin(1.5 * atan2(vari, varr));
      }
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:skewr,skewi)
        for (OMPInt i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        T2 cdatar = cdata.real();
        T2 cdatai = cdata.imag();
        skewr += (cdatar * cdatar * cdatar - 3.0 * cdatar * cdatai * cdatai) *
          exp(-0.75 * log(varr * varr + vari * vari)) *
          cos(0.15E1 * atan2(vari, varr))+(3.0 * cdatar * cdatar * cdatai - cdatai * cdatai * cdatai) *
          exp(-0.75 * log(varr * varr + vari * vari)) * sin(1.5 * atan2(vari, varr));

        skewi += (3.0 * cdatar * cdatar * cdatai - cdatai * cdatai * cdatai) *
          exp(-0.75 * log(varr * varr + vari * vari)) * cos(1.5 * atan2(vari, varr))-
          (cdatar * cdatar * cdatar - 3.0 * cdatar * cdatai * cdatai) *
          exp(-0.75 * log(varr * varr + vari * vari)) * sin(1.5 * atan2(vari, varr));
      }
    }
    skewness = std::complex<T2>(skewr / sz, skewi / sz);
    if (maxmoment == 3) {
      kurtosis = std::complex<T2>(std::numeric_limits<T2>::quiet_NaN(), std::numeric_limits<T2>::quiet_NaN());
      return;
    }
    T2 kurtr = 0;
    T2 kurti = 0;
    if ((GDL_NTHREADS=parallelize(sz))==1) {
      for (SizeT i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        T2 cdatar = cdata.real();
        T2 cdatai = cdata.imag();
        kurtr += (cdatar * cdatar * cdatar * cdatar - 6.0 * cdatar * cdatar * cdatai * cdatai + cdatai *
          cdatai * cdatai * cdatai)*(varr * varr - vari * vari) / (pow(varr * varr - vari*vari, 2.0) +
          4.0 * varr * varr * vari * vari) + 2.0 * (4.0 * cdatar * cdatar * cdatar * cdatai -
          4.0 * cdatar * cdatai * cdatai * cdatai) * varr * vari /
          (pow(varr * varr - vari*vari, 2.0) +
          4.0 * varr * varr * vari * vari);
        kurti += (4.0 * cdatar * cdatar * cdatar * cdatai - 4.0 * cdatar * cdatai * cdatai * cdatai)*
          (varr * varr - vari * vari) / (pow(varr * varr - vari*vari, 2.0) + 4.0 * varr * varr * vari * vari) -
          2.0 * (cdatar * cdatar * cdatar * cdatar -
          6.0 * cdatar * cdatar * cdatai * cdatai + cdatai * cdatai * cdatai * cdatai) * varr * vari /
          (pow(varr * varr - vari*vari, 2.0) +
          4.0 * varr * varr * vari * vari);
      }
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:kurtr,kurti)
        for (OMPInt i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        T2 cdatar = cdata.real();
        T2 cdatai = cdata.imag();
        kurtr += (cdatar * cdatar * cdatar * cdatar - 6.0 * cdatar * cdatar * cdatai * cdatai + cdatai *
          cdatai * cdatai * cdatai)*(varr * varr - vari * vari) / (pow(varr * varr - vari*vari, 2.0) +
          4.0 * varr * varr * vari * vari) + 2.0 * (4.0 * cdatar * cdatar * cdatar * cdatai -
          4.0 * cdatar * cdatai * cdatai * cdatai) * varr * vari /
          (pow(varr * varr - vari*vari, 2.0) +
          4.0 * varr * varr * vari * vari);
        kurti += (4.0 * cdatar * cdatar * cdatar * cdatai - 4.0 * cdatar * cdatai * cdatai * cdatai)*
          (varr * varr - vari * vari) / (pow(varr * varr - vari*vari, 2.0) + 4.0 * varr * varr * vari * vari) -
          2.0 * (cdatar * cdatar * cdatar * cdatar -
          6.0 * cdatar * cdatar * cdatai * cdatai + cdatai * cdatai * cdatai * cdatai) * varr * vari /
          (pow(varr * varr - vari*vari, 2.0) +
          4.0 * varr * varr * vari * vari);
      }
    }
    kurtosis = std::complex<T2>((kurtr / sz) - 3, (kurti / sz) - 3);
  }

  template<typename Ty>
  static inline void do_moment_nan(const Ty* data, const SizeT sz, Ty &mean, Ty &variance, Ty &skewness,
    Ty &kurtosis, Ty &mdev, Ty &sdev, const int maxmoment) {
    Ty meanl = do_mean_nan(data, sz);
    mean = meanl;
    if (maxmoment == 1 || !std::isfinite(mean)) {
      variance = skewness = kurtosis = mdev = sdev = std::numeric_limits<float>::quiet_NaN();
      return;
    }

    Ty var = 0;
    Ty md = 0;
    SizeT k = 0;
    if ((GDL_NTHREADS=parallelize( sz))==1) {
      for (SizeT i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        if (std::isfinite(cdata)) {
          var += cdata*cdata;
          md += fabs(cdata);
          k += 1;
        }
      }
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:var,md,k)
        for (OMPInt i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        if (std::isfinite(cdata)) {
          var += cdata*cdata;
          md += fabs(cdata);
          k += 1;
        }
      }
    }
    if (k > 1) var /= (k - 1);
    else {
      variance = skewness = kurtosis = mdev = sdev = std::numeric_limits<float>::quiet_NaN();
      return;
    }
    variance = var;
    sdev = sqrt(var);
    mdev = md / k;
    if (maxmoment == 2 || var == 0) {
      skewness = kurtosis = std::numeric_limits<float>::quiet_NaN();
      return;
    }
    Ty skew = 0;
    if ((GDL_NTHREADS=parallelize( sz))==1) {
      for (SizeT i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        if (std::isfinite(cdata)) skew += (cdata * cdata * cdata) / (var * sdev);
      }
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:skew)
        for (OMPInt i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        if (std::isfinite(cdata)) skew += (cdata * cdata * cdata) / (var * sdev);
      }
    }
    skewness = skew / k;
    if (maxmoment == 3) {
      kurtosis = std::numeric_limits<float>::quiet_NaN();
      return;
    }
    Ty kurt = 0;
    if ((GDL_NTHREADS=parallelize( sz))==1) {
      for (SizeT i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        if (std::isfinite(cdata)) kurt += (cdata * cdata * cdata * cdata) / (var * var);
      }
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:kurt)
        for (OMPInt i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        if (std::isfinite(cdata)) kurt += (cdata * cdata * cdata * cdata) / (var * var);
      }
    }
    kurtosis = (kurt / k) - 3;
  }

  template<typename Ty, typename T2>
  static inline void do_moment_cpx_nan(const Ty* data, const SizeT sz, Ty &mean, Ty &variance, Ty &skewness,
    Ty &kurtosis, T2 &mdev, Ty &sdev, const int maxmoment) {
    Ty meanl = do_mean_cpx_nan<Ty, T2>(data, sz);
    mean = meanl;
    if (maxmoment == 1) {
      variance = skewness = kurtosis = sdev =
        std::complex<T2>(std::numeric_limits<T2>::quiet_NaN(), std::numeric_limits<T2>::quiet_NaN());
      mdev = std::numeric_limits<T2>::quiet_NaN();
      return;
    }
    SizeT kr = 0;
    SizeT ki = 0;
    T2 mdr = 0;
    T2 varr = 0;
    T2 vari = 0;
    if ((GDL_NTHREADS=parallelize( sz))==1) {
      for (SizeT i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        T2 cdatar = cdata.real();
        T2 cdatai = cdata.imag();
        if (std::isfinite(cdatar)) {
          varr += cdatar*cdatar;
          kr++;
        }
        if (std::isfinite(cdatai)) {
          vari += cdatai*cdatai;
          ki++;
        }
        if (std::isfinite(cdatar)) mdr += sqrt(cdatar * cdatar + cdatai * cdatai);
      }
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:varr,vari,mdr,kr,ki)
        for (OMPInt i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        T2 cdatar = cdata.real();
        T2 cdatai = cdata.imag();
        if (std::isfinite(cdatar)) {
          varr += cdatar*cdatar;
          kr++;
        }
        if (std::isfinite(cdatai)) {
          vari += cdatai*cdatai;
          ki++;
        }
        if (std::isfinite(cdatar)) mdr += sqrt(cdatar * cdatar + cdatai * cdatai);
      }
    }
    varr /= (kr - 1);
    vari /= (ki - 1);
    mdr /= kr;
    variance = std::complex<T2>(varr, vari);
    sdev = sqrt(variance);
    mdev = mdr;

    if (maxmoment == 2) {
      skewness = kurtosis =
        std::complex<T2>(std::numeric_limits<T2>::quiet_NaN(), std::numeric_limits<T2>::quiet_NaN());
      return;
    }
    T2 skewr = 0;
    T2 skewi = 0;
    if ((GDL_NTHREADS=parallelize( sz))==1) {
      for (SizeT i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        T2 cdatar = cdata.real();
        T2 cdatai = cdata.imag();
        if (std::isfinite(cdatar)) skewr += (cdatar * cdatar * cdatar - 3.0 * cdatar * cdatai * cdatai) *
          exp(-0.75 * log(varr * varr + vari * vari)) *
          cos(0.15E1 * atan2(vari, varr))+(3.0 * cdatar * cdatar * cdatai - cdatai * cdatai * cdatai) *
          exp(-0.75 * log(varr * varr + vari * vari)) * sin(1.5 * atan2(vari, varr));

        if (std::isfinite(cdatai)) skewi += (3.0 * cdatar * cdatar * cdatai - cdatai * cdatai * cdatai) *
          exp(-0.75 * log(varr * varr + vari * vari)) * cos(1.5 * atan2(vari, varr))-
          (cdatar * cdatar * cdatar - 3.0 * cdatar * cdatai * cdatai) *
          exp(-0.75 * log(varr * varr + vari * vari)) * sin(1.5 * atan2(vari, varr));
      }
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:skewr,skewi)
        for (OMPInt i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        T2 cdatar = cdata.real();
        T2 cdatai = cdata.imag();
        if (std::isfinite(cdatar)) skewr += (cdatar * cdatar * cdatar - 3.0 * cdatar * cdatai * cdatai) *
          exp(-0.75 * log(varr * varr + vari * vari)) *
          cos(0.15E1 * atan2(vari, varr))+(3.0 * cdatar * cdatar * cdatai - cdatai * cdatai * cdatai) *
          exp(-0.75 * log(varr * varr + vari * vari)) * sin(1.5 * atan2(vari, varr));

        if (std::isfinite(cdatai)) skewi += (3.0 * cdatar * cdatar * cdatai - cdatai * cdatai * cdatai) *
          exp(-0.75 * log(varr * varr + vari * vari)) * cos(1.5 * atan2(vari, varr))-
          (cdatar * cdatar * cdatar - 3.0 * cdatar * cdatai * cdatai) *
          exp(-0.75 * log(varr * varr + vari * vari)) * sin(1.5 * atan2(vari, varr));
      }
    }
    skewness = std::complex<T2>(skewr / kr, skewi / ki);
    if (maxmoment == 3) {
      kurtosis = std::complex<T2>(std::numeric_limits<T2>::quiet_NaN(), std::numeric_limits<T2>::quiet_NaN());
      return;
    }
    T2 kurtr = 0;
    T2 kurti = 0;
    if ((GDL_NTHREADS=parallelize( sz))==1) {
      for (SizeT i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        T2 cdatar = cdata.real();
        T2 cdatai = cdata.imag();
        if (std::isfinite(cdatar)) kurtr += (cdatar * cdatar * cdatar * cdatar - 6.0 * cdatar * cdatar * cdatai * cdatai + cdatai *
          cdatai * cdatai * cdatai)*(varr * varr - vari * vari) / (pow(varr * varr - vari * vari, 2.0) +
          4.0 * varr * varr * vari * vari) + 2.0 * (4.0 * cdatar * cdatar * cdatar * cdatai -
          4.0 * cdatar * cdatai * cdatai * cdatai) * varr * vari /
          (pow(varr * varr - vari * vari, 2.0) +
          4.0 * varr * varr * vari * vari);
        if (std::isfinite(cdatai)) kurti += (4.0 * cdatar * cdatar * cdatar * cdatai - 4.0 * cdatar * cdatai * cdatai * cdatai)*
          (varr * varr - vari * vari) / (pow(varr * varr - vari * vari, 2.0) + 4.0 * varr * varr * vari * vari) -
          2.0 * (cdatar * cdatar * cdatar * cdatar -
          6.0 * cdatar * cdatar * cdatai * cdatai + cdatai * cdatai * cdatai * cdatai) * varr * vari /
          (pow(varr * varr - vari * vari, 2.0) +
          4.0 * varr * varr * vari * vari);
      }
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS) reduction(+:kurtr,kurti)
        for (OMPInt i = 0; i < sz; ++i) {
        Ty cdata = data[i] - meanl;
        T2 cdatar = cdata.real();
        T2 cdatai = cdata.imag();
        if (std::isfinite(cdatar)) kurtr += (cdatar * cdatar * cdatar * cdatar - 6.0 * cdatar * cdatar * cdatai * cdatai + cdatai *
          cdatai * cdatai * cdatai)*(varr * varr - vari * vari) / (pow(varr * varr - vari * vari, 2.0) +
          4.0 * varr * varr * vari * vari) + 2.0 * (4.0 * cdatar * cdatar * cdatar * cdatai -
          4.0 * cdatar * cdatai * cdatai * cdatai) * varr * vari /
          (pow(varr * varr - vari * vari, 2.0) +
          4.0 * varr * varr * vari * vari);
        if (std::isfinite(cdatai)) kurti += (4.0 * cdatar * cdatar * cdatar * cdatai - 4.0 * cdatar * cdatai * cdatai * cdatai)*
          (varr * varr - vari * vari) / (pow(varr * varr - vari * vari, 2.0) + 4.0 * varr * varr * vari * vari) -
          2.0 * (cdatar * cdatar * cdatar * cdatar -
          6.0 * cdatar * cdatar * cdatai * cdatai + cdatai * cdatai * cdatai * cdatai) * varr * vari /
          (pow(varr * varr - vari * vari, 2.0) +
          4.0 * varr * varr * vari * vari);
      }
    }
    kurtosis = std::complex<T2>((kurtr / kr) - 3, (kurti / kr) - 3);
  }

  BaseGDL* moment_fun(EnvT* e) {
    BaseGDL* p0 = e->GetParDefined(0);

    if (p0->Type() == GDL_PTR)
      e->Throw("Pointer expression not allowed in this context: " + e->GetParString(0));
    if (p0->Type() == GDL_OBJ)
      e->Throw("Object expression not allowed in this context: " + e->GetParString(0));
    if (p0->Type() == GDL_STRUCT)
      e->Throw("Struct expression not allowed in this context: " + e->GetParString(0));

    static int doubleIx = e->KeywordIx("DOUBLE");
    bool dbl =
      (p0->Type() == GDL_DOUBLE ||
      p0->Type() == GDL_COMPLEXDBL ||
      e->KeywordSet(doubleIx));

    static int nanIx = e->KeywordIx("NAN");
    // Check possibility of Nan (not useful to speed down moment on integer data which
    // will never produce NaNs).
    bool possibleNaN = (p0->Type() == GDL_DOUBLE ||
      p0->Type() == GDL_FLOAT ||
      p0->Type() == GDL_COMPLEX ||
      p0->Type() == GDL_COMPLEXDBL);
    bool omitNaN = (e->BooleanKeywordAbsentOrSet(nanIx) && possibleNaN);

    //DIMENSION Kw
    static int dimIx = e->KeywordIx("DIMENSION");
    bool dimSet = e->KeywordSet(dimIx);

    //MAXMOMENT Kw. It limits the computation, even if a modifying kw of higher moment, such as "kurtosis" is present

    static int maxmIx = e->KeywordIx("MAXMOMENT");
    DLong maxmoment = 4;
    if (e->KeywordPresent(maxmIx)) e->AssureLongScalarKW(maxmIx, maxmoment);
    if (maxmoment > 4) maxmoment = 4;
    if (maxmoment < 1) maxmoment = 4;

    //MEAN Kw
    static int meanIx = e->KeywordIx("MEAN");
    int domean = e->KeywordPresent(meanIx);
    //KURTOSIS Kw
    static int kurtIx = e->KeywordIx("KURTOSIS");
    int dokurt = e->KeywordPresent(kurtIx);
    //SDEV Kw
    static int sdevIx = e->KeywordIx("SDEV");
    int dosdev = e->KeywordPresent(sdevIx);
    //MDEV Kw
    static int mdevIx = e->KeywordIx("MDEV");
    int domdev = e->KeywordPresent(mdevIx);
    //VARIANCE Kw
    static int varIx = e->KeywordIx("VARIANCE");
    int dovar = e->KeywordPresent(varIx);
    //SKEWNESS Kw
    static int skewIx = e->KeywordIx("SKEWNESS");
    int doskew = e->KeywordPresent(skewIx);


    DLong momentDim;
    if (dimSet) {
      e->AssureLongScalarKW(dimIx, momentDim);
      if (momentDim < 0 || momentDim > p0->Rank())
        e->Throw("Illegal keyword value for DIMENSION");
    }

    if (dimSet && p0->Rank() > 1) {
      momentDim -= 1; // user-supplied dimensions start with 1!

      // output dimension: copy srcDim to destDim
      dimension destDim = p0->Dim();
      dimension auxiliaryDim;
      // make array of dims for transpose
      DUInt* perm = new DUInt[p0->Rank()];
      ArrayGuard<DUInt> perm_guard(perm);
      //useful to reorder dims for transpose to order data in continuous order.
      DUInt i = 0, j = 0;
      for (i = 0; i < p0->Rank(); ++i) if (i != momentDim) {
          perm[j + 1] = i;
          j++;
        }
      perm[0] = momentDim;
      // resize destDim
      destDim.Remove(momentDim); //will be one dimension less
      SizeT nEl = destDim.NDimElementsConst(); //need to compute that here, before adding last dim.
      auxiliaryDim = destDim;

      destDim << 4; //add 4 as last dim
      //compute stride and number of elements of result:
      SizeT stride = p0->Dim(momentDim);


      //transpose p0 to arrange dimensions if momentDim is > 0. Do not forget to remove transposed array.
      bool clean_array = false;
      if (p0->Type() == GDL_COMPLEXDBL || (p0->Type() == GDL_COMPLEX && dbl)) {
        DComplexDblGDL* input = e->GetParAs<DComplexDblGDL>(0);
        if (momentDim != 0) {
          input = static_cast<DComplexDblGDL*> (static_cast<BaseGDL*> (input)->Transpose(perm));
          clean_array = true;
        }
        DComplexDblGDL* res = new DComplexDblGDL(destDim, BaseGDL::NOZERO);
        DComplexDblGDL* mean;
        DComplexDblGDL* var;
        DComplexDblGDL* skew;
        DComplexDblGDL* kurt;
        DComplexDblGDL* sdev;
        DDoubleGDL* mdev;
        if (domean) mean = new DComplexDblGDL(auxiliaryDim, BaseGDL::NOZERO);
        if (dovar) var = new DComplexDblGDL(auxiliaryDim, BaseGDL::NOZERO);
        if (doskew) skew = new DComplexDblGDL(auxiliaryDim, BaseGDL::NOZERO);
        if (dokurt) kurt = new DComplexDblGDL(auxiliaryDim, BaseGDL::NOZERO);
        if (dosdev) sdev = new DComplexDblGDL(auxiliaryDim, BaseGDL::NOZERO);
        if (domdev) mdev = new DDoubleGDL(auxiliaryDim, BaseGDL::NOZERO);
        if (omitNaN) {
          if ((GDL_NTHREADS=parallelize( nEl))==1) {
            for (SizeT i = 0; i < nEl; ++i) {
              DDouble mdevl;
              DComplexDbl sdevl;
              do_moment_cpx_nan<DComplexDbl, double>(&(*input)[i * stride], stride, (*res)[i], (*res)[i + nEl], (*res)[i + 2 * nEl], (*res)[i + 3 * nEl], mdevl, sdevl, maxmoment);
              if (domean) (*mean)[i] = (*res)[i];
              if (dovar) (*var)[i] = (*res)[i + nEl];
              if (doskew) (*skew)[i] = (*res)[i + 2 * nEl];
              if (dokurt) (*kurt)[i] = (*res)[i + 3 * nEl];
              if (dosdev) (*sdev)[i] = sdevl;
              if (domdev) (*mdev)[i] = mdevl;
            }
          } else {
            TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
              for (OMPInt i = 0; i < nEl; ++i) {
              DDouble mdevl;
              DComplexDbl sdevl;
              do_moment_cpx_nan<DComplexDbl, double>(&(*input)[i * stride], stride, (*res)[i], (*res)[i + nEl], (*res)[i + 2 * nEl], (*res)[i + 3 * nEl], mdevl, sdevl, maxmoment);
              if (domean) (*mean)[i] = (*res)[i];
              if (dovar) (*var)[i] = (*res)[i + nEl];
              if (doskew) (*skew)[i] = (*res)[i + 2 * nEl];
              if (dokurt) (*kurt)[i] = (*res)[i + 3 * nEl];
              if (dosdev) (*sdev)[i] = sdevl;
              if (domdev) (*mdev)[i] = mdevl;
            }
          }
        } else {
          if ((GDL_NTHREADS=parallelize( nEl))==1) {
            for (SizeT i = 0; i < nEl; ++i) {
              DDouble mdevl;
              DComplexDbl sdevl;
              do_moment_cpx<DComplexDbl, double>(&(*input)[i * stride], stride, (*res)[i], (*res)[i + nEl], (*res)[i + 2 * nEl], (*res)[i + 3 * nEl], mdevl, sdevl, maxmoment);
              if (domean) (*mean)[i] = (*res)[i];
              if (dovar) (*var)[i] = (*res)[i + nEl];
              if (doskew) (*skew)[i] = (*res)[i + 2 * nEl];
              if (dokurt) (*kurt)[i] = (*res)[i + 3 * nEl];
              if (dosdev) (*sdev)[i] = sdevl;
              if (domdev) (*mdev)[i] = mdevl;
            }
          } else {
            TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
              for (OMPInt i = 0; i < nEl; ++i) {
              DDouble mdevl;
              DComplexDbl sdevl;
              do_moment_cpx<DComplexDbl, double>(&(*input)[i * stride], stride, (*res)[i], (*res)[i + nEl], (*res)[i + 2 * nEl], (*res)[i + 3 * nEl], mdevl, sdevl, maxmoment);
              if (domean) (*mean)[i] = (*res)[i];
              if (dovar) (*var)[i] = (*res)[i + nEl];
              if (doskew) (*skew)[i] = (*res)[i + 2 * nEl];
              if (dokurt) (*kurt)[i] = (*res)[i + 3 * nEl];
              if (dosdev) (*sdev)[i] = sdevl;
              if (domdev) (*mdev)[i] = mdevl;
            }
          }
        }
        if (clean_array) delete input;
        if (domean) e->SetKW(meanIx, mean);
        if (dovar) e->SetKW(varIx, var);
        if (doskew) e->SetKW(skewIx, skew);
        if (dokurt) e->SetKW(kurtIx, kurt);
        if (dosdev) e->SetKW(sdevIx, sdev);
        if (domdev) e->SetKW(mdevIx, mdev);
        return res;
      } else if (p0->Type() == GDL_COMPLEX) {
        DComplexGDL* input = e->GetParAs<DComplexGDL>(0);
        if (momentDim != 0) {
          input = static_cast<DComplexGDL*> (static_cast<BaseGDL*> (input)->Transpose(perm));
          clean_array = true;
        }
        DComplexGDL* res = new DComplexGDL(destDim, BaseGDL::NOZERO);
        DComplexGDL* mean;
        DComplexGDL* var;
        DComplexGDL* skew;
        DComplexGDL* kurt;
        DComplexGDL* sdev;
        DFloatGDL* mdev;
        if (domean) mean = new DComplexGDL(auxiliaryDim, BaseGDL::NOZERO);
        if (dovar) var = new DComplexGDL(auxiliaryDim, BaseGDL::NOZERO);
        if (doskew) skew = new DComplexGDL(auxiliaryDim, BaseGDL::NOZERO);
        if (dokurt) kurt = new DComplexGDL(auxiliaryDim, BaseGDL::NOZERO);
        if (dosdev) sdev = new DComplexGDL(auxiliaryDim, BaseGDL::NOZERO);
        if (domdev) mdev = new DFloatGDL(auxiliaryDim, BaseGDL::NOZERO);
        if (omitNaN) {
          if ((GDL_NTHREADS=parallelize( nEl))==1) {
            for (SizeT i = 0; i < nEl; ++i) {
              DFloat mdevl;
              DComplex sdevl;
              do_moment_cpx_nan<DComplex, float>(&(*input)[i * stride], stride, (*res)[i], (*res)[i + nEl], (*res)[i + 2 * nEl], (*res)[i + 3 * nEl], mdevl, sdevl, maxmoment);
              if (domean) (*mean)[i] = (*res)[i];
              if (dovar) (*var)[i] = (*res)[i + nEl];
              if (doskew) (*skew)[i] = (*res)[i + 2 * nEl];
              if (dokurt) (*kurt)[i] = (*res)[i + 3 * nEl];
              if (dosdev) (*sdev)[i] = sdevl;
              if (domdev) (*mdev)[i] = mdevl;
            }
          } else {
            TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
              for (OMPInt i = 0; i < nEl; ++i) {
              DFloat mdevl;
              DComplex sdevl;
              do_moment_cpx_nan<DComplex, float>(&(*input)[i * stride], stride, (*res)[i], (*res)[i + nEl], (*res)[i + 2 * nEl], (*res)[i + 3 * nEl], mdevl, sdevl, maxmoment);
              if (domean) (*mean)[i] = (*res)[i];
              if (dovar) (*var)[i] = (*res)[i + nEl];
              if (doskew) (*skew)[i] = (*res)[i + 2 * nEl];
              if (dokurt) (*kurt)[i] = (*res)[i + 3 * nEl];
              if (dosdev) (*sdev)[i] = sdevl;
              if (domdev) (*mdev)[i] = mdevl;
            }
          }
        } else {
          if ((GDL_NTHREADS=parallelize( nEl))==1) {
            for (SizeT i = 0; i < nEl; ++i) {
              DFloat mdevl;
              DComplex sdevl;
              do_moment_cpx<DComplex, float>(&(*input)[i * stride], stride, (*res)[i], (*res)[i + nEl], (*res)[i + 2 * nEl], (*res)[i + 3 * nEl], mdevl, sdevl, maxmoment);
              if (domean) (*mean)[i] = (*res)[i];
              if (dovar) (*var)[i] = (*res)[i + nEl];
              if (doskew) (*skew)[i] = (*res)[i + 2 * nEl];
              if (dokurt) (*kurt)[i] = (*res)[i + 3 * nEl];
              if (dosdev) (*sdev)[i] = sdevl;
              if (domdev) (*mdev)[i] = mdevl;
            }
          } else {
            TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
              for (OMPInt i = 0; i < nEl; ++i) {
              DFloat mdevl;
              DComplex sdevl;
              do_moment_cpx<DComplex, float>(&(*input)[i * stride], stride, (*res)[i], (*res)[i + nEl], (*res)[i + 2 * nEl], (*res)[i + 3 * nEl], mdevl, sdevl, maxmoment);
              if (domean) (*mean)[i] = (*res)[i];
              if (dovar) (*var)[i] = (*res)[i + nEl];
              if (doskew) (*skew)[i] = (*res)[i + 2 * nEl];
              if (dokurt) (*kurt)[i] = (*res)[i + 3 * nEl];
              if (dosdev) (*sdev)[i] = sdevl;
              if (domdev) (*mdev)[i] = mdevl;
            }
          }
        }
        if (clean_array) delete input;
        if (domean) e->SetKW(meanIx, mean);
        if (dovar) e->SetKW(varIx, var);
        if (doskew) e->SetKW(skewIx, skew);
        if (dokurt) e->SetKW(kurtIx, kurt);
        if (dosdev) e->SetKW(sdevIx, sdev);
        if (domdev) e->SetKW(mdevIx, mdev);
        return res;
      } else {
        if (dbl) {
          DDoubleGDL* input = e->GetParAs<DDoubleGDL>(0);
          if (momentDim != 0) {
            input = static_cast<DDoubleGDL*> (static_cast<BaseGDL*> (input)->Transpose(perm));
            clean_array = true;
          }
          DDoubleGDL* res = new DDoubleGDL(destDim, BaseGDL::NOZERO);
          DDoubleGDL* mean;
          DDoubleGDL* var;
          DDoubleGDL* skew;
          DDoubleGDL* kurt;
          DDoubleGDL* sdev;
          DDoubleGDL* mdev;
          if (domean) mean = new DDoubleGDL(auxiliaryDim, BaseGDL::NOZERO);
          if (dovar) var = new DDoubleGDL(auxiliaryDim, BaseGDL::NOZERO);
          if (doskew) skew = new DDoubleGDL(auxiliaryDim, BaseGDL::NOZERO);
          if (dokurt) kurt = new DDoubleGDL(auxiliaryDim, BaseGDL::NOZERO);
          if (dosdev) sdev = new DDoubleGDL(auxiliaryDim, BaseGDL::NOZERO);
          if (domdev) mdev = new DDoubleGDL(auxiliaryDim, BaseGDL::NOZERO);
          if (omitNaN) {
            if ((GDL_NTHREADS=parallelize( nEl))==1) {
              for (SizeT i = 0; i < nEl; ++i) {
                DDouble mdevl;
                DDouble sdevl;
                do_moment_nan(&(*input)[i * stride], stride, (*res)[i], (*res)[i + nEl],
                  (*res)[i + 2 * nEl], (*res)[i + 3 * nEl], mdevl, sdevl, maxmoment);
                if (domean) (*mean)[i] = (*res)[i];
                if (dovar) (*var)[i] = (*res)[i + nEl];
                if (doskew) (*skew)[i] = (*res)[i + 2 * nEl];
                if (dokurt) (*kurt)[i] = (*res)[i + 3 * nEl];
                if (dosdev) (*sdev)[i] = sdevl;
                if (domdev) (*mdev)[i] = mdevl;
              }
            } else {
              TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
                for (OMPInt i = 0; i < nEl; ++i) {
                DDouble mdevl;
                DDouble sdevl;
                do_moment_nan(&(*input)[i * stride], stride, (*res)[i], (*res)[i + nEl],
                  (*res)[i + 2 * nEl], (*res)[i + 3 * nEl], mdevl, sdevl, maxmoment);
                if (domean) (*mean)[i] = (*res)[i];
                if (dovar) (*var)[i] = (*res)[i + nEl];
                if (doskew) (*skew)[i] = (*res)[i + 2 * nEl];
                if (dokurt) (*kurt)[i] = (*res)[i + 3 * nEl];
                if (dosdev) (*sdev)[i] = sdevl;
                if (domdev) (*mdev)[i] = mdevl;
              }
            }
          } else {
            if ((GDL_NTHREADS=parallelize( nEl))==1) {
              for (SizeT i = 0; i < nEl; ++i) {
                DDouble mdevl;
                DDouble sdevl;
                do_moment(&(*input)[i * stride], stride, (*res)[i], (*res)[i + nEl],
                  (*res)[i + 2 * nEl], (*res)[i + 3 * nEl], mdevl, sdevl, maxmoment);
                if (domean) (*mean)[i] = (*res)[i];
                if (dovar) (*var)[i] = (*res)[i + nEl];
                if (doskew) (*skew)[i] = (*res)[i + 2 * nEl];
                if (dokurt) (*kurt)[i] = (*res)[i + 3 * nEl];
                if (dosdev) (*sdev)[i] = sdevl;
                if (domdev) (*mdev)[i] = mdevl;
              }
            } else {
              TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
                for (OMPInt i = 0; i < nEl; ++i) {
                DDouble mdevl;
                DDouble sdevl;
                do_moment(&(*input)[i * stride], stride, (*res)[i], (*res)[i + nEl],
                  (*res)[i + 2 * nEl], (*res)[i + 3 * nEl], mdevl, sdevl, maxmoment);
                if (domean) (*mean)[i] = (*res)[i];
                if (dovar) (*var)[i] = (*res)[i + nEl];
                if (doskew) (*skew)[i] = (*res)[i + 2 * nEl];
                if (dokurt) (*kurt)[i] = (*res)[i + 3 * nEl];
                if (dosdev) (*sdev)[i] = sdevl;
                if (domdev) (*mdev)[i] = mdevl;
              }
            }
          }
          if (clean_array) delete input;
          if (domean) e->SetKW(meanIx, mean);
          if (dovar) e->SetKW(varIx, var);
          if (doskew) e->SetKW(skewIx, skew);
          if (dokurt) e->SetKW(kurtIx, kurt);
          if (dosdev) e->SetKW(sdevIx, sdev);
          if (domdev) e->SetKW(mdevIx, mdev);
          return res;
        } else {
          DFloatGDL* input = e->GetParAs<DFloatGDL>(0);
          if (momentDim != 0) {
            input = static_cast<DFloatGDL*> (static_cast<BaseGDL*> (input)->Transpose(perm));
            clean_array = true;
          }
          DFloatGDL* res = new DFloatGDL(destDim, BaseGDL::NOZERO);
          DFloatGDL* mean;
          DFloatGDL* var;
          DFloatGDL* skew;
          DFloatGDL* kurt;
          DFloatGDL* sdev;
          DFloatGDL* mdev;
          if (domean) mean = new DFloatGDL(auxiliaryDim, BaseGDL::NOZERO);
          if (dovar) var = new DFloatGDL(auxiliaryDim, BaseGDL::NOZERO);
          if (doskew) skew = new DFloatGDL(auxiliaryDim, BaseGDL::NOZERO);
          if (dokurt) kurt = new DFloatGDL(auxiliaryDim, BaseGDL::NOZERO);
          if (dosdev) sdev = new DFloatGDL(auxiliaryDim, BaseGDL::NOZERO);
          if (domdev) mdev = new DFloatGDL(auxiliaryDim, BaseGDL::NOZERO);
          if (omitNaN) {
            if ((GDL_NTHREADS=parallelize( nEl))==1) {
              for (SizeT i = 0; i < nEl; ++i) {
                DFloat mdevl;
                DFloat sdevl;
                do_moment_nan(&(*input)[i * stride], stride, (*res)[i], (*res)[i + nEl],
                  (*res)[i + 2 * nEl], (*res)[i + 3 * nEl], mdevl, sdevl, maxmoment);
                if (domean) (*mean)[i] = (*res)[i];
                if (dovar) (*var)[i] = (*res)[i + nEl];
                if (doskew) (*skew)[i] = (*res)[i + 2 * nEl];
                if (dokurt) (*kurt)[i] = (*res)[i + 3 * nEl];
                if (dosdev) (*sdev)[i] = sdevl;
                if (domdev) (*mdev)[i] = mdevl;
              }
            } else {
              TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
                for (OMPInt i = 0; i < nEl; ++i) {
                DFloat mdevl;
                DFloat sdevl;
                do_moment_nan(&(*input)[i * stride], stride, (*res)[i], (*res)[i + nEl],
                  (*res)[i + 2 * nEl], (*res)[i + 3 * nEl], mdevl, sdevl, maxmoment);
                if (domean) (*mean)[i] = (*res)[i];
                if (dovar) (*var)[i] = (*res)[i + nEl];
                if (doskew) (*skew)[i] = (*res)[i + 2 * nEl];
                if (dokurt) (*kurt)[i] = (*res)[i + 3 * nEl];
                if (dosdev) (*sdev)[i] = sdevl;
                if (domdev) (*mdev)[i] = mdevl;
              }
            }
          } else {
            if ((GDL_NTHREADS=parallelize( nEl))==1) {
              for (SizeT i = 0; i < nEl; ++i) {
                DFloat mdevl;
                DFloat sdevl;
                do_moment(&(*input)[i * stride], stride, (*res)[i], (*res)[i + nEl],
                  (*res)[i + 2 * nEl], (*res)[i + 3 * nEl], mdevl, sdevl, maxmoment);
                if (domean) (*mean)[i] = (*res)[i];
                if (dovar) (*var)[i] = (*res)[i + nEl];
                if (doskew) (*skew)[i] = (*res)[i + 2 * nEl];
                if (dokurt) (*kurt)[i] = (*res)[i + 3 * nEl];
                if (dosdev) (*sdev)[i] = sdevl;
                if (domdev) (*mdev)[i] = mdevl;
              }
            } else {
              TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
                for (OMPInt i = 0; i < nEl; ++i) {
                DFloat mdevl;
                DFloat sdevl;
                do_moment(&(*input)[i * stride], stride, (*res)[i], (*res)[i + nEl],
                  (*res)[i + 2 * nEl], (*res)[i + 3 * nEl], mdevl, sdevl, maxmoment);
                if (domean) (*mean)[i] = (*res)[i];
                if (dovar) (*var)[i] = (*res)[i + nEl];
                if (doskew) (*skew)[i] = (*res)[i + 2 * nEl];
                if (dokurt) (*kurt)[i] = (*res)[i + 3 * nEl];
                if (dosdev) (*sdev)[i] = sdevl;
                if (domdev) (*mdev)[i] = mdevl;
              }
            }
          }
          if (clean_array) delete input;
          if (domean) e->SetKW(meanIx, mean);
          if (dovar) e->SetKW(varIx, var);
          if (doskew) e->SetKW(skewIx, skew);
          if (dokurt) e->SetKW(kurtIx, kurt);
          if (dosdev) e->SetKW(sdevIx, sdev);
          if (domdev) e->SetKW(mdevIx, mdev);
          return res;
        }
      }
    } else {
      if (p0->Type() == GDL_COMPLEXDBL || (p0->Type() == GDL_COMPLEX && dbl)) {
        DComplexDblGDL* input = e->GetParAs<DComplexDblGDL>(0);
        DComplexDbl mean;
        DComplexDbl var;
        DComplexDbl skew;
        DComplexDbl kurt;
        DComplexDbl sdev;
        DDouble mdev;
        if (omitNaN) do_moment_cpx_nan<DComplexDbl, double>(&(*input)[0], input->N_Elements(), mean, var, skew, kurt, mdev, sdev, maxmoment);
        else do_moment_cpx<DComplexDbl, double>(&(*input)[0], input->N_Elements(), mean, var, skew, kurt, mdev, sdev, maxmoment);
        if (domean) e->SetKW(meanIx, new DComplexDblGDL(mean));
        if (dovar) e->SetKW(varIx, new DComplexDblGDL(var));
        if (doskew) e->SetKW(skewIx, new DComplexDblGDL(skew));
        if (dokurt) e->SetKW(kurtIx, new DComplexDblGDL(kurt));
        if (dosdev) e->SetKW(sdevIx, new DComplexDblGDL(sdev));
        if (domdev) e->SetKW(mdevIx, new DDoubleGDL(mdev));
        DComplexDblGDL* res = new DComplexDblGDL(4, BaseGDL::NOZERO);
        (*res)[0] = mean;
        (*res)[1] = var;
        (*res)[2] = skew;
        (*res)[3] = kurt;
        return res;
      } else if (p0->Type() == GDL_COMPLEX) {
        DComplexGDL* input = e->GetParAs<DComplexGDL>(0);
        DComplex mean;
        DComplex var;
        DComplex skew;
        DComplex kurt;
        DComplex sdev;
        DFloat mdev;
        if (omitNaN) do_moment_cpx_nan<DComplex, float>(&(*input)[0], input->N_Elements(), mean, var, skew, kurt, mdev, sdev, maxmoment);
        else do_moment_cpx<DComplex, float>(&(*input)[0], input->N_Elements(), mean, var, skew, kurt, mdev, sdev, maxmoment);
        if (domean) e->SetKW(meanIx, new DComplexGDL(mean));
        if (dovar) e->SetKW(varIx, new DComplexGDL(var));
        if (doskew) e->SetKW(skewIx, new DComplexGDL(skew));
        if (dokurt) e->SetKW(kurtIx, new DComplexGDL(kurt));
        if (dosdev) e->SetKW(sdevIx, new DComplexGDL(sdev));
        if (domdev) e->SetKW(mdevIx, new DFloatGDL(mdev));
        DComplexGDL* res = new DComplexGDL(4, BaseGDL::NOZERO);
        (*res)[0] = mean;
        (*res)[1] = var;
        (*res)[2] = skew;
        (*res)[3] = kurt;
        return res;
      } else {
        if (dbl) {
          DDoubleGDL* input = e->GetParAs<DDoubleGDL>(0);
          DDouble mean;
          DDouble var;
          DDouble skew;
          DDouble kurt;
          DDouble sdev;
          DDouble mdev;
          if (omitNaN) do_moment_nan(&(*input)[0], input->N_Elements(), mean, var, skew, kurt, mdev, sdev, maxmoment);
          else do_moment(&(*input)[0], input->N_Elements(), mean, var, skew, kurt, mdev, sdev, maxmoment);
          if (domean) e->SetKW(meanIx, new DDoubleGDL(mean));
          if (dovar) e->SetKW(varIx, new DDoubleGDL(var));
          if (doskew) e->SetKW(skewIx, new DDoubleGDL(skew));
          if (dokurt) e->SetKW(kurtIx, new DDoubleGDL(kurt));
          if (dosdev) e->SetKW(sdevIx, new DDoubleGDL(sdev));
          if (domdev) e->SetKW(mdevIx, new DDoubleGDL(mdev));
          DDoubleGDL* res = new DDoubleGDL(4, BaseGDL::NOZERO);
          (*res)[0] = mean;
          (*res)[1] = var;
          (*res)[2] = skew;
          (*res)[3] = kurt;
          return res;
        } else {
          DFloatGDL* input = e->GetParAs<DFloatGDL>(0);
          DFloat mean;
          DFloat var;
          DFloat skew;
          DFloat kurt;
          DFloat sdev;
          DFloat mdev;
          if (omitNaN) do_moment_nan(&(*input)[0], input->N_Elements(), mean, var, skew, kurt, mdev, sdev, maxmoment);
          else do_moment(&(*input)[0], input->N_Elements(), mean, var, skew, kurt, mdev, sdev, maxmoment);
          if (domean) e->SetKW(meanIx, new DFloatGDL(mean));
          if (dovar) e->SetKW(varIx, new DFloatGDL(var));
          if (doskew) e->SetKW(skewIx, new DFloatGDL(skew));
          if (dokurt) e->SetKW(kurtIx, new DFloatGDL(kurt));
          if (dosdev) e->SetKW(sdevIx, new DFloatGDL(sdev));
          if (domdev) e->SetKW(mdevIx, new DFloatGDL(mdev));
          DFloatGDL* res = new DFloatGDL(4, BaseGDL::NOZERO);
          (*res)[0] = mean;
          (*res)[1] = var;
          (*res)[2] = skew;
          (*res)[3] = kurt;
          return res;
        }
      }
    }
  }

  template<typename T> void pos_ishft_s(T* out, const SizeT n, const char s) {
    // parallelization is marginally useful as the loop is well paralleized by compiler.
    for (SizeT i = 0; i < n; ++i) out[i] <<= s;
  }

  template<typename T> void neg_ishft_s(T* out, const SizeT n, const char s) {
    // parallelization is marginally useful as the loop is well paralleized by compiler.
    for (SizeT i = 0; i < n; ++i) out[i] >>= s;
  }

  template<typename T> void ishft_m( const T* in, T* out, const SizeT n, const DLong* s) {
    if ((GDL_NTHREADS=parallelize( n))==1) {
      for (SizeT i = 0; i < n; ++i) {
        if (s[i] >= 0) out[i] = in[i] << s[i];
        else out[i] = in[i] >> -s[i];
      }
    } else {
      TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
        for (OMPInt i = 0; i < n; ++i) {
        if (s[i] >= 0) out[i] = in[i] << s[i];
        else out[i] = in[i] >> -s[i];
      }
    }
  }

  BaseGDL* ishft_single(BaseGDL* in, SizeT n, char s, bool pos) {
    BaseGDL* out = in->Dup();
    switch (in->Type()) {
    case GDL_BYTE:
    {
      DByte* _out = static_cast<DByte*> (out->DataAddr());
      if (pos) pos_ishft_s(_out, n, s);
      else neg_ishft_s(_out, n, s);
    }
      break;
    case GDL_UINT:
    {
      DUInt* _out = static_cast<DUInt*> (out->DataAddr());
      if (pos) pos_ishft_s(_out, n, s);
      else neg_ishft_s(_out, n, s);
    }
      break;
    case GDL_INT:
    {
      DInt* _out = static_cast<DInt*> (out->DataAddr());
      if (pos) pos_ishft_s(_out, n, s);
      else neg_ishft_s(_out, n, s);
    }
      break;
    case GDL_LONG:
    {
      DLong* _out = static_cast<DLong*> (out->DataAddr());
      if (pos) pos_ishft_s(_out, n, s);
      else neg_ishft_s(_out, n, s);
    }
      break;
    case GDL_ULONG:
    {
      DULong* _out = static_cast<DULong*> (out->DataAddr());
      if (pos) pos_ishft_s(_out, n, s);
      else neg_ishft_s(_out, n, s);
    }
      break;
    case GDL_LONG64:
    {
      DULong64* _out = static_cast<DULong64*> (out->DataAddr());
      if (pos) pos_ishft_s(_out, n, s);
      else neg_ishft_s(_out, n, s);
    }
      break;
    case GDL_ULONG64:
    {
      DLong64* _out = static_cast<DLong64*> (out->DataAddr());
      if (pos) pos_ishft_s(_out, n, s);
      else neg_ishft_s(_out, n, s);
    }
      break;
    default:
      throw;
    }
    return out;
  }

  BaseGDL* ishft_multiple(BaseGDL* in, DLongGDL* _s, SizeT n) {
    BaseGDL* out = in->New(n, BaseGDL::NOZERO);
    DLong* s = static_cast<DLong*> (_s->DataAddr());
    switch (in->Type()) {
    case GDL_BYTE:
    {
      DByte* _out = static_cast<DByte*> (out->DataAddr());
      DByte* _in = static_cast<DByte*> (in->DataAddr());
      ishft_m(_in , _out, n, s);
    }
      break;
    case GDL_UINT:
    {
      DUInt* _out = static_cast<DUInt*> (out->DataAddr());
      DUInt* _in = static_cast<DUInt*> (in->DataAddr());
      ishft_m(_in ,_out, n, s);
    }
      break;
    case GDL_INT:
    {
      DInt* _out = static_cast<DInt*> (out->DataAddr());
      DInt* _in = static_cast<DInt*> (in->DataAddr());
      ishft_m(_in ,_out, n, s);
    } 
      break;
    case GDL_LONG:
    {
      DLong* _out = static_cast<DLong*> (out->DataAddr());
      DLong* _in = static_cast<DLong*> (in->DataAddr());
      ishft_m(_in ,_out, n, s);
    }
      break;
    case GDL_ULONG:
    {
      DULong* _out = static_cast<DULong*> (out->DataAddr());
      DULong* _in = static_cast<DULong*> (in->DataAddr());
      ishft_m(_in, _out, n, s);
    }
      break;
    case GDL_LONG64:
    {
      DULong64* _out = static_cast<DULong64*> (out->DataAddr());
      DULong64* _in = static_cast<DULong64*> (in->DataAddr());
      ishft_m(_in, _out, n, s);
    }
      break;
    case GDL_ULONG64:
    {
      DLong64* _out = static_cast<DLong64*> (out->DataAddr());
      DLong64* _in = static_cast<DLong64*> (in->DataAddr());
      ishft_m(_in, _out, n, s);
    }
      break;
    default:
      throw;
    }
    return out;
  }

  BaseGDL* ishft_fun(EnvT* e) {
    SizeT nParam=e->NParam(2);
    
    Guard<BaseGDL>guard;

    BaseGDL* in = (e->GetParDefined(0));
	//note: res is always 0's type:
	//fill shift, using a large type Long as apparently IDL does
	DLongGDL* sss = e->GetParAs<DLongGDL>(1);

    DType typ = in->Type();
    //types are normally correct, so do not loose time looking for wrong types
    if (IntType(typ)) {
      //behaviour: minimum set of dimensions of arrays. strict scalars expanded to dimension,
      //keep array trace.
      SizeT nEl, finalN;
	  if (in->StrictScalar()) {
		finalN=sss->N_Elements();
		in = in->New(finalN, BaseGDL::INIT);
		guard.Reset(in);
	  } else {
		finalN=in->N_Elements();
		if (sss->N_Elements() > 1 && sss->N_Elements() < finalN) finalN=sss->N_Elements();
	  }

      //if sss is a singleton, or not:
      if (sss->N_Elements() == 1) {
        char shift;
        if ((*sss)[0] == 0) return in->Dup();
        else if ((*sss)[0] > 0) {
          if ((*sss)[0] > 254) shift = -1;
          else shift = (*sss)[0];
          return ishft_single(in, finalN, shift, true);
        } else {
          if ((*sss)[0] < -254) shift = -1;
          else shift = -(*sss)[0];
          return ishft_single(in, finalN, shift, false);
        }
      } else {
        return ishft_multiple(in, sss, finalN);
      }
    } else e->Throw("Operand must be integer:" + e->GetParString(0));
    return NULL; //pacify dumb compilers.
  }

  BaseGDL* shift_fun(EnvT* e) {
    SizeT nParam = e->NParam(2);

    BaseGDL* p0 = e->GetParDefined(0);

    SizeT nShift = nParam - 1;

    DLong sIx[ MAXRANK];

    // in fact, the second param can be a singleton or an array ...
    if (nShift == 1) {
      DLongGDL* s1v = e->GetParAs<DLongGDL>(1);

      if (s1v->N_Elements() == 1) {
        DLong s1;
        e->AssureLongScalarPar(1, s1);

        // IncRef[Obj] done for GDL_PTR and GDL_OBJ
        return p0->CShift(s1);
      }

      if (p0->Rank() != s1v->N_Elements())
        e->Throw("Incorrect number of arguments.");

      for (SizeT i = 0; i < s1v->N_Elements(); i++)
        sIx[ i] = (*s1v)[i];
    } else {

      if (p0->Rank() != nShift)
        e->Throw("Incorrect number of arguments.");

      //    DLong sIx[ MAXRANK];
      for (SizeT i = 0; i < nShift; i++)
        e->AssureLongScalarPar(i + 1, sIx[ i]);

      if (p0->Type() == GDL_OBJ)
        GDLInterpreter::IncRefObj(static_cast<DObjGDL*> (p0));
      else if (p0->Type() == GDL_PTR)
        GDLInterpreter::IncRef(static_cast<DPtrGDL*> (p0));

    }

    return p0->CShift(sIx);
  }

  BaseGDL* arg_present(EnvT* e) {
    e->NParam(1);

    if (!e->GlobalPar(0))
      return new DIntGDL(0);

    EnvBaseT* caller = e->Caller();
    if (caller == NULL)
      return new DIntGDL(0);

    BaseGDL** pp0 = &e->GetPar(0);

    int ix = caller->FindGlobalKW(pp0);
    if (ix == -1)
      return new DIntGDL(0);

    return new DIntGDL(1);
  }

  BaseGDL* eof_fun(EnvT* e) {
    e->NParam(1);

    DLong lun;
    e->AssureLongScalarPar(0, lun);
    //GD: see  #1187 discussion
    if (lun ==0) { //special stdin case
      char c=std::cin.get();
      if ( std::cin.eof() ) return new DIntGDL(1); else {std::cin.unget(); return new DIntGDL(0);}
    }
    
    bool stdLun = check_lun(e, lun);
    if (stdLun)
      return new DIntGDL(0);

    // nicer error message (Disregard if socket)
    if (fileUnits[ lun - 1].SockNum() == -1) {
      if (!fileUnits[ lun - 1].IsOpen())
        throw GDLIOException(e->CallingNode(), "File unit is not open: " + i2s(lun) + ".");

      if (fileUnits[ lun - 1].Eof())
        return new DIntGDL(1);
    } else {
      // Socket
      string *recvBuf = &fileUnits[ lun - 1].RecvBuf();
      if (recvBuf->size() == 0)
        return new DIntGDL(1);
    }
    return new DIntGDL(0);
  }

  BaseGDL* rebin_fun(EnvT* e) {
    SizeT nParam = e->NParam(2);

    BaseGDL* p0 = e->GetNumericParDefined(0);

    SizeT rank = p0->Rank();

    if (rank == 0)
      e->Throw("Expression must be an array in this context: " +
      e->GetParString(0));

    SizeT resDimInit[ MAXRANK];

    DLongGDL* p1 = e->GetParAs<DLongGDL>(1);
    if (p1->Rank() > 0 && nParam > 2)
      e->Throw("The new dimensions must either be specified as an array or as a set of scalars.");
    SizeT np = p1->Rank() == 0 ? nParam : p1->N_Elements() + 1;

    for (SizeT p = 1; p < np; ++p) {
      DLong newDim;
      if (p1->Rank() == 0) e->AssureLongScalarPar(p, newDim);
      else newDim = (*p1)[p - 1];

      if (newDim <= 0)
        e->Throw("Array dimensions must be greater than 0.");

      if (rank >= p) {
        SizeT oldDim = p0->Dim(p - 1);

        if (newDim > oldDim) {
          if ((newDim % oldDim) != 0)
            e->Throw("Result dimensions must be integer factor "
            "of original dimensions.");
        } else {
          if ((oldDim % newDim) != 0)
            e->Throw("Result dimensions must be integer factor "
            "of original dimensions.");
        }
      }

      resDimInit[ p - 1] = newDim;
    }

    dimension resDim(resDimInit, np - 1);

    static int sampleIx = e->KeywordIx("SAMPLE");
    bool sample = e->KeywordSet(sampleIx);

    return p0->Rebin(resDim, sample);
  }

  BaseGDL* obj_class(EnvT* e) {
    SizeT nParam = e->NParam();

    static int countIx = e->KeywordIx("COUNT");
    static int superIx = e->KeywordIx("SUPERCLASS");

    bool super = e->KeywordSet(superIx);

    bool count = e->KeywordPresent(countIx);
    if (count)
      e->AssureGlobalKW(countIx);

    if (nParam > 0) {
      BaseGDL* p0 = e->GetParDefined(0);

      if (p0->Type() != GDL_STRING && p0->Type() != GDL_OBJ)
        e->Throw("Argument must be a scalar object reference or string: " +
        e->GetParString(0));

      if (!p0->Scalar())
        e->Throw("Expression must be a scalar or 1 element "
        "array in this context: " + e->GetParString(0));

      DStructDesc* objDesc;

      if (p0->Type() == GDL_STRING) {
        DString objName;
        e->AssureScalarPar<DStringGDL>(0, objName);
        objName = StrUpCase(objName);

        objDesc = FindObjectInStructList(structList, objName);
        if (objDesc == NULL) {
          if (count)
            e->SetKW(countIx, new DLongGDL(0));
          return new DStringGDL("");
        }
      } else // GDL_OBJ
      {
        DObj objRef;
        e->AssureScalarPar<DObjGDL>(0, objRef);

        if (objRef == 0) {
          if (count)
            e->SetKW(countIx, new DLongGDL(0));
          return new DStringGDL("");
        }

        DStructGDL* oStruct;
        try {
          oStruct = e->GetObjHeap(objRef);
        } catch (GDLInterpreter::HeapException&) { // non valid object
          if (count)
            e->SetKW(countIx, new DLongGDL(0));
          return new DStringGDL("");
        }

        objDesc = oStruct->Desc(); // cannot be NULL
      }

      if (!super) {
        if (count)
          e->SetKW(countIx, new DLongGDL(1));
        return new DStringGDL(objDesc->Name());
      }

      vector< string> pNames;
      objDesc->GetParentNames(pNames);

      SizeT nNames = pNames.size();

      if (count)
        e->SetKW(countIx, new DLongGDL(nNames));

      if (nNames == 0) {
        return new DStringGDL("");
      }

      DStringGDL* res = new DStringGDL(dimension(nNames),BaseGDL::NOZERO);

      for (SizeT i = 0; i < nNames; ++i) {
        (*res)[i] = pNames[i];
      }

      return res;
    }

    if (super)
      e->Throw("Conflicting keywords.");

    vector< string> objNames;
    for (SizeT i = 0; i < structList.size(); ++i) {
      if ((structList[i]->FunList().size() + structList[i]->ProList().size()) == 0) continue;
      objNames.push_back(structList[i]->Name());
    }
    SizeT nObj = objNames.size();
    if (count) e->SetKW(countIx, new DLongGDL(nObj));
    if (nObj > 0) {
      DStringGDL* res = new DStringGDL(dimension(nObj), BaseGDL::NOZERO);

      for (SizeT i = 0; i < nObj; ++i) {
        (*res)[i] = objNames[i];
      }
      return res;
    } else return new DStringGDL("");

  }

  BaseGDL* obj_hasmethod(EnvT* e) {
    SizeT nParam = e->NParam(2);
    //trace_me = trace_arg();
    BaseGDL*& p0 = e->GetPar(0);
    if (p0 == NULL || p0->Type() != GDL_OBJ)
      e->Throw("Object reference type required in this context: " +
      e->GetParString(0));

    BaseGDL* p1 = e->GetParDefined(1);
    if (p1->Type() != GDL_STRING)
      e->Throw("Methods can be referenced only with names (strings)");
    DStringGDL* p1S = static_cast<DStringGDL*> (p1);
    DObjGDL* pObj = static_cast<DObjGDL*> (p0);
    SizeT nObj = p0->StrictScalar() ? 1 : p0->N_Elements();
    DByteGDL* res = new DByteGDL(dimension(nObj),BaseGDL::ZERO);
    Guard<DByteGDL> res_guard(res);
    DByteGDL* altres = new DByteGDL(dimension(nObj),BaseGDL::ZERO);
    Guard<DByteGDL> altres_guard(altres);
    GDLInterpreter* interpreter = e->Interpreter();

    for (SizeT iobj = 0; iobj < nObj; ++iobj) {
      if (((*res)[iobj] != 0) || ((*altres)[iobj] != 0)) continue;
      DObj s = (*static_cast<DObjGDL*> (p0))[iobj];
      if (s != 0) {
        //          DStructGDL* oStruct = e->GetObjHeap( (*pObj)[iobj]);
        DStructGDL* oStruct = e->GetObjHeap(s);
        //if(trace_me) std::cout << " oStruct";
        DStructDesc* odesc = oStruct->Desc();
        int passed = 1;
        for (SizeT m = 0; m < p1->N_Elements(); m++) {
          DString method = StrUpCase((*p1S)[m]);
          //          if(trace_me) std::cout << method;
          if (odesc->GetFun(method) != NULL) continue;
          if (odesc->GetPro(method) != NULL) continue;
          passed = 0;
          break;
        }
        (*res)[iobj] = passed;
        for (SizeT i = iobj + 1; i < nObj; ++i) {
          if (interpreter->ObjValid((*pObj)[ i]))
            if (e->GetObjHeap((*pObj)[i])->Desc() == odesc) {
              (*res)[i] = passed;
              (*altres)[i] = 1 - passed;
            }
        }
      } // else if(trace_me) std::cout << " 0 ";
    }
    if (p0->StrictScalar())
      return new DByteGDL((*res)[0]);
    else return res_guard.release();
  }

  BaseGDL* obj_isa(EnvT* e) {
    e->NParam(2);
    DString className;
    e->AssureScalarPar<DStringGDL>(1, className);
    className = StrUpCase(className);
    if (className == "IDL_OBJECT")
      className = GDL_OBJECT_NAME;
    else if (className == "IDL_CONTAINER")
      className = GDL_CONTAINER_NAME;
    BaseGDL* p0 = e->GetPar(0);
    //nObjects is the number of objects or strings passed in array format.
    SizeT nElem = p0->N_Elements(); // NULLOBJ has still 1 element

    DByteGDL* res = new DByteGDL(p0->Dim()); // zero

    if (p0->Type() == GDL_OBJ) {
      DObjGDL* pObj = static_cast<DObjGDL*> (p0);
      if (pObj) { //pObj protection probably overkill.
          for (SizeT i = 0; i < nElem; ++i) {
          if (e->Interpreter()->ObjValid((*pObj)[ i])) {
            DStructGDL* oStruct = e->GetObjHeap((*pObj)[i]);
            if (oStruct->Desc()->IsParent(className))
              (*res)[i] = 1;
          }
        }
        return res;
      }
    } else if (p0->Type() == GDL_STRING) {
      std::cerr << "OBJ_ISA: not implemented for strings, only objects (FIXME)." << endl;
      for (SizeT i = 0; i < nElem; ++i) {
        (*res)[i] = 0;
      }
      return res;
    } else e->Throw("Object reference type required in this context: " + e->GetParString(0));
    return NULL;
  }

  BaseGDL* n_tags(EnvT* e) {
    e->NParam(1);

    BaseGDL* p0 = e->GetPar(0);
    if (p0 == NULL)
      return new DLongGDL(0);

    if (p0->Type() != GDL_STRUCT)
      return new DLongGDL(0);

    DStructGDL* s = static_cast<DStructGDL*> (p0);

    //static int lengthIx = e->KeywordIx( "DATA_LENGTH");
    //bool length = e->KeywordSet( lengthIx);

    // we don't know now how to distinguish the 2 following cases
    static int datalengthIx = e->KeywordIx("DATA_LENGTH");
    static int lengthIx = e->KeywordIx("LENGTH");

    if (e->KeywordSet(datalengthIx))
      return new DLongGDL(s->SizeofTags());

    if (e->KeywordSet(lengthIx))
      return new DLongGDL(s->Sizeof());

    return new DLongGDL(s->Desc()->NTags());
  }

  BaseGDL* bytscl(EnvT* e) {
    SizeT nParam = e->NParam(1);

    BaseGDL* p0 = e->GetNumericParDefined(0);

    static int minIx = e->KeywordIx("MIN");
    static int maxIx = e->KeywordIx("MAX");
    static int topIx = e->KeywordIx("TOP");
    static int nanIx = e->KeywordIx("NAN");
    bool possibleNaN = (p0->Type() == GDL_DOUBLE ||
      p0->Type() == GDL_FLOAT ||
      p0->Type() == GDL_COMPLEX ||
      p0->Type() == GDL_COMPLEXDBL);
    bool omitNaN = (e->BooleanKeywordAbsentOrSet(nanIx) && possibleNaN);

    //the following is going to be wrong in cases where TOP is so negative that a Long does not suffice.
    //Besides, a template version for each different type would be faster and probably the only solution to get the
    //correct behavior in all cases.
    DLong topL = 255;
    if (e->GetKW(topIx) != NULL)  e->AssureLongScalarKW(topIx, topL);
    if (topL > 255) topL = 255; // Bug corrected: Topl cannot be > 255.
    DDouble dTop = static_cast<DDouble> (topL); //Topl can be extremely negative.

    DDouble min;
    bool minSet = false;
    // SA: handling 3 parameters to emulate undocumented IDL behaviour
    //     of translating second and third arguments to MIN and MAX, respectively
    //     (parameters have precedence over keywords)
    if (nParam >= 2) {
      e->AssureDoubleScalarPar(1, min);
      minSet = true;
    } else if (e->GetKW(minIx) != NULL) {
      e->AssureDoubleScalarKW(minIx, min);
      minSet = true;
    }

    DDouble max;
    bool maxSet = false;
    if (nParam == 3) {
      e->AssureDoubleScalarPar(2, max);
      maxSet = true;
    } else if (e->GetKW(maxIx) != NULL) {
      e->AssureDoubleScalarKW(maxIx, max);
      maxSet = true;
    }

    DDoubleGDL* dRes = static_cast<DDoubleGDL*> (p0->Convert2(GDL_DOUBLE, BaseGDL::COPY));

    DLong maxEl, minEl;
    if (!maxSet || !minSet)
      dRes->MinMax(&minEl, &maxEl, NULL, NULL, omitNaN);
    if (!minSet)
      min = (*dRes)[ minEl];
    if (!maxSet)
      max = (*dRes)[ maxEl];

    //    cout << "Min/max :" << min << " " << max << endl;

    SizeT nEl = dRes->N_Elements();
    if ((GDL_NTHREADS=parallelize( nEl))==1) {
      if (IntType(p0->Type())) {
        //Is a thread pool function
        for (SizeT i = 0; i < nEl; ++i) {
          DDouble& d = (*dRes)[ i];
          if (d <= min) (*dRes)[ i] = 0;
          else if (d >= max) (*dRes)[ i] = dTop;
          else {
            // SA: floor is used for integer types to simulate manipulation on input data types
            (*dRes)[ i] = floor(((dTop + 1.)*(d - min) - 1.) / (max - min));
          }
        }
      } else {
        for (SizeT i = 0; i < nEl; ++i) {
          DDouble& d = (*dRes)[ i];
          if (omitNaN && (isnan(d) || isinf(d))) (*dRes)[ i] = 0;
          else if (d <= min) (*dRes)[ i] = 0;
          else if (d >= max) (*dRes)[ i] = dTop;
          else {
            // SA (?): here floor is used (instead of round) to simulate IDL behaviour
            (*dRes)[ i] = floor(((dTop + .9999)*(d - min)) / (max - min));
          }
        }
      }
    } else {
      if (IntType(p0->Type())) {
        //Is a thread pool function
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
          for (OMPInt i = 0; i < nEl; ++i) {
          DDouble& d = (*dRes)[ i];
          if (d <= min) (*dRes)[ i] = 0;
          else if (d >= max) (*dRes)[ i] = dTop;
          else {
            // SA: floor is used for integer types to simulate manipulation on input data types
            (*dRes)[ i] = floor(((dTop + 1.)*(d - min) - 1.) / (max - min));
          }
        }
      } else {
        TRACEOMP(__FILE__, __LINE__)
#pragma omp parallel for num_threads(GDL_NTHREADS)
          for (OMPInt i = 0; i < nEl; ++i) {
          DDouble& d = (*dRes)[ i];
          if (omitNaN && (isnan(d) || isinf(d))) (*dRes)[ i] = 0;
          else if (d <= min) (*dRes)[ i] = 0;
          else if (d >= max) (*dRes)[ i] = dTop;
          else {
            // SA (?): here floor is used (instead of round) to simulate IDL behaviour
            (*dRes)[ i] = floor(((dTop + .9999)*(d - min)) / (max - min));
          }
        }
      }
    }
    return dRes->Convert2(GDL_BYTE);
  }

  BaseGDL* strtok_fun(EnvT* e) {
    SizeT nParam = e->NParam(1);

    DString stringIn;
    e->AssureStringScalarPar(0, stringIn);

    DString pattern = " \t";
    if (nParam > 1) {
      e->AssureStringScalarPar(1, pattern);
    }

    static int extractIx = e->KeywordIx("EXTRACT");
    bool extract = e->KeywordSet(extractIx);

    static int countIx = e->KeywordIx("COUNT");
    bool countPresent = e->KeywordPresent(countIx);

    static int lengthIx = e->KeywordIx("LENGTH");
    bool lengthPresent = e->KeywordPresent(lengthIx);

    static int pre0Ix = e->KeywordIx("PRESERVE_NULL");
    bool pre0 = e->KeywordSet(pre0Ix);

    static int regexIx = e->KeywordIx("REGEX");
    bool regex = e->KeywordSet(regexIx);
    char err_msg[MAX_REGEXPERR_LENGTH];
    regex_t regexp;

    static int foldCaseIx = e->KeywordIx("FOLD_CASE");
    bool foldCaseKW = e->KeywordSet(foldCaseIx);
    //FOLD_CASE can only be specified if the REGEX keyword is set
    if (!regex && foldCaseKW) e->Throw("Conflicting keywords.");

    vector<long> tokenStart;
    vector<long> tokenLen;

    int strLen = stringIn.length();

    DString escape = "";
    static int ESCAPEIx = e->KeywordIx("ESCAPE");

    //ESCAPE cannot be specified with the FOLD_CASE or REGEX keywords.
    if (regex && e->KeywordPresent(ESCAPEIx)) e->Throw("Conflicting keywords.");
    if (foldCaseKW && e->KeywordPresent(ESCAPEIx)) e->Throw("Conflicting keywords.");

    vector<long> escList;
	if (e->KeywordSet(ESCAPEIx)) {
	  e->AssureStringScalarKWIfPresent(ESCAPEIx, escape); //must be a singleton.
	  size_t pos = 0;
	  while (pos != std::string::npos) {
		pos = stringIn.find_first_of(escape, pos);
		if (pos != string::npos) {
		  escList.push_back(pos + 1); // remember escaped char
		  pos += 2; // skip escaped char
		}
	  }
	}
    vector<long>::iterator escBeg = escList.begin();
    vector<long>::iterator escEnd = escList.end();

    long tokB = 0;
    long tokE;
    long nextE = 0;
    long actLen;
    //special case: pattern void string
    if (pattern.size() == 0) {
      if (lengthPresent) {
        e->AssureGlobalKW(lengthIx);
        e->SetKW(lengthIx, new DLongGDL(0));
      }
      if (countPresent) {
        e->AssureGlobalKW(countIx);
        e->SetKW(countIx, new DLongGDL(0));
      }
      if (!extract) return new DLongGDL(0);
      else return new DStringGDL("");
    }

    // If regex then compile regex.
    // set the compile flags to use the REG_ICASE facility in case /FOLD_CASE is given.
    int cflags = REG_EXTENDED;
    if (foldCaseKW)
      cflags |= REG_ICASE;

    if (regex) {
      if (pattern == " \t") pattern = " "; // regcomp doesn't like "\t" JMG
      int compRes = regcomp(&regexp, pattern.c_str(), cflags);
      if (compRes) {
        regerror(compRes, &regexp, err_msg, MAX_REGEXPERR_LENGTH);
        e->Throw("Error processing regular expression: " +
          pattern + "\n           " + string(err_msg) + ".");
      }
    }

    if (foldCaseKW && !regex) { //duplicate pattern with ascii chars upcased
      pattern = pattern + StrUpCase(pattern);
    }
    for (;;) {
      regmatch_t pmatch[1];
      if (regex) {
        int matchres = regexec(&regexp, stringIn.c_str() + nextE, 1, pmatch, 0);
        tokE = matchres ? -1 : pmatch[0].rm_so;
      } else {
        tokE = stringIn.find_first_of(pattern, nextE);
      }

      if (tokE == string::npos) {
        actLen = strLen - tokB;
        if (actLen > 0 || pre0) {
          tokenStart.push_back(tokB);
          tokenLen.push_back(actLen);
        }
        break;
      }

      if (find(escBeg, escEnd, tokE) == escEnd) {
        if (regex) actLen = tokE;
        else actLen = tokE - tokB;
        if (actLen > 0 || pre0) {
          tokenStart.push_back(tokB);
          tokenLen.push_back(actLen);
        }
        if (regex) tokB += pmatch[0].rm_eo;
        else tokB = tokE + 1;
      }
      if (regex) nextE += pmatch[0].rm_eo;
      else nextE = tokE + 1;
    } // for(;;)

    if (regex) regfree(&regexp);

    SizeT nTok = tokenStart.size();
    if (countPresent) {
      e->AssureGlobalKW(countIx);
      if (nTok > 0) {
        DLongGDL* count = new DLongGDL(nTok);
        e->SetKW(countIx, count);
      } else {
        e->SetKW(countIx, new DLongGDL(0));
      }
    }

    if (lengthPresent) {
      e->AssureGlobalKW(lengthIx);

      if (nTok > 0) {
        dimension dim(nTok);
        DLongGDL* len = new DLongGDL(dim,BaseGDL::NOZERO);
        for (int i = 0; i < nTok; i++)
          (*len)[i] = tokenLen[i];

        e->SetKW(lengthIx, len);
      } else {
        e->SetKW(lengthIx, new DLongGDL(0));
      }
    }

    if (!extract) {

      if (nTok == 0) return new DLongGDL(0);

      dimension dim(nTok);
      DLongGDL* d = new DLongGDL(dim,BaseGDL::NOZERO);
      for (int i = 0; i < nTok; i++)
        (*d)[i] = tokenStart[i];
      return d;
    } else {

      // EXTRACT
      if (nTok == 0) return new DStringGDL("");

      dimension dim(nTok);
      DStringGDL *d = new DStringGDL(dim,BaseGDL::NOZERO);
      for (int i = 0; i < nTok; i++) {
        (*d)[i] = stringIn.substr(tokenStart[i], tokenLen[i]);

        // remove escape
        DString& act = (*d)[i];
        long escPos = act.find_first_of(escape, 0);
        while (escPos != string::npos) {
          act = act.substr(0, escPos) + act.substr(escPos + 1);
          escPos = act.find_first_of(escape, escPos + 1);
        }
      }
      return d;
    }
  }

  BaseGDL* getenv_fun(EnvT* e) {
    SizeT nParam = e->NParam();

    static int environmentIx = e->KeywordIx("ENVIRONMENT");
    bool environment = e->KeywordSet(environmentIx);

    SizeT nEnv;
    DStringGDL* env;

    if (environment) {

      if (nParam != 0)
        e->Throw("Incorrect number of arguments.");

      // determine number of environment entries
      for (nEnv = 0; environ[nEnv] != NULL; ++nEnv);

      dimension dim(nEnv);
      env = new DStringGDL(dim,BaseGDL::NOZERO);

      // copy stuff into local string array
      for (SizeT i = 0; i < nEnv; ++i)
        (*env)[i] = environ[i];

    } else {

      if (nParam != 1)
        e->Throw("Incorrect number of arguments.");

      DStringGDL* name = e->GetParAs<DStringGDL>(0);
      nEnv = name->N_Elements();

      env = new DStringGDL(name->Dim(),BaseGDL::NOZERO);

      // copy the stuff into local string only if param found
      char *resPtr;
      for (SizeT i = 0; i < nEnv; ++i) {
        // handle special environment variables
        // GDL_TMPDIR, IDL_TMPDIR
        if ((*name)[i] == "GDL_TMPDIR" || (*name)[i] == "IDL_TMPDIR") {
          resPtr = getenv((*name)[i].c_str());

          if (resPtr != NULL) {
            (*env)[i] = resPtr;
          } else {
            //        (*env)[i] = SysVar::Dir();
#ifdef _WIN32
            WCHAR tmpBuf[MAX_PATH];
            GetTempPathW(MAX_PATH, tmpBuf);
            char c_tmpBuf[MAX_PATH];
            WideCharToMultiByte(CP_ACP, 0, tmpBuf, MAX_PATH, c_tmpBuf, MAX_PATH, NULL, NULL);
            (*env)[i] = c_tmpBuf;
#else
            // AC 2017/10/19 : why _PATH_VARTMP_, not just _PATH_TMP_
            (*env)[i] = _PATH_TMP;
#endif
          }
          AppendIfNeeded((*env)[i], lib::PathSeparator());
        } else // normal environment variables
          if ((resPtr = getenv((*name)[i].c_str())))
          (*env)[i] = resPtr;
      }
    }

    return env;
  }

  BaseGDL* tag_names_fun(EnvT* e) {
    SizeT nParam = e->NParam();
    BaseGDL* p = e->GetParDefined(0);
    DStructGDL* struc = nullptr;
    if (p->Type() == DObjGDL::t) {
      DObjGDL* obj = static_cast<DObjGDL*> (p);
      DObj objRef;
      if (obj && obj->Scalar(objRef)) {
        try {
          struc = e->GetObjHeap(objRef);
        } catch (GDLInterpreter::HeapException&) {
        }
      }
    } else if (p->Type() == DStructGDL::t) {
      struc = static_cast<DStructGDL*> (p);
    }

    if (!struc) {
      e->Throw("Error: Failed to obtain structure. Input type: " + p->TypeStr());
    }

    static int structureNameIx = e->KeywordIx("STRUCTURE_NAME");
    bool structureName = e->KeywordSet(structureNameIx);

    DStringGDL* tagNames;

    if (structureName) {

      if ((*struc).Desc()->Name() != "$truct") {
        tagNames = new DStringGDL((*struc).Desc()->Name());
      } else {
        tagNames = new DStringGDL("");
      }
    } else {
      SizeT nTags = (*struc).Desc()->NTags();
      tagNames = new DStringGDL(dimension(nTags),BaseGDL::NOZERO);
      for (int i = 0; i < nTags; ++i) {
        (*tagNames)[i] = (*struc).Desc()->TagName(i);
      }
    }

    return tagNames;

  }

  // AC 12-Oc-2011: better version for: len=len, /Extract and /Sub
  // but it is still not perfect

  BaseGDL* stregex_fun(EnvT* e) {
    SizeT nParam = e->NParam(2);

    DStringGDL* stringExpr = e->GetParAs<DStringGDL>(0);
    dimension dim = stringExpr->Dim();

    DString pattern;
    e->AssureStringScalarPar(1, pattern);
    if (pattern.size() <= 0) {
      e->Throw("Error processing regular expression: " + pattern +
        "\n           empty (sub)expression");
    }

    static int booleanIx = e->KeywordIx("BOOLEAN");
    bool booleanKW = e->KeywordSet(booleanIx);

    static int extractIx = e->KeywordIx("EXTRACT");
    bool extractKW = e->KeywordSet(extractIx);

    static int foldCaseIx = e->KeywordIx("FOLD_CASE");
    bool foldCaseKW = e->KeywordSet(foldCaseIx);

    //XXXpch: this is wrong, should check arg_present
    static int lengthIx = e->KeywordIx("LENGTH");
    bool lengthKW = e->KeywordPresent(lengthIx);

    static int subexprIx = e->KeywordIx("SUBEXPR");
    bool subexprKW = e->KeywordSet(subexprIx);

    if (booleanKW && (subexprKW || extractKW || lengthKW))
      e->Throw("Conflicting keywords.");

    char err_msg[MAX_REGEXPERR_LENGTH];

    // set the compile flags
    int cflags = REG_EXTENDED;
    if (foldCaseKW)
      cflags |= REG_ICASE;
    if (booleanKW)
      cflags |= REG_NOSUB;

    // compile the regular expression
    regex_t regexp;
    int compRes = regcomp(&regexp, pattern.c_str(), cflags);
    SizeT nSubExpr = regexp.re_nsub + 1;

    //    cout << regexp.re_nsub << endl;

    if (compRes) {
      regerror(compRes, &regexp, err_msg, MAX_REGEXPERR_LENGTH);
      e->Throw("Error processing regular expression: " +
        pattern + "\n           " + string(err_msg) + ".");
    }

    BaseGDL* result;

    if (booleanKW)
      result = new DByteGDL(dim,BaseGDL::ZERO); //must not use BaseGDL::NOZERO see below.
    else if (extractKW && !subexprKW) {
      //  cout << "my pb ! ? dim= " << dim << endl;
      result = new DStringGDL(dim,BaseGDL::ZERO);
    } else if (subexprKW) {
      //  cout << "my pb 2 ? dim= " << dim << endl;
      dimension subExprDim = dim;
      subExprDim >> nSubExpr; // m_schellens: commented in, needed
      if (extractKW)
        result = new DStringGDL(subExprDim,BaseGDL::ZERO);
      else
        result = new DLongGDL(subExprDim,BaseGDL::ZERO);
    } else
      result = new DLongGDL(dim,BaseGDL::ZERO);

    DLongGDL* len = NULL;
    if (lengthKW) {
      e->AssureGlobalKW(lengthIx);
      if (subexprKW) {
        dimension subExprDim = dim;
        subExprDim >> nSubExpr; // m_schellens: commented in, needed
        len = new DLongGDL(subExprDim,BaseGDL::NOZERO);
      } else {
        len = new DLongGDL(dim,BaseGDL::NOZERO);
      }
      for (SizeT i = 0; i < len->N_Elements(); ++i)
        (*len)[i] = -1;
    }

    int nmatch = 1;
    if (subexprKW) nmatch = nSubExpr;

    regmatch_t* pmatch = new regmatch_t[nSubExpr];
    ArrayGuard<regmatch_t> pmatchGuard(pmatch);

    //    cout << "dim " << dim.NDimElements() << endl;
    for (SizeT s = 0; s < dim.NDimElements(); ++s) {
      int eflags = 0;

      for (SizeT sE = 0; sE < nSubExpr; ++sE)
        pmatch[sE].rm_so = -1;

      // now match towards the string
      int matchres = regexec(&regexp, (*stringExpr)[s].c_str(), nmatch, pmatch, eflags);

      // subexpressions
      if (extractKW && subexprKW) {

        // Loop through subexpressions & fill output array
        for (SizeT i = 0; i < nSubExpr; ++i) {
          if (pmatch[i].rm_so != -1)
            (*static_cast<DStringGDL*> (result))[i + s * nSubExpr] =
            (*stringExpr)[s].substr(pmatch[i].rm_so, pmatch[i].rm_eo - pmatch[i].rm_so);
          //          (*stringExpr)[i+s*nSubExpr].substr( pmatch[i].rm_so,  pmatch[i].rm_eo - pmatch[i].rm_so);
          if (lengthKW)
            (*len)[i + s * nSubExpr] = pmatch[i].rm_so != -1 ? pmatch[i].rm_eo - pmatch[i].rm_so : -1;
          //            (*len)[i+s*nSubExpr] = pmatch[i].rm_eo - pmatch[i].rm_so;
        }
      } else if (subexprKW) {
        //      cout << "je ne comprends pas v2: "<< nSubExpr << endl;

        // Loop through subexpressions & fill output array
        for (SizeT i = 0; i < nSubExpr; ++i) {
          (* static_cast<DLongGDL*> (result))[i + s * nSubExpr] = pmatch[i].rm_so;
          if (lengthKW)
            (*len)[i + s * nSubExpr] = pmatch[i].rm_so != -1 ? pmatch[i].rm_eo - pmatch[i].rm_so : -1;
        }
      } else {
        if (booleanKW)
          (* static_cast<DByteGDL*> (result))[s] = (matchres == 0);
        else if (extractKW) // !subExprKW
        {
          if (matchres == 0)
            (* static_cast<DStringGDL*> (result))[s] =
            (*stringExpr)[s].substr(pmatch[0].rm_so,
            pmatch[0].rm_eo - pmatch[0].rm_so);
        } else
          (*static_cast<DLongGDL*> (result))[s] = matchres ? -1 : pmatch[0].rm_so;
      }

      if (lengthKW && !subexprKW)
        //(*len)[s] = pmatch[0].rm_eo - pmatch[0].rm_so;
        (*len)[s] = pmatch[0].rm_so != -1 ? pmatch[0].rm_eo - pmatch[0].rm_so : -1;

    }

    regfree(&regexp);

    if (lengthKW)
      e->SetKW(lengthIx, len);

    return result;
  }

  BaseGDL* routine_filepath(EnvT* e) {
    SizeT nParam = e->NParam();
    DStringGDL* p0S;
    Guard<DStringGDL> p0S_guard;
    if (nParam > 1) e->Throw("Incorrect number of arguments.");
    if (nParam > 0) {
      BaseGDL* p0 = e->GetParDefined(0);
      if (p0->Type() != GDL_STRING)
        e->Throw("String expression required in this context: " + e->GetParString(0));
      p0S = static_cast<DStringGDL*> (p0);
    } else { // routine_filepath()
      p0S = new DStringGDL(dynamic_cast<DSubUD*> ((e->Caller())->GetPro())->ObjectName());
      p0S_guard.Init(p0S);
    }

    static int is_functionIx = e->KeywordIx("IS_FUNCTION");
    bool is_functionKW = e->KeywordSet(is_functionIx);
    static int eitherIx = e->KeywordIx("EITHER");
    bool eitherKW = e->KeywordSet(eitherIx);

    SizeT nPath = p0S->N_Elements();
    DStringGDL* res = new DStringGDL(p0S->Dim(), BaseGDL::NOZERO);
    Guard<DStringGDL> res_guard(res);

    DString name;
    string FullFileName;
    for (int iPath = 0; iPath < nPath; ++iPath) {

      name = StrUpCase((*p0S)[iPath]);

      bool found = false;
      FullFileName = "";
      int i;
      if (eitherKW || !is_functionKW) {
        DPro *p=GetDPro(name);
        if (p!=NULL) {FullFileName = p->GetFilename(); found=true;}
      }
      if (!found && (is_functionKW || eitherKW)) {
        DFun *f=GetDFun(name);
        if (f!=NULL) FullFileName = f->GetFilename();
      }
      (*res)[iPath] = FullFileName;
    }
    //    if(nParam == 0) return new DStringGDL(FullFileName);
    return res_guard.release();
  }

  //AC 2019 (see "routine_name.pro". Here another way to catch the name ...)

  BaseGDL* routine_name_fun(EnvT* e) {
    EnvStackT& callStack = e->Interpreter()->CallStack();
    string name = callStack.back()->GetProName();
    return new DStringGDL(name);
  }

  BaseGDL* routine_info(EnvT* e) {
    SizeT nParam = e->NParam();
    if (nParam > 1) e->Throw("Incorrect number of arguments.");

    static int functionsIx = e->KeywordIx("FUNCTIONS");
    bool functionsKW = e->KeywordSet(functionsIx);
    static int systemIx = e->KeywordIx("SYSTEM");
    bool systemKW = e->KeywordSet(systemIx);
    
	// All GDL routines are ENABLED so the ENABLED keyword is just tested as it implies "/SYS".
    static int ENABLED = e->KeywordIx("ENABLED");
    if (e->KeywordSet(ENABLED)) systemKW=true;
	
    static int DISABLED = e->KeywordIx("DISABLED");
    // GDL does not have disabled routines. 
    if (e->KeywordSet(DISABLED)) return new DStringGDL("");

    static int parametersIx = e->KeywordIx("PARAMETERS");
    bool parametersKW = e->KeywordSet(parametersIx);
    static int sourceIx = e->KeywordIx("SOURCE");
    bool sourceKW = e->KeywordSet(sourceIx);
    static int UNRESOLVED = e->KeywordIx("UNRESOLVED");
    bool unresolved = e->KeywordSet(UNRESOLVED);

	if (unresolved) { 
	  SizeT n=unknownProList.size();
	  if (functionsKW) n=unknownFunList.size();
	  if (n == 0) return new DStringGDL("");
	  DStringGDL* res=new DStringGDL(dimension(n), BaseGDL::NOZERO);
	  SizeT k=0;
	  if (functionsKW) {
	   for ( UnknownFunListT::iterator q=unknownFunList.begin(); q!=unknownFunList.end(); ++q) (*res)[k++]=(*q);
	  } else {
	   for ( UnknownProListT::iterator q=unknownProList.begin(); q!=unknownProList.end(); ++q) (*res)[k++]=(*q);
	  }
	  return res;
	}
// Job not done, "VARIABLES" is in WarnKwList in definition at libinit.cpp    
//    static int VARIABLES = e->KeywordIx("VARIABLES");
//    bool variables = e->KeywordSet(VARIABLES);
//	if (variables) return new DStringGDL("");
    
    if (sourceKW) {

      // sanity checks
      if (systemKW) e->Throw("Conflicting keywords.");

      DString raw_name, name;
      string FullFileName;
      bool found = FALSE;
      DStructGDL* stru;
      DStructDesc* stru_desc;


      if (nParam == 1) {
        // getting the routine name from the first parameter (must be a singleton)
        e->AssureScalarPar<DStringGDL>(0, raw_name);
        name = StrUpCase(raw_name);
        int i;
        if (functionsKW) {
            DFun *f=GetDFun(name);
            if (f!=NULL) FullFileName = f->GetFilename(); else e->Throw("% Attempt to call undefined/not compiled function: '" + raw_name + "'");
        } else {
            if (name == "$MAIN$") {
              found = true;
              FullFileName = "";
            } else {
              DPro *p=GetDPro(name);
              if (p!=NULL) FullFileName = p->GetFilename(); else e->Throw("% Attempt to call undefined/not compiled procedure: '" + raw_name + "'");
            }
        }

        // creating the output anonymous structure
        stru_desc = new DStructDesc("$truct");
        SpDString aString;
        stru_desc->AddTag("NAME", &aString);
        stru_desc->AddTag("PATH", &aString);
        stru = new DStructGDL(stru_desc, dimension());

        // filling the structure with information about the routine
        stru->InitTag("NAME", DStringGDL(name));
        stru->InitTag("PATH", DStringGDL(FullFileName));
        return stru;

      } else {
        // creating the output anonymous structure
        stru_desc = new DStructDesc("$truct");
        SpDString aString;
        stru_desc->AddTag("NAME", &aString);
        stru_desc->AddTag("PATH", &aString);

        //always starts with $MAIN$
        SizeT N = (functionsKW) ? funList.size() + 1 : proList.size() + 1;
        stru = new DStructGDL(stru_desc, dimension(N));
        (*static_cast<DStringGDL*> (stru->GetTag((SizeT) 0, 0)))[0] = "$MAIN$";

        if (functionsKW) {
          SizeT ii = 1;
          for (FunListT::iterator i = funList.begin(); i != funList.end(); ++i) { //funList complete explore: ok
            (*static_cast<DStringGDL*> (stru->GetTag((SizeT) 0, ii)))[0] = (*i)->ObjectName();
            (*static_cast<DStringGDL*> (stru->GetTag((SizeT) 1, ii)))[0] = (*i)->GetFilename();
            ii++;
          }
        } else {
          SizeT ii = 1;
          for (ProListT::iterator i = proList.begin(); i != proList.end(); ++i) { //proList complete explore: ok
            (*static_cast<DStringGDL*> (stru->GetTag((SizeT) 0, ii)))[0] = (*i)->ObjectName();
            (*static_cast<DStringGDL*> (stru->GetTag((SizeT) 1, ii)))[0] = (*i)->GetFilename();
            ii++;
          }
        }
        return stru;
      }
    }

    if (parametersKW) {
      // sanity checks
      if (systemKW) e->Throw("Conflicting keywords.");

      // getting the routine name from the first parameter
      DString name;
      e->AssureScalarPar<DStringGDL>(0, name);
      name = StrUpCase(name);

      DSubUD* routine = functionsKW
        ? static_cast<DSubUD*> (funList[GDLInterpreter::GetFunIx(name)]) //throws if not found
        : static_cast<DSubUD*> (proList[GDLInterpreter::GetProIx(name)]);//throws if absent
      SizeT np = routine->NPar(), nk = routine->NKey();

      // creating the output anonymous structure
      DStructDesc* stru_desc = new DStructDesc("$truct");
      SpDLong aLong;
      stru_desc->AddTag("NUM_ARGS", &aLong);
      stru_desc->AddTag("NUM_KW_ARGS", &aLong);
      if (np > 0) {
        SpDString aStringArr(dimension((int) np));
        stru_desc->AddTag("ARGS", &aStringArr);
      }
      if (nk > 0) {
        SpDString aStringArr(dimension((int) nk));
        stru_desc->AddTag("KW_ARGS", &aStringArr);
      }
      DStructGDL* stru = new DStructGDL(stru_desc, dimension());

      // filling the structure with information about the routine
      stru->InitTag("NUM_ARGS", DLongGDL(np));
      stru->InitTag("NUM_KW_ARGS", DLongGDL(nk));
      if (np > 0) {
        DStringGDL *pnames = new DStringGDL(dimension(np),BaseGDL::NOZERO);
        for (SizeT p = 0; p < np; ++p) (*pnames)[p] = routine->GetVarName(nk + p);
        stru->InitTag("ARGS", *pnames);
        GDLDelete(pnames);
      }
      if (nk > 0) {
        DStringGDL *knames = new DStringGDL(dimension(nk),BaseGDL::NOZERO);
        for (SizeT k = 0; k < nk; ++k) (*knames)[k] = routine->GetKWName(k);
        stru->InitTag("KW_ARGS", *knames);
        GDLDelete(knames);
      }

      // returning
      return stru;
    }


    //    if( functionsKW || systemKW || nParam == 0)
    //      {
    vector<DString> subList;

    if (functionsKW) {
      if (systemKW) {
        SizeT n = libFunList.size();
        if (n == 0) return new DStringGDL("");
        for (SizeT i = 0; i < n; ++i) subList.push_back(libFunList[ i]->ObjectName());
      } else {
        SizeT n = funList.size();
        if (n == 0) return new DStringGDL("");
        for (SizeT i = 0; i < n; ++i) subList.push_back(funList[ i]->ObjectName());
      }
    } else {
      if (systemKW) {
        SizeT n = libProList.size();
        if (n == 0) return new DStringGDL("");
        for (SizeT i = 0; i < n; ++i) subList.push_back(libProList[ i]->ObjectName());
      } else {
        SizeT n = proList.size();
        if (n == 0) return new DStringGDL("$MAIN$");
        subList.push_back("$MAIN$");
        for (SizeT i = 0; i < n; ++i) subList.push_back(proList[ i]->ObjectName());
      }
    }

    sort(subList.begin(), subList.end());
    SizeT nS = subList.size();

    DStringGDL* res = new DStringGDL(dimension(nS), BaseGDL::NOZERO);
    for (SizeT s = 0; s < nS; ++s) (*res)[ s] = subList[ s];

    return res;
    //      }
  }

  BaseGDL* temporary_fun(EnvT* e) {
    SizeT nParam = e->NParam(1);

    BaseGDL** p0 = &e->GetParDefined(0);

    BaseGDL* ret = *p0;

    *p0 = NULL; // make parameter undefined
    return ret;
  }

  BaseGDL* memory_fun(EnvT* e) {
    SizeT nParam = e->NParam(0);

    BaseGDL* ret;
    static int kw_l64_Ix = e->KeywordIx("L64");
    bool kw_l64 = e->KeywordSet(kw_l64_Ix);
    // TODO: IDL-doc mentions about automatically switching to L64 if needed

    static int structureIx = e->KeywordIx("STRUCTURE");
    if (e->KeywordSet(structureIx)) {
      // returning structure
      if (kw_l64) {
        ret = new DStructGDL("IDL_MEMORY64");
        DStructGDL* retStru = static_cast<DStructGDL*> (ret);
        (retStru->GetTag(retStru->Desc()->TagIndex("CURRENT")))->InitFrom(DLong64GDL(MemStats::GetCurrent()));
        (retStru->GetTag(retStru->Desc()->TagIndex("NUM_ALLOC")))->InitFrom(DLong64GDL(MemStats::GetNumAlloc()));
        (retStru->GetTag(retStru->Desc()->TagIndex("NUM_FREE")))->InitFrom(DLong64GDL(MemStats::GetNumFree()));
        (retStru->GetTag(retStru->Desc()->TagIndex("HIGHWATER")))->InitFrom(DLong64GDL(MemStats::GetHighWater()));
      } else {
        ret = new DStructGDL("IDL_MEMORY");
        DStructGDL* retStru = static_cast<DStructGDL*> (ret);
        (retStru->GetTag(retStru->Desc()->TagIndex("CURRENT")))->InitFrom(DLongGDL(MemStats::GetCurrent()));
        (retStru->GetTag(retStru->Desc()->TagIndex("NUM_ALLOC")))->InitFrom(DLongGDL(MemStats::GetNumAlloc()));
        (retStru->GetTag(retStru->Desc()->TagIndex("NUM_FREE")))->InitFrom(DLongGDL(MemStats::GetNumFree()));
        (retStru->GetTag(retStru->Desc()->TagIndex("HIGHWATER")))->InitFrom(DLongGDL(MemStats::GetHighWater()));
      }
    } else {
      static int Ix_kw_current = e->KeywordIx("CURRENT");
      static int Ix_kw_num_alloc = e->KeywordIx("NUM_ALLOC");
      static int Ix_kw_num_free = e->KeywordIx("NUM_FREE");
      static int Ix_kw_highwater = e->KeywordIx("HIGHWATER");

      bool kw_current = e->KeywordSet(Ix_kw_current);
      bool kw_num_alloc = e->KeywordSet(Ix_kw_num_alloc);
      bool kw_num_free = e->KeywordSet(Ix_kw_num_free);
      bool kw_highwater = e->KeywordSet(Ix_kw_highwater);

      // Following the IDL documentation: mutually exclusive keywords
      // IDL behaves different, incl. segfaults with selected kw combinations
      if (kw_current + kw_num_alloc + kw_num_free + kw_highwater > 1)
        e->Throw("CURRENT, NUM_ALLOC, NUM_FREE & HIGHWATER keywords"
        " are mutually exclusive");

      if (kw_current) {
        if (kw_l64) ret = new DLong64GDL(MemStats::GetCurrent());
        else ret = new DLongGDL(MemStats::GetCurrent());
      }
      else if (kw_num_alloc) {
        if (kw_l64) ret = new DLong64GDL(MemStats::GetNumAlloc());
        else ret = new DLongGDL(MemStats::GetNumAlloc());
      } else if (kw_num_free) {
        if (kw_l64) ret = new DLong64GDL(MemStats::GetNumFree());
        else ret = new DLongGDL(MemStats::GetNumFree());
      } else if (kw_highwater) {
        if (kw_l64) ret = new DLong64GDL(MemStats::GetHighWater());
        else ret = new DLongGDL(MemStats::GetHighWater());
      } else {
        // returning 4-element array
        if (kw_l64) {
          ret = new DLong64GDL(dimension(4),BaseGDL::NOZERO);
          (*static_cast<DLong64GDL*> (ret))[0] = MemStats::GetCurrent();
          (*static_cast<DLong64GDL*> (ret))[1] = MemStats::GetNumAlloc();
          (*static_cast<DLong64GDL*> (ret))[2] = MemStats::GetNumFree();
          (*static_cast<DLong64GDL*> (ret))[3] = MemStats::GetHighWater();
        } else {
          ret = new DLongGDL(dimension(4),BaseGDL::NOZERO);
          (*static_cast<DLongGDL*> (ret))[0] = MemStats::GetCurrent();
          (*static_cast<DLongGDL*> (ret))[1] = MemStats::GetNumAlloc();
          (*static_cast<DLongGDL*> (ret))[2] = MemStats::GetNumFree();
          (*static_cast<DLongGDL*> (ret))[3] = MemStats::GetHighWater();
        }
      }
    }

    return ret;
  }

  inline DByte StrCmp(const string& s1, const string& s2, DLong n) {
    if (n <= 0) return 1;
    if (s1.substr(0, n) == s2.substr(0, n)) return 1;
    return 0;
  }

  inline DByte StrCmp(const string& s1, const string& s2) {
    if (s1 == s2) return 1;
    return 0;
  }

  inline DByte StrCmpFold(const string& s1, const string& s2, DLong n) {
    if (n <= 0) return 1;
    if (StrUpCase(s1.substr(0, n)) == StrUpCase(s2.substr(0, n))) return 1;
    return 0;
  }

  inline DByte StrCmpFold(const string& s1, const string& s2) {
    if (StrUpCase(s1) == StrUpCase(s2)) return 1;
    return 0;
  }

  BaseGDL* strcmp_fun(EnvT* e) {
    SizeT nParam = e->NParam(2);

    DStringGDL* s0 = static_cast<DStringGDL*> (e->GetParAs< DStringGDL>(0));
    DStringGDL* s1 = static_cast<DStringGDL*> (e->GetParAs< DStringGDL>(1));

    DLongGDL* l2 = NULL;
    if (nParam > 2) {
      l2 = static_cast<DLongGDL*> (e->GetParAs< DLongGDL>(2));
    }

    static int foldIx = e->KeywordIx("FOLD_CASE");
    bool fold = e->KeywordSet(foldIx);

    if (s0->Scalar() && s1->Scalar()) {
      if (l2 == NULL) {
        if (fold)
          return new DByteGDL(StrCmpFold((*s0)[0], (*s1)[0]));
        else
          return new DByteGDL(StrCmp((*s0)[0], (*s1)[0]));
      } else {
        DByteGDL* res = new DByteGDL(l2->Dim(), BaseGDL::NOZERO);
        SizeT nEl = l2->N_Elements();
        if (fold)
          for (SizeT i = 0; i < nEl; ++i)
            (*res)[i] = StrCmpFold((*s0)[0], (*s1)[0], (*l2)[i]);
        else
          for (SizeT i = 0; i < nEl; ++i)
            (*res)[i] = StrCmp((*s0)[0], (*s1)[0], (*l2)[i]);
        return res;
      }
    } else // at least one array
    {
      if (l2 == NULL) {
        if (s0->Scalar()) {
          DByteGDL* res = new DByteGDL(s1->Dim(), BaseGDL::NOZERO);
          SizeT nEl = s1->N_Elements();
          if (fold)
            for (SizeT i = 0; i < nEl; ++i)
              (*res)[i] = StrCmpFold((*s0)[0], (*s1)[i]);
          else
            for (SizeT i = 0; i < nEl; ++i)
              (*res)[i] = StrCmp((*s0)[0], (*s1)[i]);
          return res;
        } else if (s1->Scalar()) {
          DByteGDL* res = new DByteGDL(s0->Dim(), BaseGDL::NOZERO);
          SizeT nEl = s0->N_Elements();
          if (fold)
            for (SizeT i = 0; i < nEl; ++i)
              (*res)[i] = StrCmpFold((*s0)[i], (*s1)[0]);
          else
            for (SizeT i = 0; i < nEl; ++i)
              (*res)[i] = StrCmp((*s0)[i], (*s1)[0]);
          return res;
        } else // both arrays
        {
          DByteGDL* res;
          SizeT nEl;
          if (s0->N_Elements() <= s1->N_Elements()) {
            res = new DByteGDL(s0->Dim(), BaseGDL::NOZERO);
            nEl = s0->N_Elements();
          } else {
            res = new DByteGDL(s1->Dim(), BaseGDL::NOZERO);
            nEl = s1->N_Elements();
          }
          if (fold)
            for (SizeT i = 0; i < nEl; ++i)
              (*res)[i] = StrCmpFold((*s0)[i], (*s1)[i]);
          else
            for (SizeT i = 0; i < nEl; ++i)
              (*res)[i] = StrCmp((*s0)[i], (*s1)[i]);
          return res;
        }
      } else // l2 != NULL
      {
        DByteGDL* res;
        SizeT nEl;
        bool l2Scalar = l2->Scalar();
        if (s0->Scalar()) {
          if (l2Scalar || s1->N_Elements() <= l2->N_Elements()) {
            res = new DByteGDL(s1->Dim(), BaseGDL::NOZERO);
            nEl = s1->N_Elements();
          } else {
            res = new DByteGDL(l2->Dim(), BaseGDL::NOZERO);
            nEl = l2->N_Elements();
          }
          if (fold)
            for (SizeT i = 0; i < nEl; ++i)
              (*res)[i] = StrCmpFold((*s0)[0], (*s1)[i], (*l2)[l2Scalar ? 0 : i]);
          else
            for (SizeT i = 0; i < nEl; ++i)
              (*res)[i] = StrCmp((*s0)[0], (*s1)[i], (*l2)[l2Scalar ? 0 : i]);
          return res;
        } else if (s1->Scalar()) {
          if (l2Scalar || s0->N_Elements() <= l2->N_Elements()) {
            res = new DByteGDL(s0->Dim(), BaseGDL::NOZERO);
            nEl = s0->N_Elements();
          } else {
            res = new DByteGDL(l2->Dim(), BaseGDL::NOZERO);
            nEl = l2->N_Elements();
          }
          if (fold)
            for (SizeT i = 0; i < nEl; ++i)
              (*res)[i] = StrCmpFold((*s0)[i], (*s1)[0], (*l2)[l2Scalar ? 0 : i]);
          else
            for (SizeT i = 0; i < nEl; ++i)
              (*res)[i] = StrCmp((*s0)[i], (*s1)[0], (*l2)[l2Scalar ? 0 : i]);
          return res;
        } else // s1 and s2 are arrays
        {
          if (l2Scalar)
            if (s0->N_Elements() <= s1->N_Elements()) {
              res = new DByteGDL(s0->Dim(), BaseGDL::NOZERO);
              nEl = s0->N_Elements();
            } else {
              res = new DByteGDL(s1->Dim(), BaseGDL::NOZERO);
              nEl = s1->N_Elements();
            } else {
            if (s0->N_Elements() <= s1->N_Elements())
              if (s0->N_Elements() <= l2->N_Elements()) {
                res = new DByteGDL(s0->Dim(), BaseGDL::NOZERO);
                nEl = s0->N_Elements();
              } else {
                res = new DByteGDL(l2->Dim(), BaseGDL::NOZERO);
                nEl = l2->N_Elements();
              } else
              if (s1->N_Elements() <= l2->N_Elements()) {
              res = new DByteGDL(s1->Dim(), BaseGDL::NOZERO);
              nEl = s1->N_Elements();
            } else {
              res = new DByteGDL(l2->Dim(), BaseGDL::NOZERO);
              nEl = l2->N_Elements();
            }
          }
          if (fold)
            for (SizeT i = 0; i < nEl; ++i)
              (*res)[i] = StrCmpFold((*s0)[i], (*s1)[i], (*l2)[l2Scalar ? 0 : i]);
          else
            for (SizeT i = 0; i < nEl; ++i)
              (*res)[i] = StrCmp((*s0)[i], (*s1)[i], (*l2)[l2Scalar ? 0 : i]);
          return res;
        }
      }
    }
    assert(false);
  }

  string TagName(EnvT* e, const string& name) {
    string n = StrUpCase(name);
    SizeT len = n.size();
    //GD: bug (#1627) 
    if (n[0] == ' ' || n[0] == '\t' ) n[0] = '_';
    if (n[0] != '_' && n[0] != '!' && (n[0] < 'A' || n[0] > 'Z'))
      e->Throw("Illegal tag name: " + name + ".");
    for (SizeT i = 1; i < len; ++i) {
      if (n[i] == ' ')
        n[i] = '_';
      else
        if (n[i] != '_' && n[i] != '$' && //n[0] != '!' &&
        (n[i] < 'A' || n[i] > 'Z') &&
        (n[i] < '0' || n[i] > '9'))
        e->Throw("Illegal tag name: " + name + ".");
    }
    return n;
  }

  BaseGDL* create_struct(EnvT* e) {
    static int nameIx = e->KeywordIx("NAME");
    DString name = "$truct";
    if (e->KeywordPresent(nameIx)) {
      // Check if name exists, if not then treat as unnamed
      if (e->GetKW(nameIx) != NULL)
        e->AssureStringScalarKW(nameIx, name);
    }

    if (name != "$truct") // named struct
    {
      name = StrUpCase(name);

      SizeT nParam = e->NParam();

      if (nParam == 0) {
        DStructDesc* desc =
          e->Interpreter()->GetStruct(name, e->CallingNode());

        dimension dim(1);
        return new DStructGDL(desc, dim);
      }

      DStructDesc* nStructDesc;
      Guard<DStructDesc> nStructDescGuard;

      DStructDesc* oStructDesc =
        FindInStructList(structList, name);

      if (oStructDesc == NULL || oStructDesc->NTags() > 0) {
        // not defined at all yet (-> define now)
        // or completely defined  (-> define now and check equality)
        nStructDesc = new DStructDesc(name);

        // guard it
        nStructDescGuard.Reset(nStructDesc);
      } else {
        // NTags() == 0
        // not completely defined (only name in list)
        nStructDesc = oStructDesc;
      }

      // the instance variable
      //  dimension dim( 1);
      //  DStructGDL* instance = new DStructGDL( nStructDesc, dim);
      DStructGDL* instance = new DStructGDL(nStructDesc);
      Guard<DStructGDL> instance_guard(instance);

      for (SizeT p = 0; p < nParam; ++p) {
        BaseGDL* par = e->GetParDefined(p);
        if (par->Type() == GDL_STRUCT) {
          DStructGDL* parStruct = static_cast<DStructGDL*> (par);
          // add struct
          if (!parStruct->Scalar())
            e->Throw("Expression must be a scalar in this context: " +
            e->GetParString(p));

          DStructDesc* desc = parStruct->Desc();
          for (SizeT t = 0; t < desc->NTags(); ++t) {
            instance->NewTag(desc->TagName(t),
              parStruct->GetTag(t)->Dup());
          }
        } else {
          // add tag value pair
          DStringGDL* tagNames = e->GetParAs<DStringGDL>(p);
          SizeT nTags = tagNames->N_Elements();

          SizeT tagStart = p + 1;
          SizeT tagEnd = p + nTags;
          if (tagEnd >= nParam)
            e->Throw("Incorrect number of arguments.");

          do {
            ++p;
            BaseGDL* value = e->GetParDefined(p);

            // add
            instance->NewTag(TagName(e, (*tagNames)[ p - tagStart]), value->Dup());
          } while (p < tagEnd);
        }
      }

      if (oStructDesc != NULL) {
        if (oStructDesc != nStructDesc) {
          oStructDesc->AssureIdentical(nStructDesc);
          instance->DStructGDL::SetDesc(oStructDesc);
          //delete nStructDesc; // auto_ptr
        }
      } else {
        // release from guard (if not NULL)
        nStructDescGuard.release();
        // insert into struct list
        structList.push_back(nStructDesc);
      }

      instance_guard.release();
      return instance;
    } else { // unnamed struc

      // Handle case of single structure parameter
      SizeT nParam;
      nParam = e->NParam(1);
      BaseGDL* par = e->GetParDefined(0);
      //  DStructGDL* parStruct = dynamic_cast<DStructGDL*>( par);
      if (nParam != 1 || par->Type() != GDL_STRUCT)// == NULL)
        nParam = e->NParam(2);

      DStructDesc* nStructDesc = new DStructDesc("$truct");
      // instance takes care of nStructDesc since it is unnamed
      //  dimension dim( 1);
      //  DStructGDL* instance = new DStructGDL( nStructDesc, dim);
      DStructGDL* instance = new DStructGDL(nStructDesc);
      Guard<DStructGDL> instance_guard(instance);

      for (SizeT p = 0; p < nParam;) {
        BaseGDL* par = e->GetParDefined(p);
        //      DStructGDL* parStruct = dynamic_cast<DStructGDL*>( par);
        //      if( parStruct != NULL)
        if (par->Type() == GDL_STRUCT) {
          // add struct
          DStructGDL* parStruct = static_cast<DStructGDL*> (par);
          if (!parStruct->Scalar())
            e->Throw("Expression must be a scalar in this context: " +
            e->GetParString(p));

          DStructDesc* desc = parStruct->Desc();
          for (SizeT t = 0; t < desc->NTags(); ++t) {
            instance->NewTag(desc->TagName(t), parStruct->GetTag(t)->Dup());
          }
          ++p;
        } else {
          // add tag value pair
          DStringGDL* tagNames = e->GetParAs<DStringGDL>(p);
          SizeT nTags = tagNames->N_Elements();

          SizeT tagStart = p + 1;
          SizeT tagEnd = p + nTags;
          if (tagEnd >= nParam)
            e->Throw("Incorrect number of arguments.");

          for (++p; p <= tagEnd; ++p) {
            BaseGDL* value = e->GetParDefined(p);

            // add
            instance->NewTag(TagName(e, (*tagNames)[ p - tagStart]),  value->Dup());
          }
        }
      }

      instance_guard.release();
      return instance;
    }
  }

  BaseGDL* rotate(EnvT* e) {
    e->NParam(2);
    BaseGDL* p0 = e->GetParDefined(0);

    if (p0->Rank() == 0)
      e->Throw("Expression must be an array in this context: " + e->GetParString(0));

    if (p0->Rank() != 1 && p0->Rank() != 2)
      e->Throw("Only 1 or 2 dimensions allowed: " + e->GetParString(0));

    if (p0->Type() == GDL_STRUCT)
      e->Throw("STRUCT expression not allowed in this context: " +
      e->GetParString(0));

    DLong dir;
    e->AssureLongScalarPar(1, dir);

    return p0->Rotate(dir);
  }

  // SA: based on the code of rotate() (above)

  BaseGDL* reverse(EnvT* e) {
    e->NParam(1);
    BaseGDL* p0 = e->GetParDefined(0);
    if (p0->Rank() == 0) return p0->Dup();

    DLong dim = 1;
    if (e->GetPar(1) != NULL)
      e->AssureLongScalarPar(1, dim);
    if (p0->Rank() != 0 && (dim > p0->Rank() || dim < 1))
      e->Throw("Subscript_index must be positive and less than or equal to number of dimensions.");

    BaseGDL* ret;
    // IDL doc states that OVERWRITE is ignored for one- or two-dim. arrays
    // but it seems to behave differently
    // if (p0->Rank() > 2 && e->KeywordSet("OVERWRITE") && e->GlobalPar(0))
    static int overwriteIx = e->KeywordIx("OVERWRITE");
    if (e->KeywordSet(overwriteIx)) {
      p0->Reverse(dim - 1);
      bool stolen = e->StealLocalPar(0);
      //    if( !stolen)
      //    e->GetPar(0) = NULL;
      if (!stolen)
        e->SetPtrToReturnValue(&e->GetPar(0));
      return p0;
    } else
      ret = p0->DupReverse(dim - 1);
    return ret;
  }

  // PARSE_URL based on the IDL parse_url function behaviour and documentation

  BaseGDL* parse_url(EnvT* env) {
    // sanity check for number of parameters
    SizeT nParam = env->NParam();

    // 1-nd argument : the url string
    DString url;
    env->AssureScalarPar<DStringGDL>(0, url);

    // creating the output anonymous structure
    DStructDesc* urlstru_desc = new DStructDesc("$truct");
    SpDString aString;
    urlstru_desc->AddTag("SCHEME", &aString);
    urlstru_desc->AddTag("USERNAME", &aString);
    urlstru_desc->AddTag("PASSWORD", &aString);
    urlstru_desc->AddTag("HOST", &aString);
    urlstru_desc->AddTag("PORT", &aString);
    urlstru_desc->AddTag("PATH", &aString);
    urlstru_desc->AddTag("QUERY", &aString);
    DStructGDL* urlstru = new DStructGDL(urlstru_desc, dimension());
    Guard<DStructGDL> urlstru_guard(urlstru);

    char const *str = url.c_str();
    size_t length = url.length();
    char const*pStart, *pMid, *pEnd;

    // initialise PORT at 80
    urlstru->InitTag("PORT", DStringGDL("80"));

    //searching for the scheme and exciting if not found
    pStart = str;
    if (!(pEnd = std::strstr(str, "://"))) {
      urlstru_guard.release();
      return (urlstru);
    }
    urlstru->InitTag("SCHEME", DStringGDL(pStart < pEnd ? string(pStart, pEnd - pStart) : ""));

    // setting pStart after "://"
    pEnd += 3;
    pStart = pEnd;

    //searching for the username and password (':' & '@')
    if (std::strchr(pStart, '@')) {
      pEnd = std::strchr(pStart, '@');
      if (!(pMid = std::strchr(pStart, ':')))
        pMid = pEnd;
      if (pMid && pMid < pEnd)
        urlstru->InitTag("PASSWORD", DStringGDL(pMid + 1 < pEnd ? string(pMid + 1, pEnd - (pMid + 1)) : ""));
      urlstru->InitTag("USERNAME", DStringGDL(pStart < pMid ? string(pStart, pMid - pStart) : ""));
      pStart = pEnd + 1;
    }

    // setting pEnd at the first '/' found or at the end if not found
    if (std::strchr(pStart, '/')) {
      pEnd = std::strchr(pStart, '/');
    } else {
      pEnd = pStart + std::strlen(pStart);
    }

    // setting pMid at the first ':' found or at the end if not found
    // if found : InitTag "PORT" from pMid + 1 (after ':') to pEnd ('/' or END)
    if (std::strchr(pStart, ':')) {
      pMid = std::strchr(pStart, ':');
      urlstru->InitTag("PORT", DStringGDL(pMid + 1 < pEnd ? string(pMid + 1, pEnd - (pMid + 1)) : ""));
    } else {
      pMid = pEnd;
    }
    // InitTag "PORT" from pStart(after "://" or '@') to pMid (':' or '/' or END)
    urlstru->InitTag("HOST", DStringGDL(pStart < pMid ? string(pStart, pMid - pStart) : ""));
    pStart = pEnd + 1;
    // Searching for a query ('?')
    // if found : InitTag "QUERY" from pEnd + 1 (after '?') to the end
    if ((pEnd = strchr(pMid, '?'))) {
      urlstru->InitTag("QUERY", DStringGDL(std::strlen(pEnd + 1) > 0 ? string(pEnd + 1, std::strlen(pEnd + 1)) : ""));
    } else {
      pEnd = pMid + std::strlen(pMid);
    }
    // InitTag "PATH" from pStart (after '/') to the end
    urlstru->InitTag("PATH", DStringGDL(pStart < pEnd ? string(pStart, pEnd - pStart) : ""));
    urlstru_guard.release();
    return urlstru;
  }

  BaseGDL* locale_get(EnvT* e) {
#ifdef HAVE_LOCALE_H

    // make GDL inherit the calling process locale
    setlocale(LC_ALL, "");
    // note doen the inherited locale
    DStringGDL *locale = new DStringGDL(setlocale(LC_CTYPE, NULL));
    // return to the C locale
    setlocale(LC_ALL, "C");

    return locale;
#else
    e->Throw("OS does not provide locale information");
#endif
  }

  // SA: relies on the contents of the lib::command_line_args vector
  //     defined and filled with data (pointers) in gdl.cpp

  BaseGDL* command_line_args_fun(EnvT* e) {
    static int countIx = e->KeywordIx("COUNT");
    static int resetIx = e->KeywordIx("RESET");
    static int setIx = e->KeywordIx("SET");
    // resetting the command_line_args
    if (e->KeywordSet(resetIx)) command_line_args.clear();

    BaseGDL* setKW = e->GetKW(setIx);
    if (setKW != NULL) {
      if (setKW->Type() != GDL_STRING)
        e->Throw(" SET string values only allowed ");
      DString setp;
      for (SizeT i = 0; i < setKW->N_Elements(); i++) {
        setp = (*static_cast<DStringGDL*> (setKW))[i];
        command_line_args.push_back(setp);
      }
      //          printf(" SET: %s \n", (*static_cast<DStringGDL*>(setKW))[i] )
      //          command_line_args.push_back( ( (*static_cast<DStringGDL*>(setKW))[i] );

    }
    // setting the COUNT keyword value
    if (e->KeywordPresent(countIx)) {
      e->AssureGlobalKW(countIx);
      e->SetKW(countIx, new DLongGDL(command_line_args.size()));
    }

    // returning empty string or an array of arguments
    if (command_line_args.empty()) return new DStringGDL("");
    else {
      BaseGDL* ret = new DStringGDL(dimension(command_line_args.size()),BaseGDL::NOZERO);
      for (size_t i = 0; i < command_line_args.size(); i++)
        (*static_cast<DStringGDL*> (ret))[i] = command_line_args[i];
      return ret;
    }
  }

  // SA: relies in the uname() from libc (must be there if POSIX)

  BaseGDL* get_login_info(EnvT* e) {
    // getting the info
#ifdef _WIN32
#define MAX_WCHAR_BUF 256

    char login[MAX_WCHAR_BUF];
    char info[MAX_WCHAR_BUF];

    DWORD N_WCHAR = MAX_WCHAR_BUF;

    WCHAR w_buf[MAX_WCHAR_BUF];
    GetUserNameW(w_buf, &N_WCHAR);
    WideCharToMultiByte(CP_ACP, 0, w_buf, N_WCHAR, login, N_WCHAR, NULL, NULL);
    GetComputerNameW(w_buf, &N_WCHAR);
    WideCharToMultiByte(CP_ACP, 0, w_buf, N_WCHAR, info, N_WCHAR, NULL, NULL);
#else
    char* login = getlogin();
    if (login == NULL) e->Throw("Failed to get user name from the OS");
    struct utsname info;
    if (0 != uname(&info)) e->Throw("Failed to get machine name from the OS");
#endif
    // creating the output anonymous structure
    DStructDesc* stru_desc = new DStructDesc("$truct");
    SpDString aString;
    stru_desc->AddTag("MACHINE_NAME", &aString);
    stru_desc->AddTag("USER_NAME", &aString);
    DStructGDL* stru = new DStructGDL(stru_desc, dimension());

    // returning the info
    stru->InitTag("USER_NAME", DStringGDL(login));
#ifdef _WIN32
    stru->InitTag("MACHINE_NAME", DStringGDL(info));
#else
    stru->InitTag("MACHINE_NAME", DStringGDL(info.nodename));
#endif
    return stru;
  }

  // SA: base64 logic in base64.hpp, based on code by Bob Withers (consult base64.hpp)

  BaseGDL* idl_base64(EnvT* e) {
    BaseGDL* p0 = e->GetPar(0);
    if (p0 != NULL) {
      if (p0->Rank() == 0 && p0->Type() == GDL_STRING) {
        // decoding
        string* str = &((*static_cast<DStringGDL*> (p0))[0]);
        if (str->length() == 0) return new DByteGDL(0);
        if (str->length() % 4 != 0)
          e->Throw("Input string length must be a multiple of 4");
        unsigned int retlen = base64::decodeSize(*str);
        if (retlen == 0 || retlen > str->length()) e->Throw("No data in the input string");
        DByteGDL* ret = new DByteGDL(dimension(retlen),BaseGDL::NOZERO);
        if (!base64::decode(*str, (char*) &((*ret)[0]), ret->N_Elements())) {
          delete ret;
          e->Throw("Base64 decoder failed");
          return NULL;
        }
        return ret;
      }
      if (p0->Rank() >= 1 && p0->Type() == GDL_BYTE) {
        // encoding
        return new DStringGDL(
          base64::encode((char*) &(*static_cast<DByteGDL*> (p0))[0], p0->N_Elements())
          );
      }
    }
    e->Throw("Expecting string or byte array as a first parameter");
    return NULL; //pacify dumb compilers
  }

  BaseGDL* get_drive_list(EnvT* e) {
    if (e->KeywordPresent(0)) e->SetKW(0, new DLongGDL(0));
    return new DStringGDL("");
  }

  BaseGDL* scope_level(EnvT* e) {
    SizeT nParam = e->NParam();
    if (nParam > 0) e->Throw("Incorrect number of arguments.");
    EnvStackT& callStack = e->Interpreter()->CallStack();
    return new DLongGDL(callStack.size());
  }

  // based on void SimpleDumpStack(EnvT* e) used in "basic_pro.cpp"

  BaseGDL* scope_traceback(EnvT* e) {
    static int structureIx = e->KeywordIx("STRUCTURE");
    bool structureKW = e->KeywordSet(structureIx);

    static int systemIx = e->KeywordIx("SYSTEM");
    bool systemKW = e->KeywordSet(systemIx);
    if (systemKW) {
      Warning("keyword SYSTEM is not ready here, please contribute !");
    }

    int debug = 0;

    EnvStackT& callStack = e->Interpreter()->CallStack();
    long actIx = callStack.size();

    if (debug) cout << "actIx : " << actIx << endl;

    string tmp, filename;
    int lineNumber;

    if (!structureKW) {

      DStringGDL* res;
      res = new DStringGDL(dimension(actIx), BaseGDL::NOZERO);

      for (SizeT i = 0; i < actIx; ++i) {
        EnvStackT::pointer_type upEnv = callStack[i];
        tmp = upEnv->GetProName();
        filename = upEnv->GetFilename();
        if (filename != "") {
          lineNumber = upEnv->GetLineNumber();
          if (lineNumber != 0) {
            tmp = tmp + " <" + filename + "(" + i2s(lineNumber) + ")>";
          }
        }
        if (debug) cout << tmp << endl;
        (*res)[i] = tmp;
      }

      return res;
    }

    if (structureKW) {
      DStructGDL* res = new DStructGDL(
        FindInStructList(structList, "IDL_TRACEBACK"),
        dimension(actIx));

      unsigned tRoutine, tFilename, tLine, tLevel, tFunction;
      unsigned tMethod = 0, tRestored = 0, tSystem = 0;

      for (SizeT i = 0; i < actIx; ++i) {

        EnvStackT::pointer_type upEnv = callStack[i];
        tmp = upEnv->GetProName();
        filename = upEnv->GetFilename();
        if (filename.length() == 0) filename = " ";
        lineNumber = upEnv->GetLineNumber();

        tRoutine = res->Desc()->TagIndex("ROUTINE");
        tFilename = res->Desc()->TagIndex("FILENAME");
        tLine = res->Desc()->TagIndex("LINE");
        tLevel = res->Desc()->TagIndex("LEVEL");
        tFunction = res->Desc()->TagIndex("IS_FUNCTION");
        tMethod = res->Desc()->TagIndex("METHOD");
        tRestored = res->Desc()->TagIndex("RESTORED");
        tSystem = res->Desc()->TagIndex("SYSTEM");

        *(res->GetTag(tRoutine, i)) = DStringGDL(tmp);
        *(res->GetTag(tFilename, i)) = DStringGDL(filename);
        *(res->GetTag(tLine, i)) = DLongGDL(lineNumber);
        *(res->GetTag(tLevel, i)) = DLongGDL(i);

        // AC 2015/03/03 : HELP WELCOME
        // I don't know how to know if we use Pro or Func
        // we do have a long way in "dinterpreter.cpp" with
        // if( firstChar == "#")
        bool isFunc = false;
        if ( findDFunIx(tmp) != -1 ) isFunc = true; //just to test if func: OK
        *(res->GetTag(tFunction, i)) = (isFunc) ? DByteGDL(1) : DByteGDL(0);
        //all others 0 for the time being
        *(res->GetTag(tMethod, i)) = DByteGDL(0);
        *(res->GetTag(tRestored, i)) = DByteGDL(0);
        *(res->GetTag(tSystem, i)) = DByteGDL(0);
      }
      return res;
    }
    return NULL; //pacify, etc.
  }

  // note: changes here MUST be reflected in scope_varfetch_reference() as well
  // because DLibFun of this function is used for scope_varfetch_reference() the keyword
  // indices must match

  BaseGDL* scope_varfetch_value(EnvT* e) {
    SizeT nParam = e->NParam(1);

    EnvStackT& callStack = e->Interpreter()->CallStack();
    //     DLong curlevnum = callStack.size()-1;
    // 'e' is not on the stack
    DLong curlevnum = callStack.size();

    static int levelIx = e->KeywordIx("LEVEL");
    static int enterIx = e->KeywordIx("ENTER");
    bool acceptNew = e->KeywordSet(enterIx);
    static int refextraIx = e->KeywordIx("REF_EXTRA");
    bool doesRefExtra=e->KeywordSet(refextraIx);
    static int commonIx = e->KeywordIx("COMMON");
    bool common=e->KeywordSet(commonIx);
    
    DLongGDL* level = e->IfDefGetKWAs<DLongGDL>(levelIx);

    DLong desiredlevnum = 0;
    if (level != NULL) desiredlevnum = (*level)[0];
    if (desiredlevnum <= 0) desiredlevnum += curlevnum;
    if (desiredlevnum < 1) desiredlevnum = 1;
    else if (desiredlevnum > curlevnum) desiredlevnum = curlevnum;
    
    //a few checks:
    if ( common && (level != NULL) ) e->Throw("Conflicting keywords.");
    if ( common &&  acceptNew ) e->Throw("Conflicting keywords.");
    if ( common &&  doesRefExtra ) e->Throw("Conflicting keywords.");
    if ( acceptNew &&  doesRefExtra ) e->Throw("Conflicting keywords.");


    if (doesRefExtra) {
      DString varName="";
      e->AssureScalarPar<DStringGDL>(0, varName);
      StrUpCaseInplace(varName);
      //in this case it is not a varname passed, but a kwname. 
      //We need to find the associated varname at the point it was passed with the kwname
      // currentlevnum is this function scope_varfetch_value
      //previous is caller, probably contains _REF_EXTRA=xxx
      //GetRefExtraList(Kwname) should go back in stack to the point where kwname=varName was passed.  
      BaseGDL* var = ((EnvT*) (callStack[desiredlevnum - 1]))->GetRefExtraList(varName);
      if (var == NULL) e->Throw("Variable not found: " + varName);
      else return var->Dup();
    }
    
    if (common) {
      DString commonName = "";
      e->AssureStringScalarKW(commonIx, commonName);
      StrUpCaseInplace(commonName);
      CommonListT::iterator it;
      for (it = commonList.begin(); it != commonList.end(); ++it) {
        if ((*it)->Name() == commonName) {
          SizeT nComm = (*it)->NVar();
          BaseGDL* p0 = e->GetPar(0);
          if (p0->Type() == GDL_STRING) {
            DString s = "";
            e->AssureStringScalarPar(0, s);
            StrUpCaseInplace(s);
            for (auto i = 0; i < nComm; ++i) {
              if ((*it)->VarName(i) == s) {
                BaseGDL* ret = (*it)->Var(i)->Data();
                if (ret == NULL) e->Throw("Variable is undefined: <No name>."); //must THROW on undefined value
                return ret;
              }
            }
            e->Throw("Variable not found: " + s);
          } else { //number
            DLong ipar = 0;
            e->AssureLongScalarPar(0, ipar);
            if ((ipar >= 0) && (ipar < nComm)) {
              BaseGDL* ret = (*it)->Var(ipar)->Data();
              if (ret == NULL) e->Throw("Variable is undefined: <No name>."); //must THROW on undefined value
              return ret;
            }
            e->Throw("Attempt to extend common block: " + commonName);
          }
        }
      }
    }
    
    // not Common: normal name
    DString varName;
    e->AssureScalarPar<DStringGDL>(0, varName);
    varName = StrUpCase(varName);
    if (varName.find("!",0,1)==0) e->Throw("System Variables not allowed in this context: "+ varName);
    DSubUD* pro = static_cast<DSubUD*> (callStack[desiredlevnum - 1]->GetPro());
    SizeT nVar = pro->Size(); // # var in GDL for desired level
    int nKey = pro->NKey();
    int xI = pro->FindVar(varName);
    if (xI != -1) {
      //       BaseGDL*& par = ((EnvT*)(callStack[desiredlevnum-1]))->GetPar( xI);
      BaseGDL*& par = callStack[desiredlevnum - 1]->GetTheKW(xI);

      if (par == NULL) e->Throw("Variable is undefined: " + varName);

      return par->Dup();
    } else if (acceptNew) {
      SizeT u = pro->AddVar(varName);
      SizeT s = callStack[desiredlevnum - 1]->AddEnv();
      BaseGDL*& par = ((EnvT*) (callStack[desiredlevnum - 1]))->GetPar(s - nKey);
      return par->Dup();
    }
    e->Throw("Variable not found: " + varName);
    return new DLongGDL(0); // compiler shut-up
  }

  // this routine is special, only called as an l-function (from FCALL_LIB::LEval())
  // it MUST use an EnvT set up for scope_varfetch_value

  BaseGDL** scope_varfetch_reference(EnvT* e) {
    SizeT nParam = e->NParam();

    EnvStackT& callStack = e->Interpreter()->CallStack();
    //     DLong curlevnum = callStack.size()-1;
    // 'e' is not on the stack
    DLong curlevnum = callStack.size();

    static int levelIx = e->KeywordIx("LEVEL");
    static int enterIx = e->KeywordIx("ENTER");
    bool acceptNew = e->KeywordSet(enterIx);
    static int refextraIx = e->KeywordIx("REF_EXTRA");
    bool doesRefExtra = e->KeywordSet(refextraIx);
    static int commonIx = e->KeywordIx("COMMON");
    bool common = e->KeywordSet(commonIx);

    DLongGDL* level = e->IfDefGetKWAs<DLongGDL>(levelIx);

    DLong desiredlevnum = 0;
    if (level != NULL) desiredlevnum = (*level)[0];
    if (desiredlevnum <= 0) desiredlevnum += curlevnum;
    if (desiredlevnum < 1) desiredlevnum = 1;
    else if (desiredlevnum > curlevnum) desiredlevnum = curlevnum;

    //a few checks:
    if (common && (level != NULL)) e->Throw("Conflicting keywords.");
    if (common && acceptNew) e->Throw("Conflicting keywords.");
    if (common && doesRefExtra) e->Throw("Conflicting keywords.");
    if (acceptNew && doesRefExtra) e->Throw("Conflicting keywords.");


    if (doesRefExtra) {
      DString varName;
      e->AssureScalarPar<DStringGDL>(0, varName);
      StrUpCaseInplace(varName);
      //in this case it is not a varname passed, but a kwname. 
      //We need to find the associated varname at the point it was passed with the kwname
      // currentlevnum is this function scope_varfetch_value
      //previous is caller, probably contains _REF_EXTRA=xxx
      //GetRefExtraList(Kwname) should go back in stack to the point where kwname=varName was passed.  
      BaseGDL** var = ((EnvT*) (callStack[desiredlevnum - 1]))->GetRefExtraListPtr(varName);
      if (var == NULL) e->Throw("Variable not found: " + varName);
      else return var;
    }

    if (common) {
      DString commonName = "";
      e->AssureStringScalarKW(commonIx, commonName);
      StrUpCaseInplace(commonName);
      CommonListT::iterator it;
      for (it = commonList.begin(); it != commonList.end(); ++it) {
        if ((*it)->Name() == commonName) {
          SizeT nComm = (*it)->NVar();
          BaseGDL* p0 = e->GetPar(0);
          if (p0->Type() == GDL_STRING) {
            DString s="";
            e->AssureStringScalarPar(0,s);
            StrUpCaseInplace(s);
            for (auto i = 0; i < nComm; ++i) {
              if ((*it)->VarName(i) == s) {
                BaseGDL* ret=(*it)->Var(i)->Data();
                // if (ret == NULL) e->Throw("Variable is undefined: <No name>."); //does NOT THROW
                return &((*it)->Var(i)->Data());
              }
            }
            e->Throw("Variable not found: " + s);
          } else { //number
            DLong ipar = 0;
            e->AssureLongScalarPar(0, ipar);
            if ((ipar >= 0) && (ipar < nComm)) {
              BaseGDL* ret=(*it)->Var(ipar)->Data();
              // if (ret == NULL) e->Throw("Variable is undefined: <No name>."); //does not THROW
              return &((*it)->Var(ipar)->Data());
            }
            e->Throw("Attempt to extend common block: " + commonName);
          }
        }
      }
    }

    // not Common: normal name
    DString varName;
    e->AssureScalarPar<DStringGDL>(0, varName);
    varName = StrUpCase(varName);
    if (varName.find("!", 0, 1) == 0) e->Throw("System Variables not allowed in this context: " + varName);
    DSubUD* pro = static_cast<DSubUD*> (callStack[desiredlevnum - 1]->GetPro());
    SizeT nVar = pro->Size(); // # var in GDL for desired level
    int nKey = pro->NKey();
    int xI = pro->FindVar(varName);
    if (xI != -1) {
      //       BaseGDL*& par = ((EnvT*)(callStack[desiredlevnum-1]))->GetPar( xI);
      BaseGDL*& par = callStack[desiredlevnum - 1]->GetTheKW(xI);

      //       if( par == NULL)
      //    e->Throw( "Variable is undefined: " + varName);

      return &par;
    } else if (acceptNew) {
      SizeT u = pro->AddVar(varName);
      SizeT s = callStack[desiredlevnum - 1]->AddEnv();
      BaseGDL*& par = ((EnvT*) (callStack[desiredlevnum - 1]))->GetPar(s - nKey);
      return &par;
    }
    e->Throw("LVariable not found: " + varName);
    return NULL; // compiler shut-up
  }
  
  BaseGDL* scope_varname_fun(EnvT* e) {

    SizeT nParam = e->NParam();

    EnvStackT& callStack = e->Interpreter()->CallStack();

    DLong currentLvl = callStack.size();
    DLong level = currentLvl; // default to current level

    DStringGDL* retVal = nullptr;
    SizeT count(0);

    static int commonIx = e->KeywordIx("COMMON");
    static int countIx = e->KeywordIx("COUNT");
    static int levelIx = e->KeywordIx("LEVEL");

    if (e->KeywordSet(commonIx)) {
      if (e->KeywordSet(levelIx)) e->Throw("Conflicting keywords.");
      DString commonName = "";
      e->AssureStringScalarKW(commonIx, commonName);
      StrUpCaseInplace(commonName);
      CommonListT::iterator it;
      bool absent=true;
      for (it = commonList.begin(); it != commonList.end(); ++it) {
        if ((*it)->Name() == commonName ) {
          absent=false;
          bool passed_list = true;
          SizeT nComm = (*it)->NVar();
          if (nParam < 1) {
            nParam = nComm;
            passed_list = false;
          }
          count = nParam;
          retVal = new DStringGDL(dimension(count), BaseGDL::NOZERO);
          for (auto i=0; i < count; ++i) {
            DLong ipar = i;
            if (passed_list) e->AssureLongScalarPar(i, ipar);
            if ((ipar >= 0) && (ipar < nComm)) {
              (*retVal)[i] = (*it)->VarName(ipar);
            } else ( *retVal)[i] = "";
          }
        }
      }
      if (absent) e->Throw("Common block does not exist: " + commonName);
    } else {

      DLongGDL* kwLvl = e->IfDefGetKWAs<DLongGDL>(levelIx);
      if (kwLvl) {
        DLong tmp = (*kwLvl)[0];
        if (tmp > 0) level = tmp;
        else level += tmp;
        level = std::max(std::min(level, currentLvl), 1);
      }



      if (nParam == 0) { // Just list and return all defined parameters at the requested level.
        EnvT* requestedScope = (EnvT*) callStack[level - 1];
        DSubUD* scope_pro = static_cast<DSubUD*> (requestedScope->GetPro());
        SizeT scope_nVar = scope_pro->Size();
        SizeT scope_nComm = scope_pro->CommonsSize();
        count = scope_nVar + scope_nComm;
        if (!count) {
          retVal = new DStringGDL("");
        } else { // N.B. Order doesn't matter since the result is lexically sorted.
          vector<string> names(count);
          for (SizeT i(0); i < scope_nVar; ++i) {
            names[ i ] = scope_pro->GetVarName(i);
            if (names[ i ].empty()) names[ i ] = "*";
          }
          if (scope_nComm) {
            DStringGDL* list = static_cast<DStringGDL*> (scope_pro->GetCommonVarNameList());
            for (SizeT i(0); i < list->N_Elements(); ++i) {
              names[ scope_nVar + i ] = (*list)[i];
            }
          }
          std::sort(names.begin(), names.end());
          retVal = new DStringGDL(dimension(count), BaseGDL::NOZERO);
          for (SizeT i(0); i < count; ++i) {
            (*retVal)[i] = names[i];
          }
        }
      } else {
        EnvT* requestedScope = (EnvT*) callStack[level - 1];
        DSubUD* scope_pro = static_cast<DSubUD*> (requestedScope->GetPro());
        SizeT scope_nVar = scope_pro->Size();
        SizeT scope_nComm = scope_pro->CommonsSize();
        count = nParam;
        retVal = new DStringGDL(dimension(nParam), BaseGDL::NOZERO);
        //retrieve each variable at current level, fetch name at desired level
        for (SizeT i(0); i < nParam; ++i) {
          (*retVal)[i] = ""; // not found
          BaseGDL*& par = e->GetPar(i);
          std::string tmp_name;
          bool undefineOnExit = false;
          //DANGEROUS trick to get parameter name, not <undefined> : avoid to have par=0x0 = NULL
          if (par == NULL) {
            e->SetPar(i, NullGDL::GetSingleInstance()); //make it something not meaningful
            par = e->GetPar(i);
            undefineOnExit = true;
          }
          if (scope_pro->GetCommonVarName(par, tmp_name)) { // Variable found in common-block, so use that name first.
            (*retVal)[i] = tmp_name;

            if (undefineOnExit) {
              par = NULL; //PROBABLY WILL CREATE PROBLEM SOMEWHERE ELSE
            };
            continue;
          }
          // not defined in common, can only be local.
          if (level == currentLvl) { // For current level we need to resolve using e, but return empty string if not a named variable (ex: expression)
            tmp_name = e->GetParString(i);
            if (tmp_name.find('>') == std::string::npos) (*retVal)[i] = tmp_name;
            if (undefineOnExit) {
              par = NULL; //PROBABLY WILL CREATE PROBLEM SOMEWHERE ELSE
            };
          } else {
            tmp_name = requestedScope->GetString(par);
            if (tmp_name.find('>') == std::string::npos) (*retVal)[i] = tmp_name;
          }
        }
      }

    }

    // set the COUNT keyword
    if (e->KeywordPresent(countIx)) {
      e->AssureGlobalKW(countIx);
      e->SetKW(countIx, new DLongGDL(count));
    }

    return retVal;

  }

} // namespace

