/***************************************************************************
                       dinterpreter.cpp  -  main class which controls it all
                             -------------------
    begin                : July 22 2002
    copyright            : (C) 2002 by Marc Schellens
    email                : m_schellens@users.sourceforge.net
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

#include <iostream>
#ifdef _MSC_VER
#include <io.h> // isatty, windows
#else
#include <unistd.h> // isatty, usleep
#endif

//#include <wordexp.h>

#include "dnodefactory.hpp"
#include "str.hpp"
#include "envt.hpp"
#include "dinterpreter.hpp"
#include "gdljournal.hpp"
#include "gdleventhandler.hpp"
#include "gdlfpexceptions.hpp"
#include "basic_pro_jmg.hpp"
#ifdef USE_SHAPELIB
#include "Shapefiles.hpp"
#endif

#ifdef USE_MPI
#include "mpi.h"
#endif
/* Macros for min/max.  */
#define MIN(a,b) (((a)<(b))?(a):(b))
#define MAX(a,b) (((a)>(b))?(a):(b))

#include <cassert>

static void printLineErrorHelper(std::string filename, int line, int col) {
  if (filename.size() > 0) {
	std::ifstream ifs;
	ifs.open(filename, std::ifstream::in);
	int linenum = 0;
	std::string str;
	while (std::getline(ifs, str)) {
	  linenum++;
	  if (linenum == line) {
		std::cerr << std::endl << str << std::endl; //skip one line, print line
		break;
	  }
	}
	ifs.close();
  } else {
	for (auto i = 0; i < SysVar::Prompt().size(); ++i) std::cerr << ' ';
  }
  for (auto i = 0; i < col; ++i) std::cerr << ' ';
  std::cerr << '^';
  std::cerr << '\n';
  std::cerr << "% Syntax error.\n";
  if (filename.size() > 0) std::cerr << "  At: " << filename << ", Line " << line << std::endl;
  return;
}
// print out AST tree
//#define GDL_DEBUG
//#undef GDL_DEBUG

#ifdef GDL_DEBUG
#include "print_tree.hpp"
#endif

#include <thread> // C++11

using namespace std;
using namespace antlr;

string inputstr;
bool historyIntialized = false;

// instantiation of static data
GDLInterpreter::HeapT     GDLInterpreter::heap; 
GDLInterpreter::ObjHeapT  GDLInterpreter::objHeap; 
SizeT                     GDLInterpreter::heapIx;
EnvStackT                 GDLInterpreter::callStack;
std::exception_ptr        GDLInterpreter::deferredCleanupException;
DLong                     GDLInterpreter::stepCount;
std::string               GDLInterpreter::MyProName;
bool                      GDLInterpreter::noInteractive; // To exit on error or stop in line execution mode (gdl -e do_something)
bool                      GDLInterpreter::InBatchProcedureAtMain; // To exit on error or stop in interactive batch file (@file at MAIN level)
ProgNode                  GDLInterpreter::NULLProgNode;
ProgNodeP GDLInterpreter::NULLProgNodeP = &GDLInterpreter::NULLProgNode;

void LibInit(); // defined in libinit.cpp

DInterpreter::DInterpreter(): GDLInterpreter()
{
//  DataStackT::Init();

  //    heap.push_back(NULL); // init heap index 0 (used as NULL ptr)
  //    objHeap.push_back(NULL); // init heap index 0 (used as NULL ptr)
  interruptEnable = true;
  heapIx=1;    // map version (0 is NULL ptr)
  returnValue  = NULL;
  returnValueL = NULL;

	stepCount = 0;
  
    // setup main level environment
  DPro* mainPro=new DPro();        // $MAIN$  NOT inserted into proList
  EnvUDT* mainEnv=new EnvUDT(NULL, mainPro);
  callStack.push_back(mainEnv);   // push main environment (necessary)
    
  assert( ProgNode::interpreter == NULL);
  GDLException::SetInterpreter( this);
  ProgNode::interpreter = this; // interface to expr( ProgNodeP)
  EnvT::interpreter = this; 
  BaseGDL::interpreter = this;

  //  tmpList.reserve(100);
}

 void MemorizeCompileOptForMAINIfNeeded( unsigned int cOpt)
 {
   if( BaseGDL::interpreter!=NULL && BaseGDL::interpreter->CallStack().size()>0 && BaseGDL::interpreter->CallStack().back()->CallingNode() == 0) 
     BaseGDL::interpreter->CallStack().back()->SetCompileOpt( cOpt);
 }

// used in the statement function.
// runs a new instance of the interpreter if not
// at main level
RetCode GDLInterpreter::NewInterpreterInstance( SizeT lineOffset)
{
  if( callStack.size() <= 1 && lineOffset == 0) return RC_ABORT; // stay in main loop 
  
  assert( dynamic_cast<DInterpreter*>( this) != NULL);
  return static_cast<DInterpreter*>( this)->InnerInterpreterLoop(lineOffset);
}

DStructGDL* GDLInterpreter::ObjectStruct( DObjGDL* self, ProgNodeP mp)
{
//   DType selfType = self->Type();
//   if( selfType != GDL_OBJ) 
//     throw GDLException( mp, "Object reference type"
// 			" required in this context: "+Name(self));

  DObjGDL* obj=self;//static_cast<DObjGDL*>(self);

  SizeT o;
  if( !obj->Scalar( o))
    throw GDLException( mp, "Object reference"
			" must be scalar in this context: "+Name(self));
  
  if( o == 0)
    throw GDLException( mp, "Unable to invoke method"
			" on NULL object reference: "+Name(self));
  
  DStructGDL* oStructGDL;
  try {
    oStructGDL= GetObjHeap( o);
  }
  catch ( HeapException&)
    {
      throw GDLException( mp, "Object not valid: "+Name(self));
    }
  
  return oStructGDL;
}

void GDLInterpreter::SetRootL( ProgNodeP tt, DotAccessDescT* aD, BaseGDL* r, ArrayIndexListT* aL) 
{ 
  if( r->Type() == GDL_STRUCT)
  {
      if( r->IsAssoc())
	  {
	      ArrayIndexListGuard guard( aL);
	      throw GDLException( tt, "File expression not allowed in this context: "+
					Name(r),true,false);
	  }
      DStructGDL* structR=static_cast<DStructGDL*>(r);
      aD->ADRoot(structR, aL); 
  }
  else
  {
      if( r->Type() != GDL_OBJ)
	  {
	      throw GDLException( tt, "Expression must be a STRUCT in this context: "+
					Name(r),true,false);
	  }

      ArrayIndexListGuard guard( aL);

      DStructGDL* oStruct = ObjectStruct( static_cast<DObjGDL*>(r), tt);
      DStructDesc* desc = oStruct->Desc();

      bool isObj = callStack.back()->IsObject(); // called from member subroutine?

      if( desc->IsParent( GDL_OBJECT_NAME))
	  {
	    SizeT sss = 0;
	    SizeT ooo = 0;
	    if( isObj)
	    {
	      static_cast<DObjGDL*>(r)->Scalar( ooo); // checked in ObjectStruct

	      BaseGDL* self = callStack.back()->GetTheKW(callStack.back()->GetPro()->NKey()); // SELF //TheKW to keep old behaviour (OK?)

	      assert( dynamic_cast<DObjGDL*>(self) != NULL);

	      if( !static_cast<DObjGDL*>(self)->Scalar( sss))
		  throw GDLException( tt, "Internal error: SELF Object reference"
				    " must be scalar in this context: "+Name(self));

	      assert( sss != 0);
	    }

	    if( !isObj || (sss != ooo))
	    {
	      // call SetProperty
	      throw GDLException( tt, "Calling SetProperty not yet implemented: "+Name(r));
	      //return;
	    }
	  }

      if( isObj) // member access to object?
	  {
	      if( !desc->IsParent( callStack.back()->GetPro()->Object()))
		  {
		      throw GDLException( tt, "Object of type "+desc->Name()+
					  " is not accessible within "+
					  callStack.back()->GetProName() + 
					  ": "+Name(r));
		  }
	      // DStructGDL* oStruct = 
	      //        ObjectStructCheckAccess( static_cast<DObjGDL*>(r), tt);

	      // oStruct cannot be "Assoc_"
	      aD->ADRoot( oStruct, guard.release()); 
	  }
      else
	  {
	      throw GDLException( tt, "Expression must be a"
				  " STRUCT in this context: "+Name(r),
				  true,false);
	  }
  }
}

