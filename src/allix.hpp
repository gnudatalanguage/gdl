/***************************************************************************
                          allix.hpp  -  indexer
                             -------------------
    begin                : July 22 2002
    copyright            : (C) 2011 by Marc Schellens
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

#ifndef ALLIX_HPP_
#define ALLIX_HPP_

#include <algorithm>
#include <new>
#include <type_traits>

#include "typedefs.hpp"

// Regular (strided) description of an index:
// element i (0 <= i < n[0]*...*n[rank-1]), written i = i0 + n[0]*(i1 + n[1]*(i2 + ...)),
// is at  start + i0*step[0] + i1*step[1] + ...
struct AllIxStridedT
{
  SizeT start;
  SizeT rank;
  SizeT n[MAXRANK];
  SizeT step[MAXRANK];
};

class AllIxBaseT
{
public:
  virtual ~AllIxBaseT() {} // code in arrayindex.cpp

  virtual AllIxBaseT* Clone() = 0;

  virtual SizeT operator[]( SizeT i) const = 0;
  virtual SizeT size() const = 0;
  // 	virtual SizeT max() const = 0;
  
  virtual SizeT InitSeqAccess() = 0;
  virtual SizeT SeqAccess() =0;

  // true if the index is regular (see AllIxStridedT). Default: not regular (indexed).
  virtual bool GetStrided( AllIxStridedT& s) const { return false;}
};
class AllIxT: public AllIxBaseT
{
protected:
  SizeT ix;

public:
  AllIxT() {}  	

  AllIxT( SizeT i): ix( i)
  {
  }
	
  ~AllIxT() {}

  AllIxT* Clone()
  {
    return new AllIxT( ix);
  }

  SizeT operator[]( SizeT i) const
  {
    assert( i == 0);
    return ix;
  }

  SizeT size() const { return 1;}

  SizeT InitSeqAccess() { return ix;}
  SizeT SeqAccess() { assert(false); return 0;}

  bool GetStrided( AllIxStridedT& s) const
  { s.start = ix; s.rank = 1; s.n[0] = 1; s.step[0] = 1; return true;}

//   SizeT max() const { return ix;}

  void Set( SizeT i) { ix = i;}
};
// class AllIxMultiT: public AllIxBaseT
// {
// private:
//   SizeT* ixArr;
//   SizeT  sz;
// 
// public:
//   AllIxMultiT( SizeT s): sz( s)
//   {
//     assert( s > 0);
//     ixArr = new SizeT[ s];
//   }
//   ~AllIxMultiT() { delete[] ixArr;}
// 
//   AllIxMultiT* Clone()
//   {
//     AllIxMultiT* clone = new AllIxMultiT( sz);
//     for( SizeT i=0; i<sz; ++i)
//       clone[ i] = ixArr[ i];
//     return clone;
//   }
// 
//   SizeT operator[]( SizeT i) const
//   {
//     assert( i < sz);
//     return ixArr[ i];
//   }
// 
//   SizeT size() const { return sz;}
//   SizeT max() const
//   {
//     SizeT m = ixArr[0];
//     for( SizeT i=1; i<sz; ++i)
//       if( ixArr[ i] > m)
// 	m = ixArr[ i] ;
//     return m;
//   }
// 
//   SizeT GetIx( SizeT i) const
//   {
//     assert( i < sz);
//     return ixArr[ i];
//   }
//   void SetIx( SizeT i, SizeT value)
//   {
//     assert( i < sz);
//     ixArr[ i] = value;
//   }
//   void SetIxTo0( SizeT i)
//   {
//     assert( i < sz);
//     ixArr[ i] = 0;
//   }
//   void AddToIx( SizeT i, SizeT value)
//   {
//     assert( i < sz);
//     ixArr[ i] += value;
//   }
// };

class AllIxRange0T: public AllIxBaseT
{
private:
  SizeT  sz;
  SizeT seqIx;

public:
  AllIxRange0T( SizeT sz_): sz( sz_)
  {
  }
  ~AllIxRange0T() {}
	
  AllIxRange0T* Clone()
  {
    AllIxRange0T* clone = new AllIxRange0T( sz);
    return clone;
  }
	
  SizeT operator[]( SizeT i) const
  {
    assert( i < sz);
    return i;
  }
  
  SizeT InitSeqAccess() { seqIx = 0; return 0;}
  SizeT SeqAccess() { assert( (seqIx+1) < sz); return ++seqIx;}

  bool GetStrided( AllIxStridedT& s) const
  { s.start = 0; s.rank = 1; s.n[0] = sz; s.step[0] = 1; return true;}

  SizeT size() const { return sz;}
  SizeT max() const
  {
    return sz - 1;
  }
};
class AllIxRangeT: public AllIxBaseT
{
private:
  SizeT  sz;
  SizeT  st;
  SizeT seqIx;
		
public:
  AllIxRangeT( SizeT sz_, SizeT st_): sz( sz_), st( st_)
  {
  }
  ~AllIxRangeT() {}
	
  AllIxRangeT* Clone()
  {
    AllIxRangeT* clone = new AllIxRangeT( sz, st);
    return clone;
  }
	
  SizeT operator[]( SizeT i) const
  {
    assert( i < sz);
    return i + st;
  }
  SizeT InitSeqAccess() { seqIx = st; return st;}
  SizeT SeqAccess() { assert( (seqIx-st+1) < sz); return ++seqIx;}

  bool GetStrided( AllIxStridedT& s) const
  { s.start = st; s.rank = 1; s.n[0] = sz; s.step[0] = 1; return true;}

  SizeT size() const { return sz;}
  SizeT max() const
  {
    return sz - 1 + st;
  }
};
class AllIxRangeStrideT: public AllIxBaseT
{
private:
  SizeT  sz;
  SizeT  st;
  SizeT  stride;
  SizeT seqIx;
		
public:
  AllIxRangeStrideT( SizeT sz_, SizeT st_, SizeT stride_): sz( sz_), st( st_), stride( stride_)
  {
  }
  ~AllIxRangeStrideT() {}
	
  AllIxRangeStrideT* Clone()
  {
    AllIxRangeStrideT* clone = new AllIxRangeStrideT( sz, st, stride);
    return clone;
  }
	
  SizeT operator[]( SizeT i) const
  {
    assert( i < sz);
    return i * stride + st;
  }
  SizeT InitSeqAccess() { seqIx = st; return st;}
  SizeT SeqAccess() { assert( ((seqIx+stride-st)/stride) < sz); seqIx += stride; return seqIx;}

  bool GetStrided( AllIxStridedT& s) const
  { s.start = st; s.rank = 1; s.n[0] = sz; s.step[0] = stride; return true;}

  SizeT size() const { return sz;}
  SizeT max() const
  {
    return (sz - 1) * stride + st;
  }
};
class AllIxRange0StrideT: public AllIxBaseT
{
private:
  SizeT  sz;
  SizeT  stride;
  SizeT seqIx;
		
public:
  AllIxRange0StrideT( SizeT sz_, SizeT stride_): sz( sz_), stride( stride_)
  {
  }
  ~AllIxRange0StrideT() {}
	
  AllIxRange0StrideT* Clone()
  {
    AllIxRange0StrideT* clone = new AllIxRange0StrideT( sz, stride);
    return clone;
  }
	
  SizeT operator[]( SizeT i) const
  {
    assert( i < sz);
    return i * stride;
  }
  SizeT InitSeqAccess() { seqIx = 0; return 0;}
  SizeT SeqAccess() { assert( ((seqIx+stride)/stride) < sz); seqIx += stride; return seqIx;}

  bool GetStrided( AllIxStridedT& s) const
  { s.start = 0; s.rank = 1; s.n[0] = sz; s.step[0] = stride; return true;}

  SizeT size() const { return sz;}
  SizeT max() const
  {
    return (sz - 1) * stride;
  }
};
class BaseGDL;
class AllIxIndicesT: public AllIxBaseT
{
protected:
  BaseGDL* ref;
  SizeT         upper;
  SizeT         seqIx;
#ifndef NDEBUG
  bool upperSet;
#endif  

public:
  AllIxIndicesT( BaseGDL* r): ref( r), upper( 0)
  {
#ifndef NDEBUG
  upperSet = false;
#endif  
  }
  ~AllIxIndicesT() {}

  AllIxIndicesT* Clone()
  {
    AllIxIndicesT* clone = new AllIxIndicesT( ref);
    return clone;
  }
  virtual AllIxIndicesT* CloneAt( char* buf)
  {
    AllIxIndicesT* clone = new (buf) AllIxIndicesT( ref);
    return clone;
  }

  SizeT operator[]( SizeT i) const; // code in arrayindex.cpp

  SizeT InitSeqAccess();
  SizeT SeqAccess(); // code in arrayindex.cpp
  
  SizeT size() const;
  void SetUpper( SizeT u)
  {
  upper = u;
#ifndef NDEBUG
  upperSet = true;
#endif  
  }
};
class AllIxIndicesStrictT: public AllIxIndicesT
{
public:
  AllIxIndicesStrictT( BaseGDL* r): AllIxIndicesT( r)
  {
  }
	 
  AllIxIndicesStrictT* Clone()
  {
    AllIxIndicesStrictT* clone = new AllIxIndicesStrictT( ref);
    return clone;
  }
  AllIxIndicesStrictT* CloneAt( char* buf)
  {
    AllIxIndicesStrictT* clone = new (buf) AllIxIndicesStrictT( ref);
    return clone;
  }

  SizeT operator[]( SizeT i) const; // code in arrayindex.cpp
  SizeT InitSeqAccess();
  SizeT SeqAccess(); // code in arrayindex.cpp
};



class AllIxAllIndexedT: public AllIxBaseT
{
private:
  const AllIxIndicesT* ix[MAXRANK]{};
  const SizeT* varStride;
  SizeT acRank;
  SizeT nIx;
  SizeT seqIx = 0;

  SizeT offsetAt(SizeT i) const;

public:
  AllIxAllIndexedT(ArrayIndexVectorT* ixList, SizeT acRank_, SizeT nIx_, const SizeT* varStride_)
    : varStride(varStride_)
    // Even a scalar uses the first subscript to produce each result element.
    , acRank(std::max<SizeT>(1, acRank_))
    , nIx(nIx_)
  {
    for (SizeT l = 0; l < acRank; ++l)
    {
      ix[l] = (*ixList)[l]->GetAllIx();
      assert(ix[l] != nullptr);
    }
  }

  AllIxAllIndexedT* Clone() override { return new AllIxAllIndexedT(*this); }

  SizeT operator[](SizeT i) const override;
  SizeT InitSeqAccess() override;
  SizeT SeqAccess() override;
  SizeT size() const override { return nIx; }
};


class AllIxNewMultiT: public AllIxBaseT
{
private:
  const AllIxIndicesT* ix[MAXRANK]{}; // index of array subscripts, nullptr for others
  SizeT ixListStride[MAXRANK]{};
  const SizeT* varStride;
  SizeT* nIterLimit;
  SizeT* stride;
  SizeT acRank;
  SizeT nIx;
  SizeT seqIx = 0;
  SizeT add;
  SizeT ix2 = 0;
  SizeT seqIter = 0;
  SizeT seqIter0 = 0;

public:
  AllIxNewMultiT( ArrayIndexVectorT* ixList, SizeT acRank_, SizeT nIx_, const SizeT* varStride_, SizeT* nIterLimit_, SizeT* stride_)
    : varStride( varStride_)
    , nIterLimit( nIterLimit_)
    , stride( stride_)
    , acRank( acRank_)
    , nIx( nIx_)
    , add(0)
  {
	assert( varStride[0] == 1);
	for( SizeT i=0; i<acRank;++i)
		{
		ix[i] = (*ixList)[i]->GetAllIx();
		if( ix[i] == nullptr)
			{
				ixListStride[i] = (*ixList)[i]->GetStride() * varStride[i];
				assert( ixListStride[i] >= 1);
				add += (*ixList)[i]->GetS() * varStride[i];
			}
		}
  }
  ~AllIxNewMultiT() {}

  AllIxNewMultiT* Clone()
  {
    AllIxNewMultiT* clone = new AllIxNewMultiT( *this);
    return clone;
  }

  SizeT operator[]( SizeT i) const;
  SizeT InitSeqAccess();
  SizeT SeqAccess(); 
	
  SizeT size() const { return nIx;}	
};



// acRank == 2
class AllIxNewMulti2DT: public AllIxBaseT
{
private:
  const AllIxIndicesT* ix[2]; // index of array subscripts, nullptr for others
  SizeT ixListStride[2]{};
  const SizeT* varStride;
  SizeT* nIterLimit;
  SizeT* stride;
  SizeT nIx;
  SizeT seqIx = 0;
//   SizeT s[MAXRANK];
  SizeT add;
  SizeT ix2 = 0;
  SizeT seqIter = 0;
  SizeT seqIter0 = 0;


public:
  AllIxNewMulti2DT( ArrayIndexVectorT* ixList, SizeT nIx_, const SizeT* varStride_, SizeT* nIterLimit_, SizeT* stride_)
    : varStride( varStride_)
    , nIterLimit( nIterLimit_)
    , stride( stride_)
    , nIx( nIx_)
    , add(0)
  {
	ix[0] = (*ixList)[0]->GetAllIx();
	ix[1] = (*ixList)[1]->GetAllIx();
	if( ix[0] == nullptr)
	{
		assert( varStride[0] == 1);
		ixListStride[0] = (*ixList)[0]->GetStride();
		assert( ixListStride[0] >= 1);
		add += (*ixList)[0]->GetS();
	}
	if( ix[1] == nullptr)
		{
			ixListStride[1] = (*ixList)[1]->GetStride() * varStride[1];
			assert( ixListStride[1] >= 1);
			add += (*ixList)[1]->GetS() * varStride[1];
		}
  }
  ~AllIxNewMulti2DT() {}

  AllIxNewMulti2DT* Clone()
  {
    AllIxNewMulti2DT* clone = new AllIxNewMulti2DT( *this);
    return clone;
  }

  SizeT operator[]( SizeT i) const;
  SizeT InitSeqAccess();
  SizeT SeqAccess(); 
	
  SizeT size() const { return nIx;}	
};




class AllIxNewMultiNoneIndexedT: public AllIxBaseT
{
private:
  ArrayIndexVectorT* ixList;
  SizeT ixListStride[MAXRANK];
  const SizeT* varStride;
  SizeT* nIterLimit;
  SizeT* stride;
  SizeT acRank;
  SizeT nIx;
  SizeT seqIx;
  SizeT add;
//  SizeT seqIter; see cpp file: used in previous, slower, version.
  SizeT correctionIncrease;
  SizeT nextCorrection;
  SizeT sequence[MAXRANK];
  SizeT xx[MAXRANK];
  int   factor[MAXRANK];

//   SizeT seqIxDebug;

public:
  AllIxNewMultiNoneIndexedT( ArrayIndexVectorT* ixList_, SizeT acRank_, SizeT nIx_, const SizeT* varStride_, SizeT* nIterLimit_, SizeT* stride_)
    : ixList( ixList_)
    , varStride( varStride_)
    , nIterLimit( nIterLimit_)
    , stride( stride_)
    , acRank( acRank_)
    , nIx( nIx_)
  {
	assert( varStride[0] == 1);
    add = 0;
	for( SizeT i=0; i<acRank;++i)
		{
		ixListStride[i] = (*ixList)[i]->GetStride() * varStride[i];
		assert( ixListStride[i] >= 1);
		add += (*ixList)[i]->GetS() * varStride[i];
		}
  }
  ~AllIxNewMultiNoneIndexedT() {}

  AllIxNewMultiNoneIndexedT* Clone()
  {
    AllIxNewMultiNoneIndexedT* clone = new AllIxNewMultiNoneIndexedT( *this);
    return clone;
  }

  SizeT operator[]( SizeT i) const;
  SizeT InitSeqAccess();
  SizeT SeqAccess();
	
  bool GetStrided( AllIxStridedT& s) const
  {
    s.start = add; s.rank = acRank;
    for( SizeT l=0; l<acRank; ++l) { s.n[l] = nIterLimit[l]; s.step[l] = ixListStride[l];}
    return true;
  }

  SizeT size() const { return nIx;}	
};
		

// acRank == 2
class AllIxNewMultiNoneIndexed2DT: public AllIxBaseT
{
private:
  ArrayIndexVectorT* ixList;
  SizeT ixListStride[2];
  const SizeT* varStride;
  SizeT* nIterLimit;
  SizeT* stride;
  SizeT nIx;
  SizeT seqIx;
  SizeT add;
  SizeT nextCorrection;
  SizeT correctionIncrease;
  
public:
  AllIxNewMultiNoneIndexed2DT( ArrayIndexVectorT* ixList_, SizeT nIx_, const SizeT* varStride_, SizeT* nIterLimit_, SizeT* stride_)
    : ixList( ixList_)
    , varStride( varStride_)
    , nIterLimit( nIterLimit_)
    , stride( stride_)
    , nIx( nIx_)
  {
		assert( varStride[0] == 1);
		ixListStride[0] = (*ixList)[0]->GetStride();
		ixListStride[1] = (*ixList)[1]->GetStride() * varStride[1];
		add = (*ixList)[0]->GetS() + (*ixList)[1]->GetS() * varStride[1];
  }
  ~AllIxNewMultiNoneIndexed2DT() {}

  AllIxNewMultiNoneIndexed2DT* Clone()
  {
    AllIxNewMultiNoneIndexed2DT* clone = new AllIxNewMultiNoneIndexed2DT( *this);
    return clone;
  }

  SizeT operator[]( SizeT i) const;
  SizeT InitSeqAccess();
  SizeT SeqAccess();
	
  bool GetStrided( AllIxStridedT& s) const
  {
    s.start = add; s.rank = 2;
    s.n[0] = nIterLimit[0]; s.step[0] = ixListStride[0];
    s.n[1] = nIterLimit[1]; s.step[1] = ixListStride[1];
    return true;
  }

  SizeT size() const { return nIx;}	
};
		

		
class AllIxNewMultiOneVariableIndexNoIndexT: public AllIxBaseT
{
private:
  ArrayIndexVectorT* ixList;
  SizeT ixListStride;
  const SizeT* varStride;
  SizeT* nIterLimit;
  SizeT* stride;
  SizeT acRank;
  SizeT nIx;
  SizeT seqIx;
  SizeT add;
  RankT variableIndex;
	
public:
  AllIxNewMultiOneVariableIndexNoIndexT( RankT gt1Rank, SizeT add_,
								  ArrayIndexVectorT* ixList_, SizeT acRank_, SizeT nIx_, const SizeT* varStride_, SizeT* nIterLimit_, SizeT* stride_)
	: ixList( ixList_)
    , varStride( varStride_)
    , nIterLimit( nIterLimit_)
    , stride( stride_)
    , acRank( acRank_)
    , nIx( nIx_)
	, add( add_)
	, variableIndex( gt1Rank)
	{
	assert( varStride[0] == 1);
	ixListStride = (*ixList)[variableIndex]->GetStride() * varStride[variableIndex];
	assert( ixListStride >= 1);
	}
  ~AllIxNewMultiOneVariableIndexNoIndexT() {}

  AllIxNewMultiOneVariableIndexNoIndexT* Clone()
  {
    AllIxNewMultiOneVariableIndexNoIndexT* clone = new AllIxNewMultiOneVariableIndexNoIndexT( *this);
    return clone;
  }

  SizeT operator[]( SizeT i) const;
  SizeT InitSeqAccess();
  SizeT SeqAccess();
	
  bool GetStrided( AllIxStridedT& s) const
  { s.start = add; s.rank = 1; s.n[0] = nIx; s.step[0] = ixListStride; return true;}

  SizeT size() const { return nIx;}	
};



class AllIxNewMultiOneVariableIndexIndexedT: public AllIxBaseT
{
private:
  SizeT ixListStride;
  const SizeT* varStride;
  SizeT* nIterLimit;
  SizeT* stride;
  SizeT acRank;
  SizeT nIx;
  SizeT seqIx = 0;
  SizeT add;
  RankT variableIndex;
  const AllIxIndicesT* ix; // index of the (array) subscript at variableIndex
		  
public:
  AllIxNewMultiOneVariableIndexIndexedT( RankT gt1Rank, SizeT add_, ArrayIndexVectorT* ixList,
					 SizeT acRank_, SizeT nIx_, const SizeT* varStride_, 
					 SizeT* nIterLimit_, SizeT* stride_)
    : varStride( varStride_)
    , nIterLimit( nIterLimit_)
    , stride( stride_)
    , acRank( acRank_)
    , nIx( nIx_)
    , add( add_)
    , variableIndex( gt1Rank)
    {
	    ix = (*ixList)[variableIndex]->GetAllIx();
	    assert( ix != nullptr);
	    ixListStride = varStride[variableIndex];
	    if( ixListStride < 1) // debug
	      assert( ixListStride >= 1);
    }
  ~AllIxNewMultiOneVariableIndexIndexedT() {}

  AllIxNewMultiOneVariableIndexIndexedT* Clone()
  {
    AllIxNewMultiOneVariableIndexIndexedT* clone = new AllIxNewMultiOneVariableIndexIndexedT( *this);
    return clone;
  }

  SizeT operator[]( SizeT i) const;
  SizeT InitSeqAccess();
  SizeT SeqAccess();
	
  SizeT size() const { return nIx;}	
};



using AllIxIndicesStorage = std::aligned_union_t<0, AllIxIndicesT, AllIxIndicesStrictT>;

using AllIxStorage = std::aligned_union_t<0,
  AllIxT, AllIxRangeT, AllIxRange0T, AllIxRangeStrideT, AllIxRange0StrideT,
  AllIxAllIndexedT, AllIxNewMultiT, AllIxNewMulti2DT,
  AllIxNewMultiNoneIndexedT, AllIxNewMultiNoneIndexed2DT,
  AllIxNewMultiOneVariableIndexIndexedT, AllIxNewMultiOneVariableIndexNoIndexT>;

#endif
