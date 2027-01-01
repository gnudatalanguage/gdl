/***************************************************************************
                          dstructdesc.hpp  -  GDL struct descriptor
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

#ifndef DSTRUCTDESC_HPP_
#define DSTRUCTDESC_HPP_

#include "includefirst.hpp" // USE_EIGEN3

#include <vector>
#include <string>
#include <functional>

#include "basegdl.hpp"
#include "dpro.hpp"
#include "typedefs.hpp"
#include "overload.hpp"
#include <unordered_map>
typedef std::unordered_map<std::string,int> LibMapT;
extern LibMapT funMap; //note: funMap references ALL functions names, including OBJECT::Functions. 
//But associated INDEX returned is in the case of a OBJECT the index in its objectFunList.
//There may be advantages of having all FUNctions, object's as well, in funList but this needs a creful and large rewrite.
extern LibMapT proMap; //note: same as above.
class DStructBase
{
private:
  std::vector<SizeT>    tagOffset; // data offset of tags

protected:
  std::vector<BaseGDL*> tags; // Data_<Sp> for data, 'Sp' for structList elements
  void Add( BaseGDL* t)
  {
  tags.push_back(t); // grabs
  // attention: there is a subtle difference for NBytes()
  // for SpDString (considers sizeof( DString)), used here 
  // and DStringGDL (considers actual string sizes)
  SizeT nBytes = tags.back()->NBytes();

//  2-May-2019 GVJ
//  Align data in structures according to data lengthin accord with IDL).
/********************
#ifdef USE_EIGEN
 (This forced all data to be aligned on 16-bytes.  There was no perceptible perfomance gain,
 nor was any penalty found for simply using 2-byte alignment.

  const int alignmentInBytes = 2; // there was no performance difference.

  assert( sizeof( char*) <= 16); 
  const int alignmentInBytes = 16; // set to multiple of 16 >= sizeof( char*)
#else
  const int alignmentInBytes = sizeof( char*);
#endif
******************/

  const int alignmentInBytes = sizeof( char*);

// The old way:
/******
  SizeT exceed = nBytes % alignmentInBytes;
  if( exceed > 0)
	nBytes += alignmentInBytes - exceed;
*****/
// replacement:
  SizeT Align = (nBytes < alignmentInBytes)? nBytes: alignmentInBytes;
  SizeT initOffset = tagOffset.back();
  SizeT Oddbytes = initOffset % Align;
  if(Oddbytes > 0) { 
	  tagOffset.pop_back();
	  tagOffset.push_back( initOffset + (Align-Oddbytes));
  }

  // valid tagOffset (used by NBytes())
  tagOffset.push_back( tagOffset.back() + nBytes);
  }

public:
  DStructBase(): tagOffset( 1, 0)
  {}
  
  DStructBase( const DStructBase* d_): tags( d_->NTags())
  {
    SizeT nTags = d_->NTags();
    for( SizeT t=0; t<nTags; ++t)
	{
	  tags[ t]    = d_->tags[ t]->GetTag();
	}
    tagOffset = d_->tagOffset;
  }
  
  virtual ~DStructBase();

  BaseGDL*& operator[] (const SizeT d1)
  { return tags[d1];}
  const BaseGDL* operator[] (const SizeT d1) const
  { return tags[d1];}

  SizeT Offset( SizeT t, SizeT ix) const
  {
    return (tagOffset[ t] + ix * NBytes());
  }
  SizeT Offset( SizeT t) const
  {
    return tagOffset[ t];
  }

  SizeT NTags() const  { return tags.size();}
  SizeT NBytes() const { return tagOffset.back();}

  bool ContainsStringPtrObject();
  bool ContainsPtrObject();
};


class DStructDesc;
typedef std::vector<DStructDesc*> StructListT;

// descriptor of structs layout ************************************************
// unnamed struct
// this is never used directly, only DStructDesc (see below)
class DUStructDesc: public DStructBase
{
private:
  std::vector<std::string>  tNames;  // tag names
  
public:
  DUStructDesc(): DStructBase()
  {}

  DUStructDesc( const DUStructDesc* d_): 
    DStructBase( d_), 
    tNames( d_->tNames)
  {}
  