void GDLInterpreter::SetRootR( ProgNodeP tt, DotAccessDescT* aD, BaseGDL* r, ArrayIndexListT* aL) 
{ 
// check here for object and get struct
if( r->Type() == GDL_STRUCT)
  {
      if( r->IsAssoc())
	  {
	      ArrayIndexListGuard guard( aL);
	      throw GDLException( tt, "File expression not allowed in this context: "+
				       Name(r),true,false);
	  }
      DStructGDL* structR=static_cast<DStructGDL*>(r);
      aD->ADRoot( structR, aL); 
  }
else
  {
      ArrayIndexListGuard guard( aL);

      if( r->Type() != GDL_OBJ)
	  {
	      throw GDLException( tt, "Expression must be a"
				  " STRUCT in this context: "+Name(r),
				  true,false);
	  }

      DStructGDL* oStruct = ObjectStruct( static_cast<DObjGDL*>(r), tt);
      DStructDesc* desc = oStruct->Desc();

      bool isObj = callStack.back()->IsObject();

      if( desc->IsParent( GDL_OBJECT_NAME))
	  {
	    SizeT sss = 0;
	    SizeT ooo = 0;
	    if( isObj)
	    {
	      static_cast<DObjGDL*>(r)->Scalar( ooo); // checked in ObjectStruct

	      BaseGDL* self = callStack.back()->GetTheKW(callStack.back()->GetPro()->NKey()); // SELF //TheKW to keep old behaviour (OK?)

	      assert( dynamic_cast<DObjGDL*>(self) != NULL);

	      if( !static_cast<DObjGDL*>(self)->Scalar( sss))
		  throw GDLException( tt, "Internal error: SELF Object reference"
				    " must be scalar in this context: "+Name(self));

	      assert( sss != 0);
	    }

	    if( !isObj || (sss != ooo))
	    {
	      // call GetProperty
	      throw GDLException( tt, "Calling GetProperty not yet implemented: "+Name(r));

	      //aD->ADRootGetProperty( oStruct, guard.release()); 
	      return;
	    }
	  }

      if( isObj)
	  {
	      if( !desc->IsParent( callStack.back()->GetPro()->Object()))
		  {
		      throw GDLException( tt, "Object of type "+desc->Name()+
					  " is not accessible within "+
					  callStack.back()->GetProName() + 
					  ": "+Name(r));
		  }
	      // DStructGDL* oStruct = 
	      //     ObjectStructCheckAccess( static_cast<DObjGDL*>(r), tt);

	      if( aD->IsOwner()) delete r; 
	      aD->SetOwner( false); // object struct, not owned
	      
	      aD->ADRoot( oStruct, guard.release()); 
	  }
      else
	  {
	      throw GDLException( tt, "Expression must be a"
				  " STRUCT in this context: "+Name(r),true,false);
	  }
  }
}

// DStructDesc* GDLInterpreter::GDLObjectDesc( DStructGDL* oStruct, ProgNodeP mp)
// {
//   //DStructGDL* oStruct = ObjectStruct( self, mp);
//   
//   // check accessibility
//   DStructDesc* desc = oStruct->Desc();
//   if( !desc->IsParent( GDL_OBJECT_NAME))
//     {
//       return NULL;
//     }
//   
//   return desc;
// }
// 
// void GDLInterpreter::ObjectStructCheckAccess( DStructGDL* oStruct, ProgNodeP mp)
// {
//   //DStructGDL* oStruct = ObjectStruct( self, mp);
//   
//   // check accessibility
//   DStructDesc* desc = oStruct->Desc();
//   if( !desc->IsParent( callStack.back()->GetPro()->Object()))
//     {
//       throw GDLException( mp, "Object of type "+desc->Name()+
// 			  " is not accessible within "+
// 			  callStack.back()->GetProName() + ": "+Name(self));
//     }
//   
//   //return oStruct;
// }

// searches and compiles procedure (searchForPro == true) or function (searchForPro == false)  'pro'
// if pro/fun is already present because it has been restored, (thus there may be no files, and no filename), return immediately 
int GDLInterpreter::SearchCompilePro(const string& pro, bool searchForPro) 
{
  std::string name_in_list = StrUpCase(pro);
  if (searchForPro) {
    if (findDProIx(name_in_list) != -1) return 1;
  } else {
    if (findDFunIx(name_in_list) != -1) return 2;
  }
  static StrArr openFiles;

  string proFile=StrLowCase(pro);
  bool added=AppendIfNeeded( proFile, ".pro"); //look for .pro first
  bool found = CompleteFileName(proFile);
  if (!found && added) {
    proFile = StrLowCase(pro);
    AppendIfNeeded(proFile, ".sav"); //Resolve_routine needs to find .sav also. 
    found = CompleteFileName(proFile);
    if (found) { //restore and return. Forget about "openFiles" as the restored routine has no associated file.
      try {
        std::string Command("RESTORE, \"" + proFile +"\"");
        DInterpreter::CallStackBack()->Interpreter()->ExecuteStringLine(Command);
      } catch (...) {
        return false;
      }
      // routine has been added, is it a pro or not?
      if (searchForPro) {
        if (findDProIx(name_in_list) != -1) return 1;
      } else {
        if (findDFunIx(name_in_list) != -1) return 2;
      }
    }
  }
  if( !found) return -1;
  
  // file already opened?
  for( StrArr::iterator i=openFiles.begin(); i != openFiles.end(); ++i)
    {
      if( proFile == *i) return -1;
    }

  StackSizeGuard<StrArr> guard( openFiles);

  // append file to list
  openFiles.push_back(proFile);

  bool b = CompileFile( proFile, pro, searchForPro); // this might trigger recursion
  if (b) {
    if ( searchForPro) return 1; else return 2;
  }
  return -1;
}

// searches routine  'pro'
// if already present because it has been restored/compiled return 1 for a PRO and 2 for a FUNC
// if routine is present (by name, in PATH) but not already compiled, return 0
// if routine name is not found return -1
int GDLInterpreter::SearchRoutineNoCompile(const string& routine) {
  std::string name_in_list = StrUpCase(routine);
  if (findDProIx(name_in_list) != -1) return 1;
  if (findDFunIx(name_in_list) != -1) return 2;
  string proFile = StrLowCase(routine);
  bool added = AppendIfNeeded(proFile, ".pro"); //look for .pro first
  bool found = CompleteFileName(proFile);
  if (found) return 0;
  else if (added) {
    proFile = StrLowCase(routine);
    AppendIfNeeded(proFile, ".sav"); //Resolve_routine needs to find .sav also. 
    found = CompleteFileName(proFile);
    if (found) return 0;
  }
  return -1;
}

// returns the struct descriptor with name 'name'
// read/compiles 'name'__define.pro if necessary
// cN is the calling node, passed for (runtime) debug information
DStructDesc* GDLInterpreter::GetStruct(const string& name, ProgNodeP cN)
{                   
  // find struct 'id'
  DStructDesc* dStruct=FindInStructList( structList, name);

  // member function/pro declaration inserts an empty DStructDesc
  if( dStruct != NULL && dStruct->NTags() > 0) return dStruct;

  static StrArr getStructList;
  
  // read/compile of IDENTIFIER__define.pro
  string proName=name+"__DEFINE";

  for( StrArr::iterator i=getStructList.begin(); i != getStructList.end(); ++i)
    {
      if( proName == *i) 
		throw GDLException(cN, "Structure type not defined (recursive call): "+name,true,false);
    }

  StackSizeGuard<StrArr> guardStructList( getStructList);

  // append file to list
  getStructList.push_back(proName);

  int ret = SearchCompilePro(proName, true);
  if (ret != 1) throw GDLException(cN, "Procedure not found: "+proName, true, false); //we look for a PRO

  // if an exception occurs in SearchCompilePro, the struct is not compiled
            
  int proIx=ProIx(proName);
  
  // 'guard' call stack
  StackGuard<EnvStackT> guard(callStack);

  // interpret it
  EnvUDT* newEnv=new EnvUDT( cN, proList[proIx]);

  // push id.pro onto call stack
  callStack.push_back(newEnv);
  
  // make the call
  call_pro(static_cast<DSubUD*>(callStack.back()->GetPro())->GetTree());
  
  dStruct=FindInStructList( structList, name);
  if( dStruct == NULL)
    {
      throw GDLException(cN, "Structure type not defined: "+name,true,false);
    }
     
  return dStruct;
}

void GDLInterpreter::SetFunIx( ProgNodeP f)
{
  if( f->funIx == -1)
    f->funIx=GetFunIx(f, false);
}

int GDLInterpreter::GetFunIx( ProgNodeP f, bool dothrow) {
  string subName = f->getText();
  int funIx = FunIx(subName);
  if (funIx == -1) {
    // trigger reading/compiling of source file
    int ret = SearchCompilePro(subName, false);
    if (dothrow && ret != 2) throw GDLException(f, "Function not found: " + subName, true, false); //looking for a FUN
    if (ret != 2) return -1;
    funIx = FunIx(subName); //may be a PRO not a FUN
  }
  return funIx;
}

int GDLInterpreter::GetFunIx( const string& subName) {
  int funIx = FunIx(subName);
  if (funIx == -1) {
    // trigger reading/compiling of source file
    int ret = SearchCompilePro(subName, false);
    if (ret != 2) throw GDLException("Function not found: " + subName); //looking for a FUN
    funIx = FunIx(subName);
  }
  return funIx;
}

void GDLInterpreter::SetProIx( ProgNodeP f)
{
  if( f->proIx == -1)
    f->proIx=GetProIx(f);//throws if absent//->getText());
}

int GDLInterpreter::GetProIx(ProgNodeP f)
{
  string subName = f->getText();
  int proIx = ProIx(subName);
  if (proIx == -1) {
    // trigger reading/compiling of source file
    int ret = SearchCompilePro(subName, true);
    if (ret == 1) return ProIx(subName); //OK PRO found
#ifdef 	AUTO_PRINT_EXPR
    const std::string errormess = "Attempt to call undefined procedure: " + subName;
    // Implied PRINT replays the prompt line. EXECUTE is evaluating its own string.
    if (noInteractive || ProgNode::interpreter->executeEnv || callStack.size() != 1)
      throw GDLException(f, errormess, true, false);

    EnvUDT* env = callStack.back();
    auto* pro = static_cast<DSubUD*>(env->GetPro());
    int index = pro->FindVar(subName);
    // Parsing a function call can leave an undefined variable slot with the same name.
    bool defined;
    if (index >= 0) {
      defined = static_cast<SizeT>(index) < env->EnvSize() && env->GetTheKW(index);
    } else {
      DVar* common = pro->FindCommonVar(subName);
      defined = common && common->Data();
    }
    if (defined) {
		std::string s= ProgNode::interpreter->executeLine.str();
		// if line has multiple sentences, we cannot risk just 'print' the line. better to throw.
		if (s.find("&")!=std::string::npos) throw GDLException(f, "Unhandled compound expression.", false, false);
      try {
        ProgNode::interpreter->executeLine.clear(); // clear EOF (for executeLine)
        ProgNode::interpreter->executeLine.str("print,/implied_print," + s);
        std::istream execute_me(ProgNode::interpreter->executeLine.rdbuf());
        ProgNode::interpreter->ExecuteLine(&execute_me, 0, true); //no need to have ExecuteLine try implied print ^))
        ProgNode::interpreter->SetRetTree(f->GetLastSibling()->GetNextSibling());
        return proIx;
      } catch (GDLException& e) {
        throw GDLException(f, errormess, false, false);
      }
    } else throw GDLException(f, errormess, true, false);
#else      
      throw GDLException(f, "Attempt to call undefined procedure: " + subName, true, false);
#endif    
  }
  return proIx;
}

int GDLInterpreter::GetProIx( const string& subName)
{
  int proIx=ProIx(subName);
  if( proIx == -1)
    {
      // trigger reading/compiling of source file
      int ret = SearchCompilePro(subName, true);
      if (ret != 1) throw GDLException("Procedure not found: "+subName);
      proIx=ProIx(subName); //may be a FUN not a PRO
    }
  return proIx;
}
//Before calling GetProIx in CallEventPro, better check procedure exist for reasons explicited in CallEventPro. This is the way.
bool GDLInterpreter::CheckProExist( const string& subName)
{
  int proIx=ProIx(subName);
  if( proIx == -1)
    {
      // trigger reading/compiling of source file
      int ret = SearchCompilePro(subName, true);
      if( ret != 1) return false;
    }
  return true;
}
// converts inferior type to superior type
void GDLInterpreter::AdjustTypes(BaseGDL* &a, BaseGDL* &b)
{
  DType aTy=a->Type();
  DType bTy=b->Type();
  if( aTy == bTy) return;
  if( DTypeOrder[aTy] > 100 || DTypeOrder[bTy] > 100)
    {
      //exception
      throw GDLException( "Expressions of this type cannot be converted.");
    }
  if( DTypeOrder[aTy] > DTypeOrder[bTy])
    {
      // convert b to a
      BaseGDL::Convert2InPlace(b, aTy);
    }
  else
    {
      // convert a to b
      BaseGDL::Convert2InPlace(a, bTy);
    }
}

void GDLInterpreter::SetErrorState(const GDLException& e)
{
  const DString message = e.getMessage();
  const bool userError = e.ErrorCode() == GDLException::USER_ERROR;
  DStructGDL* state = SysVar::Error_State();
  state->InitTag("NAME", DStringGDL(userError ? "IDL_M_USER_ERR" : "IDL_M_FAILURE"));
  state->InitTag("CODE", DLongGDL(e.ErrorCode()));
  state->InitTag("MSG", DStringGDL(message));
  SysVar::SetErrError(e.ErrorCode());
  SysVar::SetErr_String(message);
}

void GDLInterpreter::ReportCompileError( GDLException& e, const string& file)
{
  cout << flush;
  std::cerr << SysVar::MsgPrefix() << e.toString() << endl;
  if( file != "")
    {
      std::cerr << "  At: " << file;
      SizeT line = e.getLine();
      if( line != 0)
	{       
	  std::cerr  << ", Line " << line;
	  SizeT col = e.getColumn();
	  if( col != 0)
	    std::cerr << "  Column " << e.getColumn();
	}
      std::cerr << endl;
    }
}

namespace {
struct FileCompilation {
  bool success = false;
  bool activeRoutineReplaced = false;
  bool mainStarted = false;
};

enum class MainProgram { Compile, Skip, Reject };

MainProgram ImplicitMainProgram()
{
  return BaseGDL::interpreter->MainProgramActive() ? MainProgram::Reject : MainProgram::Compile;
}

// A file can contain routine and COMMON declarations followed by executable main code.
// The declarations match those GDLTreeParser::translation_unit accepts before main code.
void PrepareCompilationUnit(RefDNode& root, MainProgram mainProgram)
{
  if (mainProgram == MainProgram::Compile) return;

  RefDNode previous;
  for (RefDNode node = root; node; node = node->getNextSibling()) {
    const int type = node->getType();
    if (type == GDLParser::PRO || type == GDLParser::FUNCTION || type == GDLParser::FORWARD ||
        type == GDLParser::COMMONDECL || type == GDLParser::COMMONDEF) {
      previous = node;
      continue;
    }
    // Reject before compiling any helpers that might be on the suspended stack.
    if (mainProgram == MainProgram::Reject)
      throw GDLException("Cannot compile $MAIN$ while it is active. Use RETALL first.");
    if (previous)
      previous->setNextSibling(antlr::nullAST);
    else
      root = antlr::nullAST;
    break;
  }
}

// Reports compilation errors. The caller must request the RETALL that unwinds
// replaced active routines.
FileCompilation CompileTree(RefDNode ast, const string& f, const string& untilPro, bool routineFound)
{
  GDLTreeParser treeParser(f, untilPro);
  FileCompilation result;
  try {
    treeParser.translation_unit(ast);
    result.success = routineFound;
  } catch (GDLException& e) {
    GDLInterpreter::ReportCompileError(e, f);
  } catch (ANTLRException& e) {
    std::cerr << "Compiler exception: " << e.getMessage() << endl;
  }
  result.activeRoutineReplaced = treeParser.ActiveProCompiled();
  result.mainStarted = treeParser.MainStarted();
  return result;
}

// An empty untilPro compiles the whole file. Otherwise stop at the named routine.
FileCompilation CompileSource(const string& f, MainProgram mainProgram, const string& untilPro = "",
                              bool searchForPro = true, bool inlined = false, bool searchForEither = false)
{
  std::unique_ptr<std::istream> stream;
  if (inlined)
    stream = std::make_unique<std::istringstream>(f);
  else
    stream = std::make_unique<std::ifstream>(f.c_str());

  RefDNode theAST;
  bool routineFound = untilPro.empty();
  try {  
    GDLLexer   lexer(*stream, f, GDLParser::NONE, untilPro, searchForPro);
    GDLParser& parser=lexer.Parser();
    parser.SetSearchForEither(searchForEither);
    
    // parsing
    parser.translation_unit();

    routineFound = routineFound || parser.RoutineFound();
    
    // A lookup miss still compiles the file's helpers.
    theAST = parser.getAST();
    PrepareCompilationUnit(theAST, routineFound ? mainProgram : MainProgram::Skip);

    if( !theAST)
      {
	if( untilPro.empty()) cout << "No parser output generated." << endl;
	return {};
      }	
  }
  catch( GDLException& e)
    {
      GDLInterpreter::ReportCompileError(e, f);
      return {};
    }
  catch( ANTLRException& e)
    {
      std::cerr << "Lexer/Parser exception: " <<  e.getMessage() << endl;
      return {};
    }

#ifdef GDL_DEBUG
  cout << "Parser output:" << endl;
  antlr::print_tree pt;
  pt.pr_tree(static_cast<antlr::RefAST>(theAST));
  cout << "CompileFile: Parser end." << endl;
#endif
  
  return CompileTree(theAST, f, untilPro, routineFound);
}
}

bool GDLInterpreter::CompileFile(const string& f, const string& untilPro, bool searchForPro, bool inlined, bool searchForEither)
{
  const auto result = CompileSource(f, ImplicitMainProgram(), untilPro,
                                    searchForPro, inlined, searchForEither);
  if (result.activeRoutineReplaced) RetAll();
  return result.success;
}