  //  ~DUStructDesc();

  void AddTag( const std::string& tagName, const BaseGDL* data);
  
  unsigned TagIndex( const std::string& tN) const
  {
    for( SizeT i=0; i< tNames.size(); i++)
      if( tNames[i] == tN) return static_cast<unsigned>(i);
      throw GDLException("Tag "+tN+" does not exist!");
  }
  int TagIndexNoThrow( const std::string& tN) const
  {
    for( SizeT i=0; i< tNames.size(); i++)
      if( tNames[i] == tN) return static_cast<int>(i);
    return -1;
  }
  const std::string& TagName( const SizeT ix) const
  {
    return tNames[ ix];
  }
};

// named struct
class DStructDesc: public DUStructDesc
{
private:

  SizeT refCount;

  bool isUnnamed;
  
  // operatorList != NULL means inherited from GDL_OBJECT
  OperatorList* operatorList;
  // avoid extra allocation
//   char operatorListBuffer[ sizeof(operatorList)];
  // ONLY FOR GDL_OBJECT
  void InitOperatorList() { assert( operatorList == NULL); operatorList = new OperatorList();}
  friend void InitStructs(); // restrict usage to definition of GDL_OBECT
  
private:

  std::string              name;
  StructListT              parent;  // parent classes 
  IDList                   noDirectMembers;
  
  FunListT                 objectFunList; // member functions
  ProListT                 objectProList; // member procedures

  DStructDesc( const DStructDesc&) {} // disabeld

public:
  DStructDesc( const std::string& n): DUStructDesc(), refCount( 1), operatorList( NULL), name(n)
  {
//     name=n;
    // if this is to be changed, see also:
    // DStructGDL::DStructGDL( const string& name_) // (dstructgdl.cpp)
    isUnnamed = (name[0] == '$');
  }

// private:
//   // this is only used for unnamed structs -> only copy name from 'this'
//   DStructDesc( const DStructDesc* d_): 
//     DUStructDesc( d_), 
//     name( d_->name) // must be "$..."
//   {}
// public:
  ~DStructDesc();

  friend bool operator==(const DStructDesc& left, const DStructDesc& right);
  friend bool operator!=(const DStructDesc& left, const DStructDesc& right);

  const std::string& Name() const { return name;}

  FunListT& FunList()
  {
    return objectFunList;
  }

  DFun* FindInFunList( const std::string& n)
  {
	try {
		int i=funMap.at(this->name+"::"+n); // aka //findDFunIx(this->name+"::"+n);
	    if (i != -1) return objectFunList[i];
	} catch (const std::out_of_range& oor) { return NULL;}
//    FunListT::iterator p=std::find_if(objectFunList.begin(),objectFunList.end(),Is_eq<DFun>(n));
//    if( p != objectFunList.end()) return *p;
    return NULL;
  }
  
  ProListT& ProList()
  {
    return objectProList;
  }

  DPro* FindInProList( const std::string& n)
  {
	try {
		int i=proMap.at(this->name+"::"+n); // aka //findDFunIx(this->name+"::"+n);
	    if (i != -1) return objectProList[i];
	} catch (const std::out_of_range& oor) { return NULL;}
//    ProListT::iterator p=std::find_if(objectProList.begin(),objectProList.end(),Is_eq<DPro>(n));
//    if( p != objectProList.end()) return *p;
    return NULL;
  }

  DPro* GetPro( const std::string& pName);
  DPro* GetPro( const std::string& pName, const std::string& parentName);
  DFun* GetFun( const std::string& pName);
  DFun* GetFun( const std::string& pName, const std::string& parentName);

  // if this is to be changed, see also:
  // DStructGDL::DStructGDL( const string& name_) // (dstructgdl.cpp)
  bool IsUnnamed() const { return isUnnamed;}

//   bool InheritsGDL_OBJECT() const { return (operatorList != NULL);}
  OperatorList* GetOperatorList() const { return operatorList;}
  
  DSubUD* GetOperator( SizeT i) const
  { if( operatorList == NULL) return NULL; return (*operatorList)[ i];}
  
  void SetOperator( SizeT i, DSubUD* op)
  { if( operatorList == NULL) return; operatorList->SetOperator( i, op);}
  