bool GDLInterpreter::CompileSaveFile(RefDNode theSemiCompiledAST) 
{  
#ifdef GDL_DEBUG
  cout << "Parser output:" << endl;
  antlr::print_tree pt;
  pt.pr_tree(static_cast<antlr::RefAST>(theSemiCompiledAST));
  cout << "CompileFile: Parser end." << endl;
#endif

  try {
    // RESTORE rebuilds this tree from the save file, which can contain main program code.
    PrepareCompilationUnit(theSemiCompiledAST, ImplicitMainProgram());
  } catch (GDLException& e) {
    ReportCompileError(e, "");
    return false;
  }
  const auto result = CompileTree(theSemiCompiledAST, "", "", true);
  if (result.activeRoutineReplaced) RetAll();
  return result.success;
}

void AppendExtension( string& argstr)
{
  SizeT slPos = argstr.find_last_of( '/');
  SizeT dotPos = argstr.find_last_of( '.');

  if( dotPos == string::npos || (slPos != string::npos && slPos > dotPos))
    //  if( argstr.length() <= 4 || argstr.find( '.', 1) == string::npos) 
    //	      StrLowCase( argstr.substr(argstr.length()-4,4)) != ".pro")
    {
      argstr += ".pro";
    }
}

struct GDLInterpreter::RetAllException::HeapReferences {
  std::unique_ptr<DPtrGDL> pointers{GetAllHeap()};
  std::unique_ptr<DObjGDL> objects{GetAllObjHeap()};
};

GDLInterpreter::RetAllException::RetAllException(ExCode request) : code(request) {
  // At a debugger prompt the active routines unwind before $MAIN$ handles
  // the reset. Keep their heap targets alive across that unwind.
  if ((code == RESET || code == FULL_RESET) && callStack.size() > 1)
    suspendedHeap = std::make_shared<HeapReferences>();
  // A compilation that replaced active routines requests this RETALL.
  // Their frames refer to them until the unwind is complete.
  replacedRoutines = DCompiler::TakeReplacedActiveRoutines();
}

void GDLInterpreter::RetAllException::DiscardSessionHeap() {
#ifdef USE_SHAPELIB
  lib::CloseOpenShapeFiles();
#endif
  ResetHeap();
  if (suspendedHeap) {
    // Release the old IDs before startup can reuse them, including when a
    // CLEANUP error boundary has retained a copy of this exception.
    suspendedHeap->pointers.reset();
    suspendedHeap->objects.reset();
  }
}

DInterpreter::CommandCode DInterpreter::CmdReset()
{
  RetAll( RetAllException::RESET);
  return CC_OK;
}
DInterpreter::CommandCode DInterpreter::CmdFullReset()
{
  RetAll( RetAllException::FULL_RESET);
  return CC_OK;
}

std::vector<string> ReturnListOfFiles(const string& command) {
 size_t pos=command.find(" ", 0);
  // Parse each file name.
  size_t l=command.length();
  std::vector<string> files;
  if (pos== string::npos) return files;
  char quote = 0x27;
  char dquote = 0x22;
  char blank = 0x20;
  char comma = 0x2C;
  bool quoted = false;
  bool dquoted = false;
  std::string s;
  char c = blank; //a blank to start next while
  //If we have quoted strings: they are separated from others strings by " \"" or " \'"
  // walk command, starting from sppos+1 to end, put each correct substring (without 
  // separating quotes and doublequotes and blanks) in a list
  // find first non-blank char in the rest of the string
  while (c == blank && pos < l) { //not commas here!
	pos++;
	c = (command.data())[pos];
  }
  if (c == quote) quoted = true;
  else if (c == dquote) dquoted = true;
  else s += c;
  pos++;
  // if first nonblank char is not ' or " pass in "blank" mode
  for (; pos < l; ++pos) {
	c = (command.data())[pos];
	if ((c == blank || c == comma) && !quoted && !dquoted) { //IDL passes over commas when not at start of list.
	  if (s.length() > 0) files.push_back(s);
	  s.clear();
	  while ((c == blank || c == comma) && pos < l) {
		pos++;
		c = (command.data())[pos];
	  }
	  if (c == quote && !dquoted) quoted = true;
	  else if (c == dquote && !quoted) dquoted = true;
	  else
		s += c;
	} else if (c == quote && !dquoted) {
	  quoted = false;
	  if (s.length() > 0) files.push_back(s);
	  s.clear();
	} else if (c == dquote && !quoted) {
	  dquoted = false;
	  if (s.length() > 0) files.push_back(s);
	  s.clear();
	} else {
	  s += c;
	}
  }
  if (s.length() > 0) files.push_back(s);
//  for (auto i = 0; i < files.size(); ++i) std::cerr << files[i] << std::endl;
  return files;
}


#include <iostream>
DInterpreter::CommandCode DInterpreter::CmdCompileOrRun( const string& command, bool doRun)
{
#if defined(HAVE_LIBREADLINE)
  int edit_input = SysVar::Edit_Input() && isatty(0);
#endif
  int nerr=0;
  static const string CmdRunPrompt="- ";
  bool statement_seen=false;
  bool exitAsDone=false;
  bool in_procedure=false;
  string cmdstr = command;
  size_t sppos = cmdstr.find(" ",0);
  if (sppos == string::npos) {
    bool ok = true;
    std::string outs;
    // check each line individually, store in combined string if parser OK
    while (ok) {
      char* ret; //must check and trap ^D instead of END
#if defined(HAVE_LIBREADLINE)
      if (edit_input != 0)
      ret   = readline(CmdRunPrompt.c_str());
      else
      ret = NoReadline(CmdRunPrompt);
#else
       ret = NoReadline(CmdRunPrompt);
#endif
       if (ret) {
       std::string f(ret);
      istringstream in(f + "\n");
//      std::cerr << "statement seen=" << statement_seen << std::endl;
      try {
        GDLLexer lexer(in, f, GDLParser::NONE);
        GDLParser& parser = lexer.Parser();
        // setup parsing state to accepting routine def or not using memorized state
        parser.SetProcedureNotAllowed(statement_seen);
        parser.SetInProcedureAtStart(in_procedure);
        // parsing
        parser.interactive_run(); // will error and throw if not authorized to parse a routine because in pure statement state
        if (parser.IsInProcedure()) {
          in_procedure = true;
        }
        // no error: check if started parsing routine, and memorize
        if (parser.StatementSeen()) {
          statement_seen = true;
//          if (parser.IsInProcedure()) std::cerr << "procedure statement." << std::endl; 
//          else std::cerr << "normal statement." << std::endl;
        }
        if (parser.EndMarkerSeen()) exitAsDone=true;
        }        catch (GDLException& e) {
          nerr++;
          std::string message = e.getMessage();
          //          std::cerr<<message<<std::endl;
          if (message.rfind("unexpected token: PRO") == std::string::npos) {
            std::cerr << "% Procedure header must appear first and only once."<< std::endl;
            continue;
          } else if (message.rfind("unexpected token: FUNCTION") == std::string::npos) {
            std::cerr << "% Function header must appear first and only once." << std::endl;
            continue;
          } else if (message.rfind("unexpected end of file") == std::string::npos) {
            ReportCompileError(e, f);
            continue;
          }
        } catch (...) {
          nerr++;
          cout << "invalid code (ignored): " << f << endl;
          continue;
        }
        if (doRun || in_procedure) { //non-procedure statements must be ignored by .compile 
//      cerr << "You entered: " << f << endl;
          add_history(const_cast<char*> (f.c_str()));
          outs.append(f);
          outs.append("\n");
        }
       } else break;
      if (exitAsDone) break;
    }
    if (nerr) std::cerr<<"% "+i2s(nerr)+" Compilation error(s) in module $MAIN$."<<std::endl; 
//    std::cerr << "Produced: \n" << outs;
    if (in_procedure) {
      // internally compile 
//      std::cerr <<" will compile:\n"<<outs;
      istringstream internal(outs + "END\n");
      RefDNode theAST;
      try {
        GDLLexer lexer(internal, "", GDLParser::NONE, "", false);
        GDLParser& parser = lexer.Parser();

        // parsing
        parser.translation_unit();

        theAST = parser.getAST();

        if (!theAST) {
          cout << ".RUN: No parser output generated, please report." << endl;
          return CC_OK;
        }
      } catch (...) {
        cout << ".RUN: Parsing problems, please report." << endl;
        return CC_OK;
      }
      CompileSaveFile(theAST);
    } else DInterpreter::ExecuteStringLine(outs);
    return CC_OK;
  }
  bool retAll = false;
  bool runMain = false;
  for (const auto& name : ReturnListOfFiles(command)) {
    string file = name;
    AppendExtension(file);
    if (!CompleteFileName(file)) {
      file = name;
      if (!CompleteFileName(file)) {
        Message("Error opening file. File: " + name + ".");
        runMain = false;
        break;
      }
    }

    // An explicit command can replace a stopped main and unwind before resuming.
    const auto result = CompileSource(file, MainProgram::Compile);
    if (result.activeRoutineReplaced) retAll = true;
    if (result.mainStarted) {
      // Only schedule a main program compiled by this command.
      auto* mainPro = static_cast<DSubUD*>(callStack[0]->GetPro());
      runMain = doRun && result.success && mainPro->GetTree() != nullptr;
      if (runningMain) retAll = true;
    }
    if (!result.success) {
      runMain = false;
      break;
    }
  }

  if (runMain) RetAll(RetAllException::RUN);
  if (retAll) RetAll();
  return CC_OK;
}

// execute GDL command (.run, .step, ...)

DInterpreter::CommandCode DInterpreter::ExecuteCommand(const string& command) {
  string cmdstr = command;
  string args;
  size_t sppos = cmdstr.find(" ", 0);
  if (sppos != string::npos) {
    args = cmdstr.substr(sppos + 1);
    cmdstr = cmdstr.substr(0, sppos);
  }

  //   cout << "Execute command: " << command << endl;

  String_abbref_eq cmd(StrUpCase(cmdstr));

  // AC: Continue before Compile to have ".c" giving ".continue"
  if (cmd("CONTINUE")) {
    if (command.find(" ", 0) != string::npos) {
      cout <<  SysVar::MsgPrefix() << "Unexpected arguments to executive command: .continue." << endl;
      return CC_OK;
    }
    return CC_CONTINUE;
  } else if (cmd("COMPILE")) {
    return CmdCompileOrRun(command, false); //just compile
  } else if (cmd("EDIT")) {
    cout << "Can't edit file without running GDLDE." << endl;
    return CC_OK;
  } else if (cmd("FULL_RESET_SESSION")) {
    return CmdFullReset();
  } else if (cmd("GO")) {
    cout << "GO not implemented yet." << endl;
    return CC_OK;
  } else if (cmd("OUT")) {
    debugMode = DEBUG_OUT;
    MyProName=callStack.back()->GetProName();
    return CC_CONTINUE;
  } else if (cmd("RUN")) {
    return CmdCompileOrRun(command, true);
  } else if (cmd("RETURN")) {
    debugMode = DEBUG_RETURN;
    MyProName=callStack.back()->GetProName();
    return CC_CONTINUE;
  } else if (cmd("RESET_SESSION")) {
    return CmdReset();
  } else if (cmd("RNEW")) {
    EnvUDT* mainEnv =
      static_cast<EnvUDT*> (GDLInterpreter::callStack[0]);
    SizeT nEnv = mainEnv->EnvSize();

    dynamic_cast<DSubUD*> (mainEnv->GetPro())->Reset();
    if (!mainEnv->Removeall())
      cout << " Danger ! Danger! Unexpected result. Please exit asap & report" << endl;

    CommandCode ret = CmdCompileOrRun(command, true);
    // .RNEW discarded the main variables, including arguments of stopped routines.
    if (runningMain || callStack.size() > 1) RetAll();
    return ret;
  } else if (cmd("STEP")) { //before skip to have .s give .step not .skip and not .stepover
    DLong sCount;
    if (args == "") {
      sCount = 1;
    } else {
      const char* cStart = args.c_str();
      char* cEnd;
      sCount = strtol(cStart, &cEnd, 10);
      if (cEnd == cStart) {
        cout << "Type conversion error: Unable to convert given STRING: '" + args + "' to LONG." << endl;
        return CC_OK;
      }
    }
    stepCount = sCount;
    debugMode = DEBUG_STEP;
    return CC_STEP;
  } else if (cmd("STEPOVER")|| cmd("SO")) { //.so is an abbrev of .stepover
    DLong sCount;
    if (args == "") {
      sCount = 1;
    } else {
      const char* cStart = args.c_str();
      char* cEnd;
      sCount = strtol(cStart, &cEnd, 10);
      if (cEnd == cStart) {
        cout << "Type conversion error: Unable to convert given STRING: '" + args + "' to LONG." << endl;
        return CC_OK;
      }
    }
    stepCount = sCount;
    debugMode = DEBUG_STEPOVER;
    MyProName=callStack.back()->GetProName();
    return CC_STEP;
  } else if (cmd("SKIP")) {
    DLong sCount;
    if (args == "") {
      sCount = 1;
    } else {
      const char* cStart = args.c_str();
      char* cEnd;
      sCount = strtol(cStart, &cEnd, 10);
      if (cEnd == cStart) {
        cout << "Type conversion error: Unable to convert given STRING: '" + args + "' to LONG." << endl;
        return CC_OK;
      }
    }
    stepCount = sCount;
    return CC_SKIP;
  } else if (cmd("SIZE")) {
    cout << "% The .SIZE executive command is obsolete and no longer has any effect." << endl;
    return CC_OK;
  } else if (cmd("TRACE")) //Trace seems to be same as CONTINUE for IDL 
  {
    return CC_CONTINUE;
  }
  cout << SysVar::MsgPrefix() <<
    "Unknown command: " << command << endl;
  return CC_OK; // get rid of warning
}

// execute OS shell command (interactive shell if command == "")
// by Peter Messmer
void DInterpreter::ExecuteShellCommand(const string& command)
{
  string commandLine = command;
  if(commandLine == "") {
     char* shellEnv = getenv("SHELL");
	 if (shellEnv == NULL) shellEnv = getenv("COMSPEC");
	 if (shellEnv == NULL) {
        cout << "Error managing child process. " <<
		" Environment variable SHELL or COMSPEC not set." << endl;
      return;
    }
	 commandLine = shellEnv;
  }

  int ignored = system( commandLine.c_str());
}



string GetLine( istream* in)
{
  string line = "";
  while( in->good() && 
    (  line == "" 
    || line[0] == ';' )) // skip also comment lines (bug #663) 
    {
      getline( *in, line);
      StrTrim(line);
    }
  return line;
}

void AddLineOffset( SizeT lineOffset, RefDNode astR)
{
astR->SetLine( astR->getLine() + lineOffset);
if( astR->getFirstChild() != NULL) AddLineOffset( lineOffset, (RefDNode)astR->getFirstChild() );
if( astR->getNextSibling() != NULL) AddLineOffset( lineOffset, (RefDNode)astR->getNextSibling() );
}

// execute one line of code (commands and statements)
DInterpreter::CommandCode DInterpreter::ExecuteStringLine( std::string &line)
{
  // statement -> execute it
  executeLine.clear(); // clear EOF (for executeLine)
  executeLine.str( line + "\n"); // append new line

  RefDNode theAST;
  try { 
    Guard<GDLLexer> lexer;
	  lexer.Reset(new GDLLexer(executeLine, "", callStack.back()->CompileOpt()));
	  lexer.Get()->Parser().interactive();
    //    lexer->Parser().interactive();
    theAST = lexer.Get()->Parser().getAST();
  }
  catch( GDLException& e)
    {
      ReportCompileError( e);
      return CC_OK;
    }
  catch( ANTLRException& e)
    {
      std::cerr << "Lexer/Parser exception: " <<  e.getMessage() << endl;
      return CC_OK;
    }

  if( theAST == NULL) return CC_OK;

  ProgNodeP progAST = NULL;

  RefDNode trAST;
	
  assert( dynamic_cast<EnvUDT*>(callStack.back()) != NULL);
  EnvUDT* env = static_cast<EnvUDT*>(callStack.back());
  int nForLoopsIn = env->NForLoops();
  try
    {
      GDLTreeParser treeParser( callStack.back());
	  
      treeParser.interactive(theAST);

      trAST=treeParser.getAST();

  if( trAST == NULL)
    {
      // normal condition for cmd line procedure calls
      return CC_OK;
    }	

    progAST = ProgNode::NewProgNode( trAST);

	assert( dynamic_cast<EnvUDT*>(callStack.back()) != NULL);
    EnvUDT* env = static_cast<EnvUDT*>(callStack.back());
    int nForLoops = ProgNode::NumberForLoops( progAST, nForLoopsIn);
	env->ResizeForLoops( nForLoops);
    }
  catch( GDLException& e)
    {
	  env->ResizeForLoops( nForLoopsIn);
      
      ReportCompileError( e);
      return CC_OK;
    }
  catch( ANTLRException& e)
    {
	  env->ResizeForLoops( nForLoopsIn);
      
      std::cerr << "Compiler exception: " <<  e.getMessage() << endl;
      return CC_OK;
    }
  Guard< ProgNode> progAST_guard( progAST);

  try
    {

    RetCode retCode = interactive( progAST);
      
	  env->ResizeForLoops( nForLoopsIn);
      
      // write to journal file
      string actualLine = GetClearActualLine();
      if( actualLine != "") lib::write_journal( actualLine); 
  
      if( retCode == RC_RETURN) return CC_RETURN;
      if( retCode == RC_ABORT) return CC_ABORT;
      return CC_OK;
    }
  catch( GDLException& e)
    {
	  env->ResizeForLoops( nForLoopsIn);
      
      std::cerr << "Unhandled GDL exception: " <<  e.toString() << endl;
      return CC_OK;
    }
  catch( ANTLRException& e)
    {
	  env->ResizeForLoops( nForLoopsIn);
      
      std::cerr << "Interpreter exception: " <<  e.getMessage() << endl;
      return CC_OK;
    }

  return CC_OK;
}