  // copy appropiate member subroutines from fun and pro lists
  void SetupOperators();
  
  bool IsParent( const std::string& p) const
  {
    if( p == name) return true;

    SizeT nParents=parent.size();
    for( SizeT i=0; i<nParents; i++)
      {
	if( parent[i]->IsParent( p)) return true;
      }
    return false;
  }

  void AddParent( DStructDesc*);
  void AddParentListOnly( DStructDesc*); //for restore

  /**
  *  @brief  fills a std::vector of strings with all the object's direct ancestors names
  *  @param  pNames the std::vector of strings returned filled.
  *
  *  fills the @pNames std::vector of strings with all the object's direct ancestors names
  */
  void GetParentNames(std::vector< std::string>& pNames) const {
   SizeT nParents = parent.size();
   for (SizeT i = 0; i < nParents; ++i) {
    pNames.push_back(parent[i]->Name());
   }
 }
   /**
  *  @brief  fills a std::set of strings with all the object's direct ancestors names
  *  @param  pNames the std::set of strings returned filled.
  *
  *  fills the @pNames std::set (ordered) of strings with all the object's direct ancestors names
  */
  void GetParentNames(std::set< std::string>& pNames) const {
   SizeT nParents = parent.size();
   for (SizeT i = 0; i < nParents; ++i) {
    pNames.insert(parent[i]->Name());
   }
 }
  /**
  *  @brief  fills a std::vector of strings with all the object's ancestors names (direct, inherited)
  *  @param  aaNames the vector of strings returned filled.
  *
  *  fills the @aaNames vector of strings with all the object's parents names
  */  
  void GetAllAncestorsNames(std::vector< std::string>& aaNames) const {
   SizeT nParents = parent.size();
   for (SizeT i = 0; i < nParents; ++i) {
    aaNames.push_back(parent[i]->Name());
   }
   //parents of parents...
   for (SizeT i = 0; i < nParents; ++i) {
      parent[i]->GetAllAncestorsNames(aaNames);
   }
   //remove dupes?
  }
  
 /**
  *  @brief  fills a std::set of strings with all the object's ancestors names (direct, inherited)
  *  @param  aaNames the vector of strings returned filled.
  *
  *  fills the @aaNames vector of strings with all the object's parents names
  */  
  void GetAllAncestorsNames(std::set< std::string>& aaNames) const {
   SizeT nParents = parent.size();
   for (SizeT i = 0; i < nParents; ++i) {
    aaNames.insert(parent[i]->Name());
   }
   //parents of parents...
   for (SizeT i = 0; i < nParents; ++i) {
      parent[i]->GetAllAncestorsNames(aaNames);
   }
  }
  /**
  *  @brief  fills a std::set of strings with all the object's non-direct ancestors
  *  @param  aNames the vector of strings returned filled.
  *
  *  fills the @aNames std::set of strings with all the object's non-direct ancestors
  */  
  void GetAncestorsNames(std::set< std::string>& aNames) const {
   std::vector<DStructDesc*>direct;
   SizeT nParents = parent.size();
   for (SizeT i = 0; i < nParents; ++i) {
    direct.push_back(parent[i]);
   }
   //parents of parents...
   for (SizeT i = 0; i < nParents; ++i) {
      direct[i]->GetAllAncestorsNames(aNames);
   }
  }
  
  int GetNumberOfParents(){
   return parent.size();
  }

  void AssureIdentical( DStructDesc* d);
  //  DStructDesc* FindEqual( const StructListT& sL);

  // for unnamed structs (typetraits.cpp)
  void AddRef()
  {
    ++refCount;
  }
  void Delete()
  {
    if( --refCount) return;
    delete this;
  }
};


class DStruct_eq: public std::function<bool(DStructDesc)>
{
  std::string name;

public:
  explicit DStruct_eq(const std::string& s): name(s) {}
  bool operator() (const DStructDesc* v) const { return v->Name() == name;}
};

DStructDesc* FindInStructList(StructListT, const std::string& name);
DStructDesc* FindObjectInStructList(StructListT, const std::string& name);

// actually holding the data **********************************************
// class DStructGDL see dstructgdl.hpp

#endif