// execute one line of code (commands and statements)
DInterpreter::CommandCode DInterpreter::ExecuteLine( istream* in, SizeT lineOffset, bool no_implied_print)
{
  string line = (in != NULL) ? ::GetLine(in) : GetLine();
  
//   cout << "ExecuteLine: " << line << endl;

  string firstChar = line.substr(0,1);

  // command
  if( firstChar == ".") 
    {
	  if (!iAmMaster) return CC_OK;
      return ExecuteCommand( line.substr(1));
    }

  //  online help (if possible, start a browser)
  if( firstChar == "?") 
    {
	  if (!iAmMaster) return CC_OK;
      // later, we will have to check whether we have X11/Display or not
      // on some computing nodes on supercomputers, this is de-activated.
      if (line.substr(1).length() > 0) {
	line=line.substr(1);
	StrTrim(line);
	line="online_help, '"+line+"'"; //'
      } else {
	line="online_help";
      }
    }
  
  // shell command
  if( firstChar == "#") 
    {
	  if (!iAmMaster) return CC_OK;
      if (line.substr(1).length() > 0) {
	line=line.substr(1);
	StrTrim(line);
	line=StrUpCase(line);
	SizeT nProFun;
	int nbFound=0;
    int i;
	// looking in internal procedures
      if ((i = LibProIx(line)) != -1) {
        cout << "Internal PROCEDURE : " << libProList[ i]->ToString() << endl;
        nbFound++;
      }
	// looking in internal functions
      if ((i = LibFunIx(line)) != -1) {
        cout << "Internal FUNCTION : " << libFunList[ i]->ToString() << endl;
        nbFound++;
      }
	// looking in compiled functions: take care of object functions, do not trust index
      DFun *f = GetDFun(line);
      if (f!=NULL ) {
        cout << "Compiled FUNCTION : " << f->ToString() << endl;
        nbFound++;
      }
	// looking in compiled procedures
      DPro* p = GetDPro(line);
      if (p != NULL ) {
        cout << "Compiled PROCEDURE : " << p->ToString() << endl;
        nbFound++;
      }	
	if (nbFound == 0) {
	  cout << "No Procedure/Function, internal or compiled, with name : "<< line << endl;
	}
      } else {
	cout << "Please provide a pro/fun name !" << endl;
      }
      return CC_OK;
    }

  // shell command
  if( firstChar == "$") 
    {
	  if (!iAmMaster) return CC_OK;
      ExecuteShellCommand( line.substr(1));
      return CC_OK;
    }

  // include (only when at $MAIN$)
  // during compilation this is handled by the interpreter
  if( firstChar == "@" && callStack.size() <= 1) 
    {
	  if (!iAmMaster) return CC_OK;
      string fileRaw = line.substr(1);
      StrTrim( fileRaw);

      string file = fileRaw;
      AppendExtension( file);
      
      bool found = CompleteFileName( file);
      if( !found)
	{
	  file = fileRaw;
	  CompleteFileName( file);
	}
      InBatchProcedureAtMain=true;
      ExecuteFile( file);
      InBatchProcedureAtMain=false;
      return CC_OK;
    }

  // statement -> execute it
  executeLine.clear(); // clear EOF (for executeLine)
  executeLine.str( line + "\n"); // append new line

  bool try_Autoprint=false;
#ifdef  AUTO_PRINT_EXPR
// Here we try to support implied_print: replay with "print,/implied_print," added
  try_Autoprint=!no_implied_print; //no_implied_print is set when this is already called by "implied_print".
#endif
  
  
  RefDNode theAST;
  try { 
    Guard<GDLLexer> lexer;

    // LineContinuation LC 'problem' with ANTLR2: WILL always return a parser error, 
	// that has to be trapped here, compensated (we do the line concatenation and insert \n)
	// and the resulting string can be fed to the lexer
   
    // print if expr parse ok 
    int lCNum = 0;
	for (;;) {
	  lexer.Reset(new GDLLexer(executeLine, "", callStack.back()->CompileOpt()));
	  try {
		// works, but ugly -> depends from parser detecting an error
		// (which it always will due to missing END_U token in case of LC)
		//lexer->Parser().SetCompileOpt(callStack.back()->CompileOpt());
		lexer.Get()->Parser().interactive();
		break; // no error -> everything ok
	  } catch (GDLException& e) {
		int lCNew = lexer.Get()->LineContinuation();
		if (lCNew == lCNum)
		  // 	      throw; // no LC -> real error
		{
		  if (try_Autoprint) {
			try {
			  // 			executeLine.clear(); // clear EOF (for executeLine)
			  // 			lexer.reset( new GDLLexer(executeLine, "", callStack.back()->CompileOpt()));
			  // 			lexer->Parser().expr();

			  executeLine.clear(); // clear EOF (for executeLine)
			  executeLine.str("print,/implied_print," + executeLine.str()); // append new line

			  lexer.reset(new GDLLexer(executeLine, "", 2)); //2 is HIDDEN //callStack.back()->CompileOpt()));
			  lexer->Parser().interactive();

			  break; // no error -> everything ok: will continue 
			} catch (GDLException& e2) {
			  printLineErrorHelper(e.getFilename(), e.getLine(), e.getColumn());
			  return CC_ABORT; // be silent //was: throw e2;
			}
		  } else { //no Autoprint: just throw
			// in INTERACTIVE MODE, the exception "unexpected end of file" is trapped due to the impossibility to handle here the line continuation '$' in ANTLR2.
			// see dinterpreter.cpp line 1227 and around.
			// so in this particular case we need to throw.
			printLineErrorHelper(e.getFilename(), e.getLine(), e.getColumn());
			return CC_ABORT; //be silent //was: throw e;
		  }
		}

		lCNum = lCNew; // save number to see if next line also has LC
	  }



	  // line continuation -> get next line
	  if (in != NULL && !in->good())
		throw GDLException("End of file encountered during line continuation.");

	  string cLine = (in != NULL) ? ::GetLine(in) : GetLine();

	  executeLine.clear(); // clear EOF (for executeLine)
	  executeLine.str(executeLine.str() + cLine + "\n"); // append new line
	}
	
    //    lexer->Parser().interactive();
    theAST = lexer.Get()->Parser().getAST();

  }
  catch( GDLException& e)
    {
      ReportCompileError( e);
      return CC_OK;
    }
  catch( ANTLRException& e)
    {
      std::cerr << "Lexer/Parser exception: " <<  e.getMessage() << endl;
      return CC_OK;
    }

  if( theAST == NULL) return CC_OK;

    // consider line offset
    if( lineOffset > 0)
		AddLineOffset( lineOffset, theAST);

#ifdef GDL_DEBUG
  antlr::print_tree pt;
  cout << "Parser output:" << endl;
  pt.pr_tree(static_cast<antlr::RefAST>(theAST));
  cout << "ExecuteLine: Parser end." << endl;
#endif

  ProgNodeP progAST = NULL;

  RefDNode trAST;
	
  assert( dynamic_cast<EnvUDT*>(callStack.back()) != NULL);
  EnvUDT* env = static_cast<EnvUDT*>(callStack.back());
  int nForLoopsIn = env->NForLoops();
  try
    {
      GDLTreeParser treeParser( callStack.back());
	  
      treeParser.interactive(theAST);

      trAST=treeParser.getAST();

  if( trAST == NULL)
    {
      // normal condition for cmd line procedure calls
      return CC_OK;
    }	

#ifdef GDL_DEBUG
  cout << "Tree parser output (RefDNode):" << endl;
  pt.pr_tree(static_cast<antlr::RefAST>(trAST));
  cout << "ExecuteLine: Tree parser end." << endl;
#endif

	// **************************************
	// this is the call of the ProgNode factory
	// **************************************
    progAST = ProgNode::NewProgNode( trAST);

	assert( dynamic_cast<EnvUDT*>(callStack.back()) != NULL);
    EnvUDT* env = static_cast<EnvUDT*>(callStack.back());
    int nForLoops = ProgNode::NumberForLoops( progAST, nForLoopsIn);
	env->ResizeForLoops( nForLoops);
    }
  catch( GDLException& e)
    {
	  env->ResizeForLoops( nForLoopsIn);
      
      ReportCompileError( e);
      return CC_OK;
    }
  catch( ANTLRException& e)
    {
	  env->ResizeForLoops( nForLoopsIn);
      
      std::cerr << "Compiler exception: " <<  e.getMessage() << endl;
      return CC_OK;
    }
  Guard< ProgNode> progAST_guard( progAST);

  try
    {
      
#ifdef GDL_DEBUG
  cout << "Converted tree (ProgNode):" << endl;
  pt.pr_tree( progAST);
  cout << "end." << endl;
#endif

      RetCode retCode = interactive( progAST);
      
	  env->ResizeForLoops( nForLoopsIn);
      
      // write to journal file
      string actualLine = GetClearActualLine();
      if( actualLine != "") lib::write_journal( actualLine); 
  
      if( retCode == RC_RETURN) return CC_RETURN;
      if( retCode == RC_ABORT) return CC_ABORT;
      return CC_OK;
    }
  catch( GDLException& e)
    {
	  env->ResizeForLoops( nForLoopsIn);
      
      std::cerr << "Unhandled GDL exception: " <<  e.toString() << endl;
      return CC_OK;
    }
  catch( ANTLRException& e)
    {
	  env->ResizeForLoops( nForLoopsIn);
      
      std::cerr << "Interpreter exception: " <<  e.getMessage() << endl;
      return CC_OK;
    }

  return CC_OK;
}
#define GDL_MAX_INPUT_STR_LENGTH 32766 //current limitation of our esteemed model

void KeyboardInputThread() {
  while (1) {
	// patch by Ole, 2017-01-06
	//char ch = getchar(); if (ch==EOF) return NULL;
	int ch = getchar(); //see #1377
	if (ch == EOF) {
	  if( inputstr.size() == 0)  {inputstr.assign("\x04"); return;}
	  else {
		inputstr += '\n'; 
		break;
	  }
	}
	inputstr += ch;
	if (ch == '\n')
	  break;
  }
}

// if readline is not available or !EDIT_INPUT set to zero
char* DInterpreter::NoReadline( const string& prompt) {
  static const size_t inputStrMaxSize = MIN(GDL_MAX_INPUT_STR_LENGTH, inputstr.max_size() / 2); //plenty of room left!!!
  if (isatty(0)) cout << prompt << flush;
  if (feof(stdin)) return NULL;

  std::thread th(KeyboardInputThread);
  std::thread::native_handle_type h = th.native_handle();
  for (;;) {
	GDLEventHandler();
	if (inputstr.size() > inputStrMaxSize) {
	  Warning("Input line is too long for input buffer of " + i2s(inputStrMaxSize) + " characters.");
    // libc++ on Windows uses Win32 threads (no pthread_cancel); exit() below ends all threads.
    #if defined(_WIN32) && defined(_LIBCPP_VERSION)
        (void)h;
    #else
        pthread_cancel(h);
    #endif

	  exit(EXIT_FAILURE);
	}
	//with precedent version, obviously not tested, the eventloop was not active as the exiting test on feof(stdin)
	//was immediately true --- since no keyboard line was ever available!
	if (inputstr.size()) {
	  if (inputstr[inputstr.size() - 1] == '\n') break;
	  if (inputstr == "\x04") { //KeyboardInputThread detected a ^D
		th.join();
		return NULL;
	  }
	}
#ifdef _WIN32
	Sleep(GDL_INPUT_TIMEOUT);
#else
	usleep(GDL_INPUT_TIMEOUT);
#endif
  }
  inputstr = inputstr.substr(0, inputstr.size() - 1); // removes '\n'
  //if (inputstr[inputstr.size() - 1] == '\r')
  //    inputstr = inputstr.substr(0, inputstr.size() - 1); // removes '\r' too, if exists
  char *result = (char*) malloc((inputstr.length() + 1) * sizeof (char));
  strcpy(result, inputstr.c_str()); // copies including terminating '\0'
  inputstr.clear();

  th.join();

  return result;
}

bool  lineEdit = false;
string actualPrompt;

void ControlCHandler(int)
{
  cout << SysVar::MsgPrefix() << "Interrupt encountered." << endl;
  if( lineEdit) cout << actualPrompt /*SysVar::Prompt()*/ /*.c_str()*/ << flush;
  sigControlC = true;
  signal(SIGINT,ControlCHandler);
}
void ChildControlCHandler(int)
{
  sigControlC = true;
  signal(SIGINT,ChildControlCHandler);
}
string DInterpreter::GetLine()
{
  clog << flush; cout << flush;

#if defined(HAVE_LIBREADLINE)
  int edit_input = SysVar::Edit_Input() && isatty(0);
#endif

  string line;
  do {

    char *cline;

	actualPrompt = SysVar::Prompt();

    lineEdit = true;
	//report last math exceptions
	GDLCheckFPExceptionsAtLineLevel();
#if defined(HAVE_LIBREADLINE)
    if (!iAmMaster) cline = NoReadline(actualPrompt);
	else {
    if( edit_input != 0)
      cline = readline(const_cast<char*>(actualPrompt.c_str()));
    else
      cline = NoReadline(actualPrompt);
	}
#else
    
    cline = NoReadline(actualPrompt);
#endif
    
    lineEdit = false;
    sigControlC = false; // reset all control-c which occured during line editing
    
    if( !cline) 
      {
	if (isatty(0)) cout << endl;
	// instead or going out (EXITing) immediately, we go to
	// the "exitgdl" in order to save the history
	// exit( EXIT_SUCCESS); //break; // readline encountered eof
	line="EXIT";
	StrTrim(line);
	break;
      }
    else
    // make a string
    line = cline;
    
#ifndef _MSC_VER
    free(cline);        // done here for compatibility with readline
#endif
  
    StrTrim(line);
  } while( line == "" 
	|| line[0] == ';'); // skip also comment lines (bug #663)
  
#if defined(HAVE_LIBREADLINE)
  // SA: commented out to comply with IDL behaviour- allowing to 
  //     set the history-file length only in the startup file
  //if( edit_input > 20)
  //  {
  //    stifle_history( edit_input);
  //  }

static string lastAdded;
  
  // we would not like to add the current command if is "EXIT" !!
  if ( StrUpCase(line) != "EXIT" && line != lastAdded) {
    // const_cast to make it work with older readline versions
    add_history(const_cast<char*>(line.c_str()));

    lastAdded = line;
  }

/*
cout << "################ " << history_length << endl;
for( int h=0;h<history_length; ++h)
{
HIST_ENTRY *lH = history_get (h);
if( lH != NULL)
	cout << h << ": " << string(lH->line) << endl;
else
	cout << h << ": NULL" << endl;
}
*/
#endif
  
  return line;
}

// reads user input and executes it
// inner loop (called via Control-C, STOP, error)

 RetCode DInterpreter::InnerInterpreterLoop(SizeT lineOffset) {
  ProgNodeP retTreeSave = _retTree;
  ValueGuard<EnvUDT*> promptGuard(promptEnv);
  promptEnv = callStack.back();

  // At a STOP inside EXECUTE, errors in called routines halt as at any prompt.
  // executeEnv is kept: RETURN typed in its routine must only end the EXECUTE.
  ValueGuard<bool> interruptGuard(interruptEnable);
  if (executeEnv) interruptEnable = true;

  for (;;) {
    CommandCode ret = ExecuteLine(nullptr, lineOffset);

    _retTree = retTreeSave; // on return, _retTree should be kept

    if (ret == CC_SKIP) {
      for (int s = 0; s < stepCount; ++s) {
        if (_retTree == NULL)
          break;

        _retTree = _retTree->getNextSibling();
      }
      //       cout << ".SKIP " << stepCount << "   " << _retTree << endl;

      stepCount = 0;
      retTreeSave = _retTree;
      // we stay at the command line here
      if (_retTree == NULL)
        Message("Can't continue from this point.");
      else
        DebugMsg(_retTree, "Skipped to: ");
    } 
    else if (ret == CC_RETURN) return RC_RETURN;
    else if (ret == CC_CONTINUE) return RC_OK;
    else if (ret == CC_STEP) return RC_OK;
  }
}

// used by pyhton module
bool DInterpreter::RunBatch( istream* in)
{
  ValueGuard<bool> guard( interruptEnable);
  interruptEnable = false;

  while( in->good())
    {
      
      try
	{
	  DInterpreter::CommandCode ret=ExecuteLine( in);
	      
	  if( debugMode != DEBUG_CLEAR)
	    {
	      debugMode = DEBUG_CLEAR;
	      return false;
	    }
	}
      catch( RetAllException& retAllEx)
	{
	}
      catch( exception& e)
	{
	  std::cerr << "Batch" << ": Exception: " << e.what() << endl;
	}
      catch (...)
	{	
	  std::cerr << "Batch" << ": Unhandled Error." << endl;
	}
    } // while

  return true;
}

// used for @file
// Note: As long as we are in batch mode we are at $MAIN$
void DInterpreter::ExecuteFile( const string& file)
{
  ifstream in(file.c_str());
  
  if( in.fail())
    Warning( "Error opening file: "+file);

  //  ValueGuard<bool> guard( interruptEnable);
  //  interruptEnable = false;

  bool runCmd = false;
  while( in.good())
    {
      try
 	{
	  if( runCmd)
	    {
	      runCmd = false;
	      RunDelTree();
	    }
	  else
	    {		  
	      DInterpreter::CommandCode ret=ExecuteLine( &in);
	      
	      if( debugMode != DEBUG_CLEAR)
		{
		  debugMode = DEBUG_CLEAR;
		  // Warning( "Prematurely closing batch file: "+startup);
		  break;
		}
	    }
	}
      catch( RetAllException& retAllEx)
	{
        
        //Do nothing, as we are at Main. A RETALL or RESET etc shoul not be harmful. 
//	  runCmd = (retAllEx.Code() == RetAllException::RUN );
//	  if( !runCmd) throw;
	}
      //       catch( exception& e)
      // 	{
      // 	  std::cerr << file << ": Exception: " << e.what() << endl;
      // 	}
      //       catch (...)
      // 	{	
      // 	  std::cerr << file << ": Unhandled Error." << endl;
      // 	}
    } // while
}

// this must be run only from $MAIN$
void DInterpreter::RunDelTree()
{
  auto* mainPro = static_cast<DSubUD*>(callStack[0]->GetPro());
  auto program = mainPro->TakeMainProgram();
  if (!program) return;

  ValueGuard<bool> guard(runningMain);
  runningMain = true;
  call_pro(program.get());
}


// reads user input and executes it
// the main loop

RetCode DInterpreter::InterpreterLoop(const string& startup,
  vector<string>& batch_files, const std::string& statement) {
  // process startup file
  if (startup != "") {
    ifstream in(startup.c_str());

    if (in.fail())
      Warning("Error opening startup file: " + startup);

    ValueGuard<bool> guard(interruptEnable);
    interruptEnable = false;

    bool runCmd = false;
    try {
      while (in.good()) {
        try {
          if (runCmd) {
            runCmd = false;
            RunDelTree();
          } else {
            DInterpreter::CommandCode ret = ExecuteLine(&in);

            if (debugMode != DEBUG_CLEAR) {
              debugMode = DEBUG_CLEAR;
              Warning("Prematurely closing batch file: " + startup);
              break;
            }
          }
        } catch (RetAllException& retAllEx) {
          runCmd = (retAllEx.Code() == RetAllException::RUN);
          if (!runCmd) throw;
        } catch (exception& e) {
          std::cerr << startup << ": Exception: " << e.what() << endl;
        } catch (...) {
          std::cerr << startup << ": Unhandled Error." << endl;
        }
      } // while
    } catch (RetAllException& retAllEx) {
    }
  } // if( startup...

#ifdef USE_MPI
  int myrank = 0;
  int tag = 0;
  char mpi_procedure[256];
  MPI_Status status;
  MPI_Comm_rank(MPI_COMM_WORLD, &myrank);
  int size;
  MPI_Comm_size(MPI_COMM_WORLD, &size);
  if (size > 1) {
    MPI_Recv(mpi_procedure, 256, MPI_CHAR, 0, tag, MPI_COMM_WORLD, &status);

    istringstream istr(StrUpCase(mpi_procedure) + "\n");
    DInterpreter::CommandCode ret = ExecuteLine(&istr);

    MPI_Finalize();
    exit(EXIT_SUCCESS);
  }
#endif

  if (statement.length() > 0) {
    // execute single statement and exit (a new-line is added to statement in gdl.cpp)
    // (e.g. $ gdl -e "print, 'hello world'")
    noInteractive=true;
    istringstream iss(statement, ios_base::out);
    try {
      ExecuteLine(&iss);
    } catch (RetAllException& retAllEx) {
    }
    return RC_OK;
  } else {
    // execute batch files (e.g. $ gdl script.pro)
    // before entering the interactive mode
    for (vector<string>::iterator it = batch_files.begin(); it < batch_files.end(); ++it)
      ExecuteFile(*it);
    batch_files.clear(); // not needed anymore...
  }
  if (iAmMaster) {
#if defined(HAVE_LIBREADLINE)
  // initialize readline (own version - not pythons one)
  // in includefirst.hpp readline is disabled for python_module
  rl_initialize();
  char rlName[] = "GDL";
  rl_readline_name = rlName;
  //Our handler takes too long
  //when editing the command line with ARROW keys. (bug 562). (used also in dinterpreted.cpp )
  //but... without it we have no graphics event handler! FIXME!!! 
  rl_set_keyboard_input_timeout (GDL_INPUT_TIMEOUT);
  rl_event_hook = GDLEventHandler;
  rl_outstream = stderr;
  // Eventually read back the ".gdl" path in user $HOME
  // we do not make one commun function with the save side
  // because on the save side we may need to create the .gdl/ PATH ...
  int result, debug = 0;
#ifdef _WIN32
  char *homeDir = getenv("HOMEPATH");
#else
  char *homeDir = getenv("HOME");
#endif
  if (homeDir != NULL) {
    string pathToGDL_history;
    pathToGDL_history = homeDir;
    AppendIfNeeded(pathToGDL_history, lib::PathSeparator());
    pathToGDL_history = pathToGDL_history + ".gdl";
    string history_filename;
    AppendIfNeeded(pathToGDL_history, lib::PathSeparator());
    history_filename = pathToGDL_history + "history";
    if (debug) cout << "History file name: " << history_filename << endl;

    result = read_history(history_filename.c_str());
    if (debug) {
      if (result == 0) cout << "Successfull reading of "<< history_filename << endl;
      else cout << "Fail to read back "<< history_filename << endl;
    }
  }

  historyIntialized = true;

#endif
  }
  else { 
		  gdl_ipc_ClientSignalsOperationsOK();
       }
  bool runCmd = false; // should tree from $MAIN$ be executed?
  bool continueCmd = false; // .CONTINUE command given already?

  // go into main loop
  for (;;) {
   try {
      if (runCmd) {
        runCmd = false;
        continueCmd = false;
        RunDelTree();
      } else {
        DInterpreter::CommandCode ret = ExecuteLine();
		if (!iAmMaster) {
		  if (ret == CC_OK) gdl_ipc_ClientSendReturn(2,""); 
		  else if (ret == CC_ABORT) gdl_ipc_ClientSendReturn(4,"aborted"); 
		  ret=CC_OK;
		} else {
		  if (ret == CC_ABORT) ret=CC_OK;
        // stop stepping when at main level
        stepCount = 0;
        debugMode = DEBUG_CLEAR;

          if (ret == CC_CONTINUE) {
            if (static_cast<DSubUD*>
                (callStack.back()->GetPro())->GetTree() != NULL) {
              if (continueCmd)
                runCmd = true;
              else {
                cout << SysVar::MsgPrefix() <<
                    "Starting at: $MAIN$" << endl;
                continueCmd = true;
              }
            } else
              cout << SysVar::MsgPrefix() <<
              "Cannot continue from this point." << endl;
          } else if (ret != CC_OK) {
            Message("Can't continue from this point.");
          }
		}
      }
    }    catch (RetAllException& retAllEx) {
      runCmd = (retAllEx.Code() == RetAllException::RUN);
      bool resetCmd = (retAllEx.Code() == RetAllException::RESET);
      bool fullResetCmd = (retAllEx.Code() == RetAllException::FULL_RESET);
      if (resetCmd || fullResetCmd) {
        // Discard heap values while their descriptors are live. Releasing the
        // old $MAIN$, COMMON and system variables can then only drop stale IDs.
        retAllEx.DiscardSessionHeap();
        delete callStack.back();
        callStack.pop_back();
        assert(callStack.empty());

        ResetObjects();
        if (fullResetCmd) {
          lib::ResetDLLs();
          libFunMap.clear();
          PurgeContainer(libFunList);
          libProMap.clear();
          PurgeContainer(libProList);
        }
        // initially done in InitGDL()
        // initializations
        InitObjects();
        // init library functions
        if (fullResetCmd) {
          LibInit();
        }

        // initially done in constructor: setup main level environment
        DPro* mainPro = new DPro(); // $MAIN$  NOT inserted into proList
        EnvUDT* mainEnv = new EnvUDT(NULL, mainPro);
        callStack.push_back(mainEnv); // push main environment (necessary)

        // re-process startup file
        if (startup != "") {
          ifstream in(startup.c_str());

          if (in.fail())
            Warning("Error opening startup file: " + startup);

          ValueGuard<bool> guard(interruptEnable);
          interruptEnable = false;

          bool runCmd = false;
          try {
            while (in.good()) {
              try {
                if (runCmd) {
                  runCmd = false;
                  RunDelTree();
                } else {
                  DInterpreter::CommandCode ret = ExecuteLine(&in);

                  if (debugMode != DEBUG_CLEAR) {
                    debugMode = DEBUG_CLEAR;
                    Warning("Prematurely closing batch file: " + startup);
                    break;
                  }
                }
              } catch (RetAllException& retAllEx) {
                runCmd = (retAllEx.Code() == RetAllException::RUN);
                if (!runCmd) throw;
              } catch (exception& e) {
                std::cerr << startup << ": Exception: " << e.what() << endl;
              } catch (...) {
                std::cerr << startup << ": Unhandled Error." << endl;
              }
            } // while
          } catch (RetAllException& retAllEx) {
          }
        } // if( startup...
      }
    }    catch (exception& e) {
	  if (!iAmMaster) gdl_ipc_ClientSendReturn(3,e.what()); else  std::cerr << "InterpreterLoop: Exception: " << e.what() << endl;
    }    catch (GDLException &e ) {
      if (!iAmMaster) gdl_ipc_ClientSendReturn(3,e.getMessage()); else Warning(e.getMessage());
    }   catch (...) {
	  if (!iAmMaster) gdl_ipc_ClientSendReturn(3,"InterpreterLoop: Unhandled Error." ); else std::cerr << "InterpreterLoop: Unhandled Error." << endl;
    }
  }
}

