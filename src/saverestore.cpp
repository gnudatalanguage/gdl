/***************************************************************************
                          saverestore.cpp  -  GDL library procedure
                             -------------------
    begin                : Dec 10 2017
    copyright            : (C) 2017 by Gilles Duvert

 ***************************************************************************/

/***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include "dinterpreter.hpp"
#include "gdlpath.hpp"
#include <queue>
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#if defined(_WIN32) && !defined(__CYGWIN__)
#include <io.h>
#else
#include <unistd.h>
#endif

#include "print_tree.hpp"

#include <antlr/ASTRefCount.hpp>
#include <antlr/AST.hpp>
#include "dnode.hpp"

//Useful for debugging...
#define DEBUG_SAVERESTORE 0

using namespace std;

const string rectypes[] = {"START_MARKER", //0
  "COMMON_VARIABLE", //1
  "VARIABLE", //2 
  "SYSTEM_VARIABLE", //3
  "", "", "END_MARKER", //6
  "", "", "", "TIMESTAMP", //10
  "", "COMPILED", //12
  "IDENTIFICATION", //13
  "VERSION", //14
  "HEAP_HEADER", //15
  "HEAP_DATA", //16
  "PROMOTE64", //17
  "", "NOTICE", //19
  "DESCRIPTION", //20
  "UNKNOWN", "UNKNOWN", "UNKNOWN", //23
  "GDL Private"};

const int sizeOfType[] = {0, 1, 2, 4, 4, 8, 8, 0, 0, 16,0,0,2,4,8,8};

namespace lib {

  using namespace std;

  // Owns a string allocated by xdr_string() (called with a NULL pointer)
  // and frees it with the XDR library when leaving the scope, whatever the path.
  struct XdrString {
    char* p = nullptr;
    XdrString() = default;
    ~XdrString() {
      if (p) {
        // On libtirpc, xdr_wrapstring limits even XDR_FREE to 9000 bytes.
        // Saved string values can exceed that limit. Free them with xdr_string itself.
        XDR cleanup{};
        cleanup.x_op = XDR_FREE;
        xdr_string(&cleanup, &p, (std::numeric_limits<u_int>::max)());
      }
    }
    XdrString(const XdrString&) = delete;
    XdrString& operator=(const XdrString&) = delete;
  };

enum {
  START_MARKER=0, // Start of SAVE file
  COMMONBLOCK=1, // Block contains a common block definition
  VARIABLE=2, // Block contains variable data
  SYSTEM_VARIABLE=3, // Block contains system variable data
  END_MARKER=6, // End of SAVE file for IDL
  VARSTART=7, //start of variable data
  ARRAYSTART=8,
  STRUCTSTART=9,
  TIMESTAMP=10, //Block contains time stamp information
  COMPILED=12, // Block contains idl semi-compiled? procedure or function
  IDENTIFICATION=13, // Block contains author information
  VERSION_MARKER=14, // Block contains IDL version information
  HEAP_HEADER=15, // Block contains heap index information
  HEAP_DATA=16, // Block contains heap data
  PROMOTE64=17, // Flags start of 64-bit record file offsets
  ARRAYSTART64=18,
  NOTICE=19, // Disclaimer notice
  DESCRIPTION_MARKER=20, //description ?
  GDL_COMPILED = 1789, // revolutionary. Block contains gdl semi-compiled procedure or function
  GDL_END_MARKER = 1790 // Real End of SAVE file for GDL
} Markers;

//should be increased each time the COMPILER CODE (gdlc.g, etc) is modified and the Tokens are changed.
#define GDL_SAVE_ROUTINES_VERSION 3

  using HeapSaveMap = std::map<DPtr, SizeT>;
  static HeapSaveMap heapIndexMapSave; // Sorted heap indexes in the saved header.
  struct RestoredHeapEntry {
    BaseGDL* value;
    DPtr pointer;
  };
  using RestoreHeapMap = std::unordered_map<int32_t, RestoredHeapEntry>;

  // Pass one owns each new heap entry until pass two has decoded its references.
  struct RestoreHeap {
    RestoreHeapMap entries;
    ~RestoreHeap() {
      for (const auto& entry : entries) {
        GDLInterpreter::FreeHeap(entry.second.pointer);
        GDLInterpreter::FreeObjHeap(entry.second.pointer);
      }
    }
  };
  static std::unordered_set<std::string> savedStructNames;
  static std::string saveFileAuthor;
  
  static std::string notice;
  static int32_t format;
  static std::string arch;
  static std::string os;
  static std::string release;

  static bool safetyTested=false;
  static bool isSafe=false;
  
  static bool save_compress=false;
  static FILE* save_fid=NULL;

  
  static u_int64_t ENDOFLIST =   0xFFFFFFFFFFFFFFFF;
//  void writeCData(XDR *xdrs, BaseGDL* var);
//  BaseGDL* readCData(EnvT* e, XDR *xdrs);

  // Some system RPC libraries compute the allocation size (length + NUL) in u_int.
  static constexpr u_int maxXdrStringLength = (std::numeric_limits<u_int>::max)() - 1;

  static bool readXdrString(XDR* xdrs, std::string& value, u_int maxsize = maxXdrStringLength) {
    XdrString decoded;
    if (!xdr_string(xdrs, &decoded.p, std::min(maxsize, maxXdrStringLength)) || !decoded.p)
      return false;
    value.assign(decoded.p);
    return true;
  }

  using RestoredValue = std::unique_ptr<BaseGDL, GDLValueDeleter>;

//  write a copy of the SemiCompiledCode stored along with any new compiled routine.

  void wr_writeNode(const sccstruct& savenode, XDR* xdrs) {
    auto writeUInt = [xdrs](u_int value) { return xdr_u_int(xdrs, &value); };
	//write node index:
	writeUInt(savenode.node);
	//write right index:
	writeUInt(savenode.right);
	//write down index:
	writeUInt(savenode.down);
	//other infos
    writeUInt(savenode.nodeType); //ttype
	u_int l = (savenode.Text).length();
	xdr_u_int(xdrs, &l);
	char *t = (char*) (savenode.Text).c_str();
	xdr_string(xdrs, &t, l); //TEXT
	writeUInt(savenode.ligne); //LineNUM
	writeUInt(savenode.flags);
	int varType = 0;
	if (savenode.var!=NULL) {
	  varType = savenode.var->Type(); //will be 0 otherwise
	}
	xdr_int32_t(xdrs, &varType);
	if (varType > 0) {
	  switch (varType) {
	  case GDL_FLOAT:
	  {
		DFloat f = (*static_cast<DFloatGDL*> (savenode.var.get()))[0];
		xdr_float(xdrs, &f);
		break;
	  }
	  case GDL_DOUBLE:
	  {
		DDouble d = (*static_cast<DDoubleGDL*> (savenode.var.get()))[0];
		xdr_double(xdrs, & d);
		break;
	  }
		//		case GDL_COMPLEX: //should not happen
		//		case GDL_COMPLEXDBL:
	  case GDL_ULONG64:
	  {
		u_int64_t ul6 = (*static_cast<DULong64GDL*> (savenode.var.get()))[0];
		xdr_uint64_t(xdrs, & ul6);
		break;
	  }
	  case GDL_LONG64:
	  {
		int64_t l6 = (*static_cast<DLong64GDL*> (savenode.var.get()))[0];
		xdr_int64_t(xdrs, & l6);
		break;
	  }
	  case GDL_BYTE:
	  {
		DByte b = (*static_cast<DByteGDL*> (savenode.var.get()))[0];
		xdr_u_char(xdrs, & b);
		break;
	  }
	  case GDL_INT:
	  {
		DInt i = (*static_cast<DIntGDL*> (savenode.var.get()))[0];
		xdr_short(xdrs, & i);
		break;
	  }
	  case GDL_UINT:
	  {
		DUInt ui = (*static_cast<DUIntGDL*> (savenode.var.get()))[0];
		xdr_u_short(xdrs, & ui);
		break;
	  }
	  case GDL_LONG:
	  {
		int32_t l = (*static_cast<DLongGDL*> (savenode.var.get()))[0];
		xdr_int32_t(xdrs, & l);
		break;
	  }
	  case GDL_ULONG:
	  {
		u_int32_t ul = (*static_cast<DULongGDL*> (savenode.var.get()))[0];
		xdr_uint32_t(xdrs, & ul);
		break;
	  }
	  case GDL_STRING:
	  {
		DString s = (*static_cast<DStringGDL*> (savenode.var.get()))[0];
		u_int l = s.length();
		char* c = (char*) s.c_str();
		xdr_string(xdrs, &c, l);
		break;
	  }
	  case GDL_UNDEF:
		break;
	  default: std::cerr << "unsupported constant var in procedure code :" << varType;
	  }
	}
  } 



  struct savenodestruct {
	u_int nodeType = 0;
	u_int ligne = 0;
	u_int flags = 0;
	u_int64_t node = 0;
	u_int64_t right = 0;
	u_int64_t down = 0;
	RestoredValue var;
	std::string Text;
  };

  bool rd_readNode(EnvT*e, XDR* xdrs, std::vector<savenodestruct> &nodes) {
	//read node marker. if END,return
	savenodestruct savenode;
	// address is not that simple to retrieve. The address is what ' std::cout<<this " prints, and it is NOT easy to get it right. 'This is the way'.
	//read node address:
	u_int node=0;
	if (!xdr_u_int(xdrs, & node)) throw GDLException("Error reading saved routine.");
	if (node == 0xFFFFFFFF) return false;
	savenode.node=node;
	//read right address:
	if (!xdr_u_int(xdrs, & node)) throw GDLException("Error reading saved routine.");
	savenode.right=node;
	//read down address:
	if (!xdr_u_int(xdrs, & node)) throw GDLException("Error reading saved routine.");
	savenode.down=node;
	if (!xdr_u_int(xdrs, &savenode.nodeType)) throw GDLException("Error reading saved routine.");
	//read text length
	u_int l = 0;
	if (!xdr_u_int(xdrs, &l)) throw GDLException("Error reading saved routine.");
	//read text
	if (!readXdrString(xdrs, savenode.Text, l))
	  throw GDLException("Error reading saved routine text.");
	if (!xdr_u_int(xdrs, &savenode.ligne)) throw GDLException("Error reading saved routine."); //LineNUM
	// the 'flags' are an union of ints, with different meanings depending on the actual node
	if (!xdr_u_int(xdrs, &savenode.flags)) throw GDLException("Error reading saved routine.");
	u_int varType = 0;
	if (!xdr_u_int(xdrs, &varType)) throw GDLException("Error reading saved routine."); //get VarType
	if (varType > 0) {
	  switch (varType) {
	  case GDL_FLOAT:
	  {
		DFloat f = 0;
		if (!xdr_float(xdrs, &f)) throw GDLException("Error reading saved routine.");
		savenode.var.reset(new DFloatGDL(f));
		break;
	  }
	  case GDL_DOUBLE:
	  {
		DDouble d = 0;
		if (!xdr_double(xdrs, & d)) throw GDLException("Error reading saved routine.");
		savenode.var.reset(new DDoubleGDL(d));
		break;
	  }
		//		case GDL_COMPLEX:
		//		case GDL_COMPLEXDBL:
	  case GDL_ULONG64:
	  {
		u_int64_t ul6 = 0;
		if (!xdr_uint64_t(xdrs, & ul6)) throw GDLException("Error reading saved routine.");
		savenode.var.reset(new DULong64GDL(ul6));
		break;
	  }
	  case GDL_LONG64:
	  {
		int64_t l6 = 0;
		if (!xdr_int64_t(xdrs, & l6)) throw GDLException("Error reading saved routine.");
		savenode.var.reset(new DLong64GDL(l6));
		break;
	  }
	  case GDL_BYTE:
	  {
		DByte b = 0;
		if (!xdr_u_char(xdrs, & b)) throw GDLException("Error reading saved routine.");
		savenode.var.reset(new DByteGDL(b));
		break;
	  }
	  case GDL_INT:
	  {
		DInt i = 0;
		if (!xdr_short(xdrs, & i)) throw GDLException("Error reading saved routine.");
		savenode.var.reset(new DIntGDL(i));
		break;
	  }
	  case GDL_UINT:
	  {
		DUInt ui = 0;
		if (!xdr_u_short(xdrs, & ui)) throw GDLException("Error reading saved routine.");
		savenode.var.reset(new DUIntGDL(ui));
		break;
	  }
	  case GDL_LONG:
	  {
		int32_t l = 0;
		if (!xdr_int32_t(xdrs, & l)) throw GDLException("Error reading saved routine.");
		savenode.var.reset(new DLongGDL(l));
		break;
	  }
	  case GDL_ULONG:
	  {
		u_int32_t ul = 0;
		if (!xdr_uint32_t(xdrs, & ul)) throw GDLException("Error reading saved routine.");
		savenode.var.reset(new DULongGDL(ul));
		break;
	  }
	  case GDL_STRING:
	  {
		std::string value;
		if (!readXdrString(xdrs, value))
		  throw GDLException("Error reading saved string literal.");
		savenode.var.reset(new DStringGDL(value));
		break;
	  }
	  default:
		break;
	  }
	}
//	  std::cerr<<"["<<savenode.nodeType<< ":";
//	  if (savenode.var!=NULL) std::cerr<<savenode.var->NBytes();
//	  std::cerr<<"]"<<savenode.Text<<"("<<savenode.ligne<<")"<<std::hex<<savenode.node<<"->"<<savenode.right<<" !"<<savenode.down<<std::dec<<std::endl;
	nodes.push_back(std::move(savenode));
	return true;

  } 

  void rd_tree(EnvT* e, XDR* xdrs) {
	std::vector<savenodestruct> nodes;
	bool ok;
	do {
	  ok = rd_readNode(e, xdrs, nodes);
	}	while (ok) ;

    if (nodes.empty()) throw GDLException("Empty saved routine.");
    for (const auto& node : nodes) {
      if (node.down > nodes.size() || node.right > nodes.size())
        throw GDLException("Invalid node link in saved routine.");
    }

	//make RefDNode vector
	std::vector<RefDNode> vrefdnodes;
	vrefdnodes.reserve(nodes.size());
	for (auto& node : nodes) {
	  RefDNode rdnode = RefDNode(new DNode);
	  rdnode->initialize(node.nodeType, node.Text);
	  rdnode->ResetCData(node.var.release());
	  rdnode->SetLine(node.ligne);
	  rdnode->SetCompileOpt(node.flags);
	  vrefdnodes.push_back(rdnode);
	}

	//update dnodes links:
	for (size_t i = 0; i < nodes.size(); ++i) {
	  if (nodes[i].down != 0) vrefdnodes[i].get()->setFirstChild(vrefdnodes[nodes[i].down - 1].get());
	  if (nodes[i].right != 0) vrefdnodes[i].get()->setNextSibling(vrefdnodes[nodes[i].right - 1].get());
	}
	DNode* root = vrefdnodes[0].get();
	GDLInterpreter::CompileSaveFile(root);
  } 
  
  struct XdrFileCloser {
    void operator()(FILE* file) const noexcept {
#ifndef _WIN32
      funlockfile(file);
#endif
      fclose(file);
    }
  };

  using XdrFile = std::unique_ptr<FILE, XdrFileCloser>;

  static XdrFile fopenLocked(const char* name, const char* mode) {
    XdrFile file(fopen(name, mode));
#ifndef _WIN32
    // Holding the lock avoids repeated atomic stdio locking on glibc once
    // worker threads exist, including for the remaining small XDR transfers.
    if (file) flockfile(file.get());
#endif
    return file;
  }

  // Absolute SAVE record offsets are unsigned on disk. The CRT takes signed offsets.
  static auto tellFile(FILE* file) {
#if defined(_WIN32) && !defined(__CYGWIN__)
    return _ftelli64(file);
#else
    return ftello(file);
#endif
  }

  static bool seekFile(FILE* file, uint64_t offset, int origin = SEEK_SET) {
    using Offset = decltype(tellFile(file));
    if (offset > static_cast<uint64_t>((std::numeric_limits<Offset>::max)())) return false;
#if defined(_WIN32) && !defined(__CYGWIN__)
    return _fseeki64(file, static_cast<Offset>(offset), origin) == 0;
#else
    return fseeko(file, static_cast<Offset>(offset), origin) == 0;
#endif
  }

  struct SaveWriteError {
    const char* message;
  };

  static uint64_t savePosition() {
    const auto position = tellFile(save_fid);
    if (position < 0) throw SaveWriteError{"Error determining SAVE file position."};
    return static_cast<uint64_t>(position);
  }

  static void seekSaveFile(uint64_t offset) {
    if (!seekFile(save_fid, offset)) throw SaveWriteError{"Error seeking in SAVE file."};
  }

//this is the routined used by IDL as per the documentation.

  bool_t xdr_complex(XDR *xdrs, DComplex *p) {
    return (xdr_float(xdrs, reinterpret_cast<float *> (p)) && xdr_float(xdrs, reinterpret_cast<float *> (p) + 1));
  }
  //this is the routined used by IDL as per the documentation.

  bool_t xdr_dcomplex(XDR *xdrs, DComplexDbl *p) {
    return (xdr_double(xdrs, reinterpret_cast<double *> (p)) && xdr_double(xdrs, reinterpret_cast<double *> (p) + 1));
  }
  

  bool getTimeUserHost(XDR* xdrs, std::string& date, std::string& user, std::string& host) {
    int32_t reserved;
    for (int i = 0; i < 256; ++i)
      if (!xdr_int32_t(xdrs, &reserved)) return false;
    return readXdrString(xdrs, date, 2048) && readXdrString(xdrs, user, 2048) &&
           readXdrString(xdrs, host, 2048);
  }
  
  //we write only "normal" (i.e. no PROMOTE64) headers
  inline u_int64_t writeNewRecordHeader(XDR *xdrs, int code){
    int32_t rectype=code;    
    xdr_int32_t(xdrs, &rectype); //-16
    u_int32_t ptrs0=0;
    u_int32_t ptrs1=0;
    xdr_uint32_t(xdrs, &ptrs0); //-12 //void, to be updated
    xdr_uint32_t(xdrs, &ptrs1); //-8
    int32_t UnknownLong=0;
    xdr_int32_t(xdrs, &UnknownLong);
    return savePosition(); //end of header
  }

  inline u_int64_t updateNewRecordHeader(XDR *xdrs, u_int64_t cur) {
    u_int64_t next = savePosition();
    //dirty trick for compression: write uncompressed, rewind, read what was just written, compress, write over, reset positions.
    if (save_compress)
    {
      u_int64_t uLength = next - cur;
      const uLong cLengthBound = compressBound(uLength);
      if (uLength > (std::numeric_limits<u_int>::max)() || cLengthBound < uLength)
        throw SaveWriteError{"Compressed SAVE record is too large."};
      uLong cLength = cLengthBound;
      std::unique_ptr<char[]> uncompressedBuffer(new char[uLength]);
      char* uncompressed = uncompressedBuffer.get();
      seekSaveFile(cur);
      size_t retval = fread(uncompressed, 1, uLength, save_fid);
      if (retval != uLength) throw SaveWriteError{"Error reading SAVE record for compression."};
      std::unique_ptr<char[]> compressedBuffer(new char[cLength]);
      char* compressed = compressedBuffer.get();
      // Deflate
      if (compress2((Bytef *) compressed, &cLength, (Bytef *) uncompressed, uLength, Z_BEST_SPEED) != Z_OK ||
          cLength > (std::numeric_limits<u_int>::max)())
        throw SaveWriteError{"Error compressing SAVE record."};
      //cLength is the good length now.
      seekSaveFile(cur);
      if (!xdr_opaque(xdrs, compressed, cLength)) throw SaveWriteError{"Error writing compressed SAVE record."};
      next = cur+cLength;
      seekSaveFile(next);
      //if (next!=(cur+cLength)) cerr<<"problem:"<<cur+cLength<<":"<<next<<"\n";
    }
    seekSaveFile(cur - 12);
    // The low 32-bit word comes first. XDR encodes each word in network byte order.
    uint32_t low = static_cast<uint32_t>(next);
    uint32_t high = static_cast<uint32_t>(next >> 32);
    if (!xdr_uint32_t(xdrs, &low) || !xdr_uint32_t(xdrs, &high))
      throw SaveWriteError{"Error writing SAVE record offset."};
    seekSaveFile(next);
    return next;
  }  
  
  u_int64_t writeTimeUserHost(XDR *xdrs, char* FileDatestring, char* FileUser, char* FileHost) {
    u_int64_t cur=writeNewRecordHeader(xdrs, TIMESTAMP);
    int32_t UnknownLong=0;
    for (int i = 0; i < 256; ++i) if (!xdr_int32_t(xdrs, &UnknownLong)) cerr << "write error" << endl;
    if (!xdr_string(xdrs, &FileDatestring, strlen(FileDatestring))) cerr << "write error" << endl;
    if (!xdr_string(xdrs, &FileUser, strlen(FileUser))) cerr << "write error" << endl;
    if (!xdr_string(xdrs, &FileHost, strlen(FileHost))) cerr << "write error" << endl;
    u_int64_t next=updateNewRecordHeader(xdrs, cur);
    return next;
  }
  
  u_int64_t writeEnd(XDR *xdrs) {
    u_int64_t cur=writeNewRecordHeader(xdrs, END_MARKER);
    return cur;
  }
  
  u_int64_t writeGDLEnd(XDR *xdrs) {
    u_int64_t cur=writeNewRecordHeader(xdrs, GDL_END_MARKER);
    return cur;
  }  //user-defined Sub

  u_int64_t writeDSubUD(XDR *xdrs, DSubUD* p, bool isPro) {
	u_int64_t cur = writeNewRecordHeader(xdrs, GDL_COMPILED);
	//write file name
	std::string name = p->ObjectName();
	u_int len = name.size();
	//PRO/FUN name 
	const char* cname = name.c_str();
	xdr_string(xdrs, (char**) &cname, len);
	// FUN (0) or PRO (1)
	int32_t proorfun=isPro;
	xdr_int32_t(xdrs, & proorfun);
	//the SemiCompiledCode
	for (const auto& node : *p->GetSCC()) {
	  wr_writeNode(node, xdrs);
	}
	//finish by ENDOFLIST address
	xdr_uint64_t(xdrs, &ENDOFLIST); //ENDOFLIST
	return updateNewRecordHeader(xdrs, cur);
  }

  //user-defined Sub

  int getDSubUD(EnvT*e, XDR *xdrs, bool verbose, bool skipIfExist) {
	//get pro name
	std::string name;
	if (!readXdrString(xdrs, name, 4096)) return 0;
//	std::cerr<<"getting "<<name<<std::endl;
	// PRO or FUN?
	int32_t isPro=0;
	xdr_int32_t(xdrs, &isPro);
	//check if present
	bool already_present=false;
	DSubUD * present=NULL;
	if (isPro == 1) {
      DPro *p=GetDPro(name); if (p) { 
        already_present = true;
		present = p;
      }
	  //if existing and skipIfExist set, just ignore:
	  if (skipIfExist && already_present) return 1;
	  //check if active
	  EnvStackT& cS = GDLInterpreter::CallStack();
	  SizeT stSz = cS.size();
	  for (SizeT i = 1; i < stSz; ++i) // i=1: skip $MAIN$
	  {
		if (cS[ i]->GetPro() == present) {
		  Warning("Procedure " + name + " can't be restored while active.");
		  return 1;
		}
	  }
	  rd_tree(e, xdrs);

	  if (verbose) Message("RESTORE: Restored procedure: " + name +".");
	  return 1;
	} else if (isPro == 0) {
      DFun *f=GetDFun(name); if (f) { 
        already_present = true;
		present = f;
      }
	  //if existing and skipIfExist set, just ignore:
	  if (skipIfExist && already_present)  return 1;
	  //check if active
	  EnvStackT& cS = GDLInterpreter::CallStack();
	  SizeT stSz = cS.size();
	  for (SizeT i = 1; i < stSz; ++i) // i=1: skip $MAIN$
	  {
		if (cS[ i]->GetPro() == present)
		{
		  Warning("Function "+name+" can't be restored while active.");
		  return 1;
		}
	  }
	  rd_tree(e,xdrs);

	if (verbose) Message("RESTORE: Restored function: " + name+".");
	  return 1;
	} else Message("Error in SAVE file, please report.");
	return 0;
  }
  
  int getVersion(XDR* xdrs) {
    if (!xdr_int32_t(xdrs, &format)) return 0;
    //    cerr << "Format: " << format << endl;
    if (!readXdrString(xdrs, arch, 2048)) return 0;
    //    cerr << arch << endl;
    if (!readXdrString(xdrs, os, 2048)) return 0;
    //    cerr << os << endl;
    if (!readXdrString(xdrs, release, 2048)) return 0;
    //    cerr << release << endl;
    return 1;
  }
  
  u_int64_t writeVersion(XDR* xdrs, int32_t *format, char* arch, char* os , char* release) {
    u_int64_t cur=writeNewRecordHeader(xdrs, VERSION_MARKER);
    xdr_int32_t(xdrs, format);
    xdr_string(xdrs, &arch, strlen(arch));
    xdr_string(xdrs, &os, strlen(os));
    xdr_string(xdrs, &release, strlen(release));
    u_int64_t next=updateNewRecordHeader(xdrs, cur);
    return next;
  }
  
  int getNotice(XDR* xdrs) {
    if (!readXdrString(xdrs, notice, 20480)) return 0;
//    cerr << notice << endl;
    return 1;
  }
  
  u_int64_t writeNotice(XDR* xdrs, char* notice) {
    u_int64_t cur=writeNewRecordHeader(xdrs, NOTICE);
    xdr_string(xdrs, &notice, strlen(notice));
    u_int64_t next=updateNewRecordHeader(xdrs, cur);
    return next;
  }

  std::string getDescription(XDR *xdrs) {
    int32_t length = 0;
    if (!xdr_int32_t(xdrs, &length)) cerr << "error reading description string length" << endl;
    std::string description;
    if (length > 0 && !readXdrString(xdrs, description, length)) cerr << "error getting string" << endl;
    return description;
  }

  u_int64_t writeDescription(XDR *xdrs, char* descr) {
    u_int64_t cur=writeNewRecordHeader(xdrs, DESCRIPTION_MARKER);
    int32_t length = strlen(descr);
    if (!xdr_int32_t(xdrs, &length)) cerr << "error writing description string length" << endl;
    if (!xdr_string(xdrs, &descr, length)) cerr << "error writing string" << endl;
    u_int64_t next=updateNewRecordHeader(xdrs, cur);
    return next;
   }

  int getIdentification(XDR *xdrs) {
    if (!readXdrString(xdrs, saveFileAuthor, 2048)) return 0;
    //    cerr << author << endl;
    std::string title;
    if (!readXdrString(xdrs, title, 2048)) return 0;
    //    cerr << title << endl;
    std::string otherinfo;
    if (!readXdrString(xdrs, otherinfo, 2048)) return 0;
    //    cerr << otherinfo << endl;
    return 1;
  }
  
  u_int64_t writeIdentification(XDR *xdrs, char *saveFileAuthor, char* title, char* otherinfo ) {
    u_int64_t cur=writeNewRecordHeader(xdrs, IDENTIFICATION);
    xdr_string(xdrs, &saveFileAuthor, strlen(saveFileAuthor));
    xdr_string(xdrs, &title, strlen(title) );
    xdr_string(xdrs, &otherinfo, strlen(otherinfo) );
    u_int64_t next=updateNewRecordHeader(xdrs, cur);
    return next;
  }
  
  std::unique_ptr<dimension> getArrDesc64(XDR* xdrs) {
    if (DEBUG_SAVERESTORE) cerr << "get 64-Bits Array descriptor ," ;
    int64_t UnknownLong;
    if (!xdr_int64_t(xdrs, &UnknownLong)) return nullptr;
    int64_t nbytes;
    if (!xdr_int64_t(xdrs, &nbytes)) return nullptr;
    int64_t nEl;
    if (!xdr_int64_t(xdrs, &nEl)) return nullptr;
    int32_t nDims;
    if (!xdr_int32_t(xdrs, &nDims)) return nullptr; //on 32 bits
    if (!xdr_int64_t(xdrs, &UnknownLong)) return nullptr; //ignored as we ignore the 2x32 bits integers in the other version.
    if (DEBUG_SAVERESTORE) cerr << "nbytes:" << nbytes << " ,nEl:" << nEl << ", nDims:" << nDims<<" ";
    int64_t dims[8];
    if (!xdr_vector(xdrs, (char*) dims, 8, sizeof (int64_t), (xdrproc_t) xdr_int64_t)) return nullptr;
    SizeT k = dims[0];
    auto theDim = std::make_unique<dimension>(k);
    for (int i = 1; i < 8; ++i)
    {
      k = dims[i];
      *theDim << k;
    }
    theDim->Purge();
    if (DEBUG_SAVERESTORE) cerr<<*theDim<<endl;
    return theDim;
  }

  std::unique_ptr<dimension> getArrDesc(XDR* xdrs) {
    if (DEBUG_SAVERESTORE) cerr << "get standard 32-Bits Array descriptor ," ;
    int32_t arrstart;
    int32_t UnknownLong;
    if (!xdr_int32_t(xdrs, &arrstart)) return nullptr;
    if (arrstart != ARRAYSTART && arrstart != ARRAYSTART64) //'10'o and '22'o
    {
      cerr << "array is not a array! abort." << endl;
      return nullptr;
    }
    if (arrstart == ARRAYSTART64) return getArrDesc64(xdrs); //as the rest is specially coded on 8 bytes.
    
    if (!xdr_int32_t(xdrs, &UnknownLong)) return nullptr;
    int32_t nbytes;
    if (!xdr_int32_t(xdrs, &nbytes)) return nullptr;
    int32_t nEl;
    if (!xdr_int32_t(xdrs, &nEl)) return nullptr;
    int32_t nDims;
    if (!xdr_int32_t(xdrs, &nDims)) return nullptr;
    if (!xdr_int32_t(xdrs, &UnknownLong)) return nullptr;
    if (!xdr_int32_t(xdrs, &UnknownLong)) return nullptr;
    int32_t nmax;
    if (!xdr_int32_t(xdrs, &nmax)) return nullptr;
    if (DEBUG_SAVERESTORE) cerr << "nbytes:" << nbytes << " ,nEl:" << nEl << ", nDims:" << nDims<<" ";
    if (nmax < 1 || nmax > MAXRANK) return nullptr;
    int32_t dims[MAXRANK];
    if (!xdr_vector(xdrs, (char*) dims, nmax, sizeof (int32_t), (xdrproc_t) xdr_int32_t)) return nullptr;
    SizeT k = dims[0];
    auto theDim = std::make_unique<dimension>(k);
    for (int i = 1; i < nmax; ++i)
    {
      k = dims[i];
      *theDim << k;
    }
    theDim->Purge();
    if (DEBUG_SAVERESTORE)    cerr<<*theDim<<endl;
    return theDim;
  }

  void writeArrDesc64(XDR* xdrs, BaseGDL* var) {
    int32_t arrstart=ARRAYSTART64;
    xdr_int32_t(xdrs, &arrstart);
    //very important:
    int64_t typeLength=sizeOfType[var->Type()];
    if (var->Type()==GDL_STRING) typeLength=(var->NBytes()/var->N_Elements())-1;
    if (typeLength==0) typeLength=(var->NBytes());
    xdr_int64_t(xdrs, &typeLength);
    int64_t nbytes=var->NBytes();
    xdr_int64_t(xdrs, &nbytes);
    int64_t nEl=var->N_Elements();
    xdr_int64_t(xdrs, &nEl);
    int32_t nDims=var->Rank();
    if (nDims==0 && var->Type()==GDL_STRUCT ) nDims=1;
    xdr_int32_t(xdrs, &nDims);
    int32_t UnknownLong=0;
    xdr_int32_t(xdrs, &UnknownLong);
    xdr_int32_t(xdrs, &UnknownLong);
    int64_t nmax=8;
    int64_t dims[nmax];
    for (int i=0; i < nmax; ++i) dims[i]=1; //yes.
    // not written xdr_int32_t(xdrs, &nmax);
    for (int i=0; i < nDims; ++i) if (var->Dim(i) > 0) dims[i]=var->Dim(i);
    if (DEBUG_SAVERESTORE) std::cerr<<var->Dim()<<std::endl;
    xdr_vector(xdrs, (char*) dims, nmax, sizeof (int64_t), (xdrproc_t) xdr_int64_t);
  }

  void writeArrDesc32(XDR* xdrs, BaseGDL* var) {
    int32_t arrstart=ARRAYSTART;
    xdr_int32_t(xdrs, &arrstart);
    //very important:
    int32_t typeLength=sizeOfType[var->Type()];
    if (var->Type()==GDL_STRING) typeLength=(var->NBytes()/var->N_Elements())-1;
    if (typeLength==0) typeLength=(var->NBytes());
    xdr_int32_t(xdrs, &typeLength);
    int32_t nbytes=var->NBytes();
    xdr_int32_t(xdrs, &nbytes);
    int32_t nEl=var->N_Elements();
    xdr_int32_t(xdrs, &nEl);
    int32_t nDims=var->Rank();
    if (nDims==0 && var->Type()==GDL_STRUCT ) nDims=1;
    xdr_int32_t(xdrs, &nDims);
    int32_t UnknownLong=0;
    xdr_int32_t(xdrs, &UnknownLong);
    xdr_int32_t(xdrs, &UnknownLong);
    int32_t nmax=8;
    int32_t dims[nmax];
    for (int i=0; i < nmax; ++i) dims[i]=1; //yes.
    xdr_int32_t(xdrs, &nmax);
    for (int i=0; i < nDims; ++i) if (var->Dim(i) > 0) dims[i]=var->Dim(i);
    if (DEBUG_SAVERESTORE) std::cerr<<var->Dim()<<std::endl;
    xdr_vector(xdrs, (char*) dims, nmax, sizeof (int32_t), (xdrproc_t) xdr_int32_t);
  }
  
  void writeArrDesc(XDR* xdrs, BaseGDL* var) {
    //very important check total size and switch if size is >2GO. 
    //Warning do not use a SizeT as typelength as this does not like negative values returned by for 0 length strings
    DLong64 typeLength=sizeOfType[var->Type()];
    if (var->Type()==GDL_STRING) typeLength=(var->NBytes()/var->N_Elements()); 
    SizeT nEl=var->N_Elements();
    if (nEl*typeLength > 2000000000ULL) writeArrDesc64(xdrs,var); else writeArrDesc32(xdrs,var);
  }
  
  int defineCommonBlock(EnvT* e, XDR* xdrs, int verboselevel) {
    int32_t ncommonvars;
    if (!xdr_int32_t(xdrs, &ncommonvars)) return 0;
    if (ncommonvars < 0) return 0;
    std::string commonname;
    if (!readXdrString(xdrs, commonname, 2048)) return 0;
    std::vector<std::string> varnames;
    for (int i = 0; i < ncommonvars; ++i) {
      std::string name;
      if (!readXdrString(xdrs, name, 2048)) return 0;
      varnames.push_back(std::move(name));
    }

    if (verboselevel>1){
      cerr << "Common " << commonname << " consists of the following variables:" << endl;
      for (const auto& name : varnames) cerr << name << ",";
      cerr << endl;
    }
    //populate common block

    //behaviour is: if one of these variables already exist, the whole common is not defined, and
    //the common variables become just normal variables:

    EnvStackT& callStack = e->Interpreter()->CallStack();
    int32_t curlevnum = callStack.size();
    DSubUD* pro = static_cast<DSubUD*> (callStack[curlevnum - 1]->GetPro());

    for (const auto& varName : varnames)
    {
      if (pro->FindVar(varName) >= 0)
      {
        Message(varName + " is already defined with a conflicting definition.");
        return 1; //this should not produce an error.
      }
    }

    std::string commonName = commonname;

    if (pro->Common(commonName) == NULL)
    { //does not exist: create
      DCommon* newCommon = new DCommon(commonName);
      pro->AddCommon(newCommon);
      if (verboselevel>0) Message("Restored common block: " + commonName);
    }
    commonName.clear();
    DCommonBase* currentcommon = pro->Common(std::string(commonname));
    for (const auto& varName : varnames)
    {
      if (!currentcommon->Find(varName)) currentcommon->AddVar(varName);
    }

    return 1;
  }
  
  DStructGDL* getDStruct(EnvT* e, XDR* xdrs, dimension* inputdims, bool &isObjStruct) {
    isObjStruct=false;
    int32_t structstart;
    if (!xdr_int32_t(xdrs, &structstart)) return NULL;
    if (structstart != STRUCTSTART)
    {
      cerr << "structure is not a structure! abort." << endl;
      return NULL;
    }
    std::string structname;
    if (!readXdrString(xdrs, structname, 2048)) return NULL;
    int32_t structure_def_flags;
    if (!xdr_int32_t(xdrs, &structure_def_flags)) return NULL;
    bool ispredef = false; //ispredef means that this struct has been already defined inside the save file,
    // but its definition may clash with an existing definition already made in GDL previous to the RESTORE command.
    if (structure_def_flags & 0x01)
    {
      ispredef = true;
    }
    bool unknown_flag = false;
    bool is_super = false;
    bool inherits = false;
    if (structure_def_flags & 0x08)
    {
      unknown_flag = true;
    }
    if (structure_def_flags & 0x02)
    {
      inherits = true;
    }
    if (structure_def_flags & 0x04)
    {
      is_super = true;
    }
    
    if (is_super || inherits) isObjStruct=true;
    if (DEBUG_SAVERESTORE) {
     if (isObjStruct) {
       cerr<<std::hex<<structure_def_flags<<std::dec<<std::endl;
       cerr << "Object name:\"" << structname << "\"";
       if (inherits) cerr << ", inherits";
       if (is_super) cerr << ", is a Superclass";
     } else {
       cerr << "Structure name:\"" << structname << "\"";
     }
     if (unknown_flag) cerr << ", is tagged by unknown flag 0x08";
     if (ispredef) cerr << ", is already defined";
     cerr<<endl;
    }

    int32_t ntags;
    if (!xdr_int32_t(xdrs, &ntags)) return NULL;
    if (ntags < 0) return NULL;
    int32_t struct_nbytes;
    if (!xdr_int32_t(xdrs, &struct_nbytes)) return NULL;
    //if predef == 1 this ends the Struct_desc, meaning that the definition of such a
    //structure has already been presented and we should reuse it.
    // otherwise, we define the structure using the following entries:
    if (ispredef) {
      std::string name = std::string(structname);
      //beautify
      assert(name != "$truct") ; // named struct
        name = StrUpCase(name);
      if( name == "IDL_OBJECT") name = GDL_OBJECT_NAME; // replacement also done in GDLParser
      if( name == "IDL_CONTAINER") name = GDL_CONTAINER_NAME; // replacement also done in GDLParser
      DStructDesc* desc = e->Interpreter()->GetStruct(name, e->CallingNode()); //will throw if does not exist.
      return new DStructGDL(desc, *inputdims);

    } else {

      //definition of a new structure or class. Structure, if named, may be different from already existing (prior to RESTORE): clash!
      //this is why the "RELAXED" option of RESTORE exists.
      // Besides, if we create an Object, (a named structure) it is necessary to check wether it can be defined using XXXX__define.pro
      // and if this definition is in accordance with the structure defined here, i.e., in the save file.
      //TAG_DESC repated ntags times:
      std::vector<int32_t> tag_typecode(ntags), tag_flag(ntags);
      std::vector<std::string> tag_name(ntags);
      for (int i = 0; i < ntags; ++i)
      {
        //TAG_DESC:
        int32_t offset;
        if (!xdr_int32_t(xdrs, &offset) || !xdr_int32_t(xdrs, &tag_typecode[i]) ||
            !xdr_int32_t(xdrs, &tag_flag[i])) return nullptr;
      }
      for (int i = 0; i < ntags; ++i)
      {
        //TAGNAMES x NTAGS:
        if (!readXdrString(xdrs, tag_name[i], 2048)) return nullptr;
      }

      int32_t narrays = 0;
      for (int i = 0; i < ntags; ++i) if (tag_flag[i] & 0x04) narrays++;
      std::vector<dimension> tagdimensions;
      tagdimensions.reserve(narrays);
      //if there are any tag flags indicating the tag is an array, read the ARRDESC
      for (int i = 0; i < narrays; ++i)
      {
        auto dims = getArrDesc(xdrs);
        if (!dims) return NULL;
        tagdimensions.push_back(*dims);
      }

      std::string stru_name = std::string(structname);
      if( stru_name == "IDL_OBJECT") stru_name = GDL_OBJECT_NAME; // replacement also done in GDLParser
      if( stru_name == "IDL_CONTAINER") stru_name = GDL_CONTAINER_NAME; // replacement also done in GDLParser
      DStructDesc* stru_desc=NULL;
      DStructDesc* ref_desc=NULL;
      std::unique_ptr<DStructDesc> temporaryDescriptor;
      bool checkStruct=false;
      //take care of named structures. Here is also where one should try to create an object, since, if it exists, its structure must be
      //compared with the current one.
      if (stru_name.length() > 0 && stru_name[0] != '$')
      {
        if (isObjStruct) { //create a dummy object of this name, remove it.
          DString objName=StrUpCase(stru_name);
          DStructDesc* objDesc;
          try {
            objDesc = e->Interpreter()->GetStruct(objName, e->CallingNode());
            DStructGDL* objStruct = new DStructGDL(objDesc, dimension(1));
            DObj objID = e->NewObjHeap(1, objStruct); // owns objStruct
            DObjGDL* newObj = new DObjGDL(objID); // the object
            //calling the INIT function seems to intrusive.
//            try {
//              // call INIT function
//              DFun* objINIT = objDesc->GetFun("INIT");
//              if (objINIT != NULL) {
//                StackGuard<EnvStackT> guard(e->Interpreter()->CallStack());
//
//                // morph to obj environment and push it onto the stack again
//                e->PushNewEnvUD(objINIT, 1, &newObj);
//
//                BaseGDL* res = e->Interpreter()->call_fun(objINIT->GetTree());
//                GDLDelete(res);
//              }
//            } catch (...) {
//            }
            e->FreeObjHeap(objID); // delete objStruct
            GDLDelete(newObj);
          } catch (...) {
            if (DEBUG_SAVERESTORE) std::cerr << stru_name<<": is NOT a known Object."<<endl;
          }
        }
        stru_desc = FindInStructList(structList, stru_name);

        if (stru_desc == NULL)
        {
          stru_desc = new DStructDesc(stru_name);
          structList.push_back(stru_desc);
        } else {
          if (DEBUG_SAVERESTORE) cerr<<stru_name<<": is a known Object."<<endl;
          checkStruct=true;
          ref_desc=stru_desc;
          // A named descriptor owns the operator list copied from a GDL_OBJECT parent.
          temporaryDescriptor = std::make_unique<DStructDesc>(stru_name);
          stru_desc = temporaryDescriptor.get();
        }
      } else {
        temporaryDescriptor = std::make_unique<DStructDesc>("$truct");
        stru_desc = temporaryDescriptor.get();
      }
      //summary & tag population:
      for (int i = 0, j = 0, k = 0; i < ntags; ++i)
      {
        //reserved a dimension
        dimension pardim = dimension();

        if (tag_flag[i] & 0x04)
        {
          // modify pardim and push index;
          pardim = tagdimensions[j++];
        }

        switch (tag_typecode[i]) {
          case GDL_BYTE: //	Byte
          {
            SpDByte entry(pardim);
            stru_desc->AddTag(tag_name[i], &entry);
          }
            break;

          case GDL_INT: //	16-bit Integer 
          {
            SpDInt entry(pardim);
            stru_desc->AddTag(tag_name[i], &entry);
          }
            break;

          case GDL_LONG: //	32-bit Long Integer 
          {
            SpDLong entry(pardim);
            stru_desc->AddTag(tag_name[i], &entry);
          }
            break;

          case GDL_FLOAT: //	32-bit Floating Point Number 
          {
            SpDFloat entry(pardim);
            stru_desc->AddTag(tag_name[i], &entry);
          }
            break;

          case GDL_DOUBLE: //	64-bit Floating Point Number 
          {
            SpDDouble entry(pardim);
            stru_desc->AddTag(tag_name[i], &entry);
          }
            break;

          case GDL_COMPLEX: //	Complex Floating Point Number (32-bits each) 
          {
            SpDComplex entry(pardim);
            stru_desc->AddTag(tag_name[i], &entry);
          }
            break;
          case GDL_STRING: //	String
          {
            SpDString entry(pardim);
            stru_desc->AddTag(tag_name[i], &entry);
          }
            break;
          case GDL_STRUCT: //	Structure (never a scalar)
          {
            bool dummy;
            std::unique_ptr<DStructGDL> parStruct(getDStruct(e, xdrs, &pardim, dummy));
            if (parStruct == NULL) return NULL;
            stru_desc->AddTag(tag_name[i], parStruct.get());
          }
            break;

          case GDL_COMPLEXDBL: //	Complex Floating Point Number (64-bits each) 
          {
            SpDComplexDbl entry(pardim);
            stru_desc->AddTag(tag_name[i], &entry);
          }
            break;

          case GDL_PTR: //	Heap Pointer 
          {
            DPtrGDL entry(pardim);
            stru_desc->AddTag(tag_name[i], &entry);
          }
            break;
          case GDL_OBJ: //	Object Reference (not supported by CMSVLIB)
          {
            DObjGDL entry(pardim);
            stru_desc->AddTag(tag_name[i], &entry);
          }
            break;
          case GDL_UINT: //	16-bit Unsigned Integer 
          {
            SpDUInt entry(pardim);
            stru_desc->AddTag(tag_name[i], &entry);
          }
            break;

          case GDL_ULONG: //	32-bit Unsigned Integer 
          {
            SpDULong entry(pardim);
            stru_desc->AddTag(tag_name[i], &entry);
          }
            break;

          case GDL_LONG64: //	64-bit Integer 
          {
            SpDLong64 entry(pardim);
            stru_desc->AddTag(tag_name[i], &entry);
          }
            break;

          case GDL_ULONG64: //	64-bit Unsigned Integer 
          {
            SpDULong64 entry(pardim);
            stru_desc->AddTag(tag_name[i], &entry);
          }
            break;

          default: //	0 ? Undefined (not allowed) 
            if (DEBUG_SAVERESTORE) cerr << "Should not happen: undefined typecode tag in getDStruct()." << endl;
            break;
        }



      }

      //Then there should be CLASSNAME if INHERITS or IS_SUPER 
      if (isObjStruct || is_super)
      {
        std::string classname;
        if (!readXdrString(xdrs, classname, 2048)) return NULL;
        if (DEBUG_SAVERESTORE) cerr << "CLASSNAME: \"" << classname << "\"" << endl;
        //NSUPCLASSES:
        int32_t nsupclasses = 0;
        if (!xdr_int32_t(xdrs, &nsupclasses)) return NULL;
        if (DEBUG_SAVERESTORE)  cerr << "NSUPCLASSES=" << nsupclasses << endl;
        if (nsupclasses > 0)
        {
          for (int i = 0; i < nsupclasses; ++i)
          {
            std::string supclassname;
            if (!readXdrString(xdrs, supclassname, 2048)) return NULL;
            if (DEBUG_SAVERESTORE) cerr << "SUPCLASSNAME " << i << ": " << supclassname << endl;
          }
          for (int i = 0; i < nsupclasses; ++i)
          {
            //define all parent classes in objheap.
            bool dummy=false;
            dimension parentDim(1);
            std::unique_ptr<DStructGDL> superclass(getDStruct(e, xdrs, &parentDim, dummy));
            if (superclass) stru_desc->AddParentListOnly(superclass->Desc());
//            if (isObjStruct)  {
//             DPtr ptr= e->NewObjHeap(1, static_cast<DStructGDL*>(superclass));
//            }
          }
        }
      }
      if (checkStruct)
      {
        try
        {
          ref_desc->AssureIdentical(stru_desc);
          stru_desc=ref_desc; //OK, switch back.
        }        catch (GDLException& ex)
        {
          e->Throw("Structure not restored due to conflict with existing definition: "+stru_name);
          return NULL;
        }
      }
      if (!checkStruct && temporaryDescriptor)
        return new DStructGDL(temporaryDescriptor.release(), *inputdims);
      return new DStructGDL(stru_desc, *inputdims);
    }
  }
  
  void writeStructDesc(XDR* xdrs, DStructGDL* var, bool isObject=false, bool is_super=false) {
    DStructDesc* str=var->Desc();
    int32_t structstart=STRUCTSTART;
    xdr_int32_t(xdrs, &structstart);
    const char* structname = str->Name().c_str();
    if (DEBUG_SAVERESTORE && isObject) cerr << "Writing Object \""<< str->Name() <<"\" @"<< var << endl;
    if (DEBUG_SAVERESTORE && !isObject) cerr << "Writing Structure \""<< str->Name() <<"\" @"<< var << endl;
    //predef: struct name is known
    bool ispredef = (str->Name() != "$truct"); // named struct
    //void name if anonymous struct!
    if (!ispredef) {
      std::string nullstr=""; char* voidchar=(char*)nullstr.c_str();
      xdr_string(xdrs,(char**)&voidchar, 0);
      }
    else xdr_string(xdrs, (char**) &structname, str->Name().size());
    //now, did we already define this named structure in the file?
    //if no, add name to list of defined (for further use) and remove is_predef (to write it).
    if (ispredef) ispredef = !savedStructNames.insert(str->Name()).second;
    //flags.

    int32_t structure_def_flags=0x28; //0;
    if (ispredef) structure_def_flags |= 0x01;
    if (isObject) structure_def_flags |= 0x08; //it is a CLASS
    if (isObject) structure_def_flags |= 0x02;
    if (is_super) structure_def_flags |= 0x04;
    xdr_int32_t(xdrs, &structure_def_flags);
    int32_t ntags=str->NTags();
    xdr_int32_t(xdrs, &ntags);
    int32_t struct_nbytes=0; //(ispredef)?str->NBytes():0;
    xdr_int32_t(xdrs, &struct_nbytes);
    //if predef == 1  this ends the Struct_desc, meaning that we have already presented this structure.
    if (ispredef) return;
    //TAG_DESC repated ntags times:
    int32_t tag_typecode[ntags];
    char* tag_name[ntags];
    int32_t tag_flag[ntags];
    int32_t tag_offset[ntags];
    int32_t byteoff=0;
    for (int i = 0; i < ntags; ++i) tag_name[i] = (char*) str->TagName(i).c_str();
    for (SizeT i = 0; i < ntags; ++i) { tag_offset[i] = byteoff; byteoff+=var->GetTag(i)->NBytes();} //probably OK
    for (int i = 0; i < ntags; ++i)
    {
      tag_flag[i]=0;
      if (var->GetTag(i,0)->Rank()> 0) tag_flag[i]|=0x04;
      switch (var->GetTag(i,0)->Type()) {
        case GDL_STRUCT: 
          tag_flag[i] |=0x20;
        default: 
          tag_typecode[i] = var->GetTag(i,0)->Type();
      }
    }
    for (int i = 0; i < ntags; ++i)
    {
      //TAG_DESC:
      xdr_int32_t(xdrs, &tag_offset[i]);
      xdr_int32_t(xdrs, &tag_typecode[i]);
      xdr_int32_t(xdrs, &tag_flag[i]);
    }
    for (int i = 0; i < ntags; ++i)
    {
      //TAGNAMES x NTAGS:
      xdr_string(xdrs, &tag_name[i], strlen(tag_name[i]));
    }
    //ARRDESC x NARRAYS:
    for (int i = 0; i < ntags; ++i)
    {
      if (tag_flag[i] & 0x04) writeArrDesc(xdrs, var->GetTag(i));
    }
    //STRUCTDESC x NARRAYS:
    for (int i = 0; i < ntags; ++i)
    {
      if (tag_flag[i] & 0x20) writeStructDesc(xdrs, static_cast<DStructGDL*>(var->GetTag(i)));
    }
    //TBD: CLASSES
    if (isObject) {
      xdr_string(xdrs, (char**) &structname, str->Name().size()); //CLASSNAME
      if (DEBUG_SAVERESTORE) std::cerr << "Object CLASS is \""<< str->Name() << std::endl;
      std::vector<std::string> pNames;
      str->GetParentNames(pNames);
      std::vector<std::unique_ptr<DStructGDL>> parents;
      parents.reserve(pNames.size());
      for (const auto& name : pNames)
        parents.push_back(std::make_unique<DStructGDL>(name));
      int32_t nsupclasses = parents.size();
      xdr_int32_t(xdrs, &nsupclasses);
      for (const auto& name : pNames) {
        char* text = const_cast<char*>(name.c_str());
        xdr_string(xdrs, &text, name.size());
        if (DEBUG_SAVERESTORE) std::cerr << "     SUPCLASS:  \"" << name << std::endl;
      }
      for (const auto& parent : parents)
        writeStructDesc(xdrs, parent.get(), true, true);
    }
  }
  
  
  BaseGDL* getVariable(EnvT* e, XDR* xdrs, int &isSysVar, bool &isObjStruct) {
    bool isStructure = false;
    bool isArray = false;
    // start of TYPEDESC
    // common for VARIABLE, SYSTEM_VARIABLE and HEAP_DATA:
    // 1) TYPECODE
    int32_t typecode;
    if (!xdr_int32_t(xdrs, &typecode)) return NULL;
    // 2) VARFLAGS
    int32_t varflags;
    if (!xdr_int32_t(xdrs, &varflags)) return NULL;
	//This is not signaled in C. Marqwardt doc: a system variable (isSysVar=0x02 when function is called) has two supplemental int32, that we skip.
	if (isSysVar & 0x02) {
	  int32_t dummy;
	  if (!xdr_int32_t(xdrs, &dummy)) return NULL;
	  if (!xdr_int32_t(xdrs, &dummy)) return NULL;
	}
	
    if (varflags & 0x40) return NullGDL::GetSingleInstance(); //special !NULL variable, no variable content follows.

    if (varflags & 0x02) //defines a system variable.
    {
      isSysVar |= 0x02;
//           cerr << " system " << endl;
	}
    if (varflags & 0x01)
    {
      isSysVar |= 0x01;
//            cerr << " readonly " << endl;
    }


    if (varflags & 0x20)
    {
      isStructure = true; //may also be an array!
    }
    else if (varflags & 0x04)
    {
      isArray = true;
    }

    //we gonnna create a BaseGDL:

    BaseGDL* var;
    std::unique_ptr<dimension> dims;
    // if ARRAY or STRUCTURE, Read ARRAY_DESC that follows:
    if (isStructure)
    {//if This was a Structure, it has an ARRAY_DESC plus a STRUCT_DESC 
      dims = getArrDesc(xdrs);
      if (dims == NULL) return NULL;
      var = getDStruct(e, xdrs, dims.get(), isObjStruct);
    } else
    {
      if (isArray)
      { //and NOT a structure...
        dims = getArrDesc(xdrs); 
        if (dims == NULL) return NULL;
      } else
      { //normal plain variable
        dims = std::make_unique<dimension>();
      }
      switch (typecode) {
        case GDL_BYTE: //	Byte
          var = new DByteGDL(*dims,BaseGDL::NOZERO);
          break;
        case GDL_INT: //	16-bit Integer 
          var = new DIntGDL(*dims,BaseGDL::NOZERO);
          break;
        case GDL_LONG: //	32-bit Long Integer 
          var = new DLongGDL(*dims,BaseGDL::NOZERO);
          break;
        case GDL_FLOAT: //	32-bit Floating Point Number 
          var = new DFloatGDL(*dims,BaseGDL::NOZERO);
          break;
        case GDL_DOUBLE: //	64-bit Floating Point Number 
          var = new DDoubleGDL(*dims,BaseGDL::NOZERO);
          break;
        case GDL_COMPLEX: //	Complex Floating Point Number (32-bits each) 
          var = new DComplexGDL(*dims,BaseGDL::NOZERO);
          break;
        case GDL_STRING: //	String
          var = new DStringGDL(*dims,BaseGDL::NOZERO);
          break;
        case GDL_STRUCT: //	Structure (never a scalar)
          cerr << "Should not happen: struct" << endl;
          break;
        case GDL_COMPLEXDBL: //	Complex Floating Point Number (64-bits each) 
          var = new DComplexDblGDL(*dims,BaseGDL::NOZERO);
          break;
        case GDL_PTR: //	Heap Pointer 
          // A partially restored array must be safe to destroy.
          var = new DPtrGDL(*dims, BaseGDL::ZERO);
          break;
        case GDL_OBJ: //	Object Reference (not supported by CMSVLIB) 
          var = new DObjGDL(*dims, BaseGDL::ZERO);
          break;
        case GDL_UINT: //	16-bit Unsigned Integer 
          var = new DUIntGDL(*dims,BaseGDL::NOZERO);
          break;
        case GDL_ULONG: //	32-bit Unsigned Integer 
          var = new DULongGDL(*dims,BaseGDL::NOZERO);
          break;
        case GDL_LONG64: //	64-bit Integer 
          var = new DLong64GDL(*dims,BaseGDL::NOZERO);
          break;
        case GDL_ULONG64: //	64-bit Unsigned Integer 
          var = new DULong64GDL(*dims,BaseGDL::NOZERO);
          break;
        default: //	0 ? Undefined (not allowed) 
          var = NullGDL::GetSingleInstance(); //          cerr <<"Should not happen"<<endl;
          break;
      }
    }

    return var;
  }

  // XDR stores numbers big-endian and INT/UINT as 4-byte words. Moving whole
  // blocks with xdr_getbytes/xdr_putbytes is much faster than xdr_vector,
  // which reads or writes one element at a time.
  static const SizeT xdrBlock = 65536; // bytes per xdr_getbytes/xdr_putbytes call

  template <size_t N> static void swapIfLittleEndian(unsigned char* p, SizeT count) {
    if (!BigEndian()) for (SizeT i = 0; i < count; ++i, p += N) std::reverse(p, p + N);
  }

  template <size_t N> static bool xdrGetWords(XDR* xdrs, void* data, SizeT count) {
    unsigned char* p = static_cast<unsigned char*> (data);
    while (count > 0) {
      SizeT n = std::min(count, xdrBlock / N);
      if (!xdr_getbytes(xdrs, reinterpret_cast<char*> (p), n * N)) return false;
      swapIfLittleEndian<N>(p, n);
      p += n * N;
      count -= n;
    }
    return true;
  }

  template <size_t N> static bool xdrPutWords(XDR* xdrs, const void* data, SizeT count) {
    unsigned char buf[xdrBlock];
    const unsigned char* p = static_cast<const unsigned char*> (data);
    while (count > 0) {
      SizeT n = std::min(count, xdrBlock / N);
      std::memcpy(buf, p, n * N);
      swapIfLittleEndian<N>(buf, n);
      if (!xdr_putbytes(xdrs, reinterpret_cast<char*> (buf), n * N)) return false;
      p += n * N;
      count -= n;
    }
    return true;
  }

  static bool xdrGetShorts(XDR* xdrs, void* data, SizeT count) {
    unsigned char buf[xdrBlock];
    unsigned char* p = static_cast<unsigned char*> (data);
    while (count > 0) {
      SizeT n = std::min(count, xdrBlock / 4);
      if (!xdr_getbytes(xdrs, reinterpret_cast<char*> (buf), n * 4)) return false;
      for (SizeT i = 0; i < n; ++i, p += 2) {
        uint16_t v = (buf[4 * i + 2] << 8) | buf[4 * i + 3]; // the 2 low bytes
        std::memcpy(p, &v, 2);
      }
      count -= n;
    }
    return true;
  }

  // INT is sign-extended to 4 bytes, UINT zero-extended (as xdr_int16_t/xdr_uint16_t do)
  static bool xdrPutShorts(XDR* xdrs, const void* data, SizeT count, bool isSigned) {
    unsigned char buf[xdrBlock];
    const unsigned char* p = static_cast<const unsigned char*> (data);
    while (count > 0) {
      SizeT n = std::min(count, xdrBlock / 4);
      for (SizeT i = 0; i < n; ++i, p += 2) {
        uint16_t v;
        std::memcpy(&v, p, 2);
        unsigned char ext = (isSigned && (v & 0x8000)) ? 0xFF : 0;
        buf[4 * i] = ext;
        buf[4 * i + 1] = ext;
        buf[4 * i + 2] = v >> 8;
        buf[4 * i + 3] = v & 0xFF;
      }
      if (!xdr_putbytes(xdrs, reinterpret_cast<char*> (buf), n * 4)) return false;
      count -= n;
    }
    return true;
  }

  static const char* fillVariableData(XDR* xdrs, BaseGDL* var, const RestoreHeapMap& heap) {
    const SizeT nEl = var->N_Elements();
    switch (var->Type()) {

      case GDL_BYTE:
      {
        char* addr = (char*) var->DataAddr();
        u_int length = 0;
        if (nEl > (std::numeric_limits<u_int>::max)() ||
            !xdr_bytes(xdrs, &addr, &length, static_cast<u_int>(nEl)) || length != nEl)
          return "Error reading byte data";
      }
        break;
      case GDL_INT:
      case GDL_UINT:
        if (!xdrGetShorts(xdrs, var->DataAddr(), nEl)) return "Error reading numeric data";
        break;
      case GDL_LONG:
      case GDL_ULONG:
      case GDL_FLOAT:
        if (!xdrGetWords<4>(xdrs, var->DataAddr(), nEl)) return "Error reading numeric data";
        break;
      case GDL_LONG64:
      case GDL_ULONG64:
      case GDL_DOUBLE:
        if (!xdrGetWords<8>(xdrs, var->DataAddr(), nEl)) return "Error reading numeric data";
        break;
      case GDL_COMPLEX:
        if (!xdrGetWords<4>(xdrs, var->DataAddr(), 2 * nEl)) return "Error reading numeric data";
        break;
      case GDL_COMPLEXDBL:
        if (!xdrGetWords<8>(xdrs, var->DataAddr(), 2 * nEl)) return "Error reading numeric data";
        break;
      case GDL_STRING:
      {
        for (SizeT i = 0; i < nEl; ++i)
        {
          int32_t length;
          if (!xdr_int32_t(xdrs, &length) || length < 0) return "Error reading string length";
          if (length > 0)
          {
            if (!readXdrString(xdrs, (*static_cast<DStringGDL*> (var))[i], length))
              return "Error reading string data";
          }
        }
      }
        break;
      case GDL_STRUCT:
      {
        DStructGDL* str = static_cast<DStructGDL*> (var);
        SizeT nTags = str->Desc()->NTags();
        for (SizeT ix = 0; ix < nEl; ++ix) {
          for (SizeT t = 0; t < nTags; ++t) {
            if (const char* error = fillVariableData(xdrs, str->GetTag(t, ix), heap))
              return error;
          }
        }
        break;
      }
      case GDL_PTR:
      {
        DPtrGDL* ptr = static_cast<DPtrGDL*> (var);
        // Heap definitions are already known: translate each index as it is read.
        // Do not put an array-sized temporary on the stack.
        for (SizeT ix = 0; ix < nEl; ++ix)
        {
          int32_t heapNumber;
          if (!xdr_int32_t(xdrs, &heapNumber)) return "Error reading heap reference";
          auto it = heap.find(heapNumber); // 0 (null) is not in the map
          DPtr heapptr = it == heap.end() ? 0 : it->second.pointer;
          (*ptr)[ix] = heapptr;
          GDLInterpreter::IncRef(heapptr);
          if (DEBUG_SAVERESTORE) std::cerr<<"PTR at #"<<heapNumber<<" restored at "<<heapptr<<std::endl;
        }
        break;
      }
      case GDL_OBJ:
      {
        DObjGDL* ptr = static_cast<DObjGDL*> (var);
        for (SizeT ix = 0; ix < nEl; ++ix)
        {
          int32_t heapNumber;
          if (!xdr_int32_t(xdrs, &heapNumber)) return "Error reading heap reference";
          auto it = heap.find(heapNumber); // 0 (null) is not in the map
          DObj heapptr = it == heap.end() ? 0 : it->second.pointer;
           (*ptr)[ix] = heapptr;
          GDLInterpreter::IncRefObj(heapptr);
          if (DEBUG_SAVERESTORE) std::cerr<<"OBJ at #"<<heapNumber<<" restored at "<<heapptr<<std::endl;
        }
        break;
      }
      default: assert(false);
    }
    return nullptr;
  }
  
  void writeVariableData(XDR* xdrs, BaseGDL* var) {
    const SizeT nEl = var->N_Elements();
    switch (var->Type()) {

      case GDL_BYTE:
      {
        char* addr = (char*) var->DataAddr();
        u_int length = static_cast<u_int>(nEl);
        if (length != nEl || !xdr_bytes(xdrs, &addr, &length, length))
          throw SaveWriteError{"Error writing byte data."};
      }
        break;
      case GDL_INT:
        if (!xdrPutShorts(xdrs, var->DataAddr(), nEl, true)) throw SaveWriteError{"Error writing numeric data."};
        break;
      case GDL_UINT:
        if (!xdrPutShorts(xdrs, var->DataAddr(), nEl, false)) throw SaveWriteError{"Error writing numeric data."};
        break;
      case GDL_LONG:
      case GDL_ULONG:
      case GDL_FLOAT:
        if (!xdrPutWords<4>(xdrs, var->DataAddr(), nEl)) throw SaveWriteError{"Error writing numeric data."};
        break;
      case GDL_LONG64:
      case GDL_ULONG64:
      case GDL_DOUBLE:
        if (!xdrPutWords<8>(xdrs, var->DataAddr(), nEl)) throw SaveWriteError{"Error writing numeric data."};
        break;
      case GDL_COMPLEX:
        if (!xdrPutWords<4>(xdrs, var->DataAddr(), 2 * nEl)) throw SaveWriteError{"Error writing numeric data."};
        break;
      case GDL_COMPLEXDBL:
        if (!xdrPutWords<8>(xdrs, var->DataAddr(), 2 * nEl)) throw SaveWriteError{"Error writing numeric data."};
        break;
      case GDL_STRING:
      {
        for (SizeT i = 0; i < nEl; ++i)
        {
          const char *chars=(*static_cast<DStringGDL*> (var))[i].c_str();
          int32_t length=(*static_cast<DStringGDL*> (var))[i].length();
          if (!xdr_int32_t(xdrs, &length) || (length > 0 && !xdr_string(xdrs, (char**)&chars, length)))
            throw SaveWriteError{"Error writing string data."};
        }
      }
        break;
      case GDL_STRUCT:
      {
        DStructGDL* str = static_cast<DStructGDL*> (var);
        SizeT nTags = str->Desc()->NTags();
        for (SizeT ix = 0; ix < nEl; ++ix) for (SizeT t = 0; t < nTags; ++t) writeVariableData(xdrs, str->GetTag(t, ix));
        break;
      }
      case GDL_PTR:  //we must translate PTRs as they may have been scrambled in the writing of the heap indexes.
      {
        for (SizeT i = 0; i < nEl; ++i)
        {
          u_int32_t heapNumber=0;
          DPtr ptr = (*static_cast<DPtrGDL*>(var))[i];
          const auto it = heapIndexMapSave.find(ptr);
          if (it!=heapIndexMapSave.end()) heapNumber=(*it).second;
          if (!xdr_uint32_t(xdrs, &heapNumber)) throw SaveWriteError{"Error writing heap reference."};
        }
        break;
      }
      case GDL_OBJ:
      {
        for (SizeT i = 0; i < nEl; ++i)
        {
          u_int32_t heapNumber=0;
          DObj ptr = (*static_cast<DObjGDL*>(var))[i];
          const auto it = heapIndexMapSave.find(ptr);
          if (it!=heapIndexMapSave.end()) heapNumber=(*it).second;
          if (!xdr_uint32_t(xdrs, &heapNumber)) throw SaveWriteError{"Error writing heap reference."};
        }
        break;
      }
      default: assert(false);
    }
  }

  void writeVariableHeader(XDR* xdrs, BaseGDL* var, bool isSysVar=false, bool readonly=false, bool isObject=false) {
    if (DEBUG_SAVERESTORE)  std::cerr<<"Writing normal Variable Header, isObject="<<isObject<<std::endl;
    int32_t varflags=0;
    bool isStructure = (var->Type()==GDL_STRUCT);
    bool isArray = (var->Rank() > 0);
    // start of TYPEDESC
    // common for VARIABLE, SYSTEM_VARIABLE and HEAP_DATA:
    // 1) TYPECODE
    int32_t typecode=0;
    // special case for !NULL
    bool nullsize=false;
    if ( var->N_Elements() == 0 ) nullsize=true;
    typecode=var->Type(); //these are the same.
    xdr_int32_t(xdrs, &typecode);
    // 2) VARFLAGS
    if (isSysVar) varflags |= 0x02;
    if (readonly) varflags |= 0x01;
    if (isObject) varflags |= 0x34; if (isStructure) varflags |= 0x24; else if (isArray) varflags |= 0x04;   
    if (nullsize) varflags=0x40; 

    //This is not signaled in C. Marqwardt doc: a system variable has two supplemental int32 as such:
    if (isSysVar) {
	  if (typecode == 8) {
		int32_t system = 54;
		int32_t writeable = 52;
		int32_t notwriteable = 53;
		if (readonly) xdr_int32_t(xdrs, &notwriteable);
		else xdr_int32_t(xdrs, &writeable);
		xdr_int32_t(xdrs, &typecode);
		xdr_int32_t(xdrs, &system); //system
	  } else {
		int32_t noll = 0x0;
		int32_t array = 0x04;
		if (isArray) xdr_int32_t(xdrs, &array);
		else xdr_int32_t(xdrs, &noll);
		xdr_int32_t(xdrs, &typecode);
		xdr_int32_t(xdrs, &varflags);
	  }
	  if (nullsize) return;
	} else {
	  xdr_int32_t(xdrs, &varflags);
	  if (nullsize) return;
	}

    // if ARRAY or STRUCTURE, write ARRAY_DESC that follows:
    if (isStructure||isArray) writeArrDesc(xdrs, var);
    if (isStructure) writeStructDesc(xdrs, static_cast<DStructGDL*>(var), isObject);
  }

  u_int64_t writeNormalVariable(XDR *xdrs, std::string varName, BaseGDL* var, int varflags=0x0) {
    bool isSysVar=false;
    bool readonly=false;
    if (varflags & 0x02) //defines a system variable.
    {
      isSysVar = true;
    }
    if (varflags & 0x01)
    {
      readonly = true;
    }
    const char* varname=varName.c_str();
    u_int64_t cur=writeNewRecordHeader(xdrs, isSysVar?SYSTEM_VARIABLE:VARIABLE);
    xdr_string(xdrs, (char**)&varname, 2048); 
    if (var==NULL) return updateNewRecordHeader(xdrs, cur); //unexistent var
    if (DEBUG_SAVERESTORE)  std::cerr<<"Writing normal Variable "<<varName<<std::endl;
    writeVariableHeader(xdrs, var, isSysVar, readonly); 
    // !NULL variable stops here since no data
    if (var->N_Elements() == 0) return updateNewRecordHeader(xdrs, cur);
    // varstat=7 to read data
    int32_t varstart = VARSTART;
    xdr_int32_t(xdrs, &varstart);
    writeVariableData(xdrs, var);
    return updateNewRecordHeader(xdrs, cur);
  }
  
// //if we want to read a CData variable 
//    void writeCData(XDR *xdrs, BaseGDL* var) {
//    if (var==NULL) { //write 0 if NULL
//	  int32_t null = 0;
//	  xdr_int32_t(xdrs, &null);
//	  return;
//	} else { //write 1 if exist
//	  int32_t exist = 1;
//	  xdr_int32_t(xdrs, &exist);
//	}
//    writeVariableHeader(xdrs, var, false, false); 
//    // !NULL variable stops here since no data
//    if (var->N_Elements() == 0) return;
//    // varstat=7 to read data
//    int32_t varstart = VARSTART;
//    xdr_int32_t(xdrs, &varstart);
//    writeVariableData(xdrs, var);
//    return;
//  }

// //if we want to save a CData variable	
//   BaseGDL* readCData(EnvT* e, XDR *xdrs) {
//	 int32_t code=0;
//	 xdr_int32_t(xdrs, &code);
//	 if (code==0) return NULL;
//	 else if (code!=1) {
//	   std::cerr<<"error in readCData"<<std::endl;
//	   return NULL;
//	}
//	int isSysVar = 0;
//	bool isObjStruct = false;
//	BaseGDL* ret = getVariable(e, xdrs, isSysVar, isObjStruct);
//	if (ret == NULL)
//	{
//	  Message("Unable to restore CData.");
//	  return NULL;
//	}
//	if (isObjStruct) std::cerr<<"Problem: found an Object in normal variable processing -- should not happen.\n";
//	// should be at varstat=VARSTAT to read data
//	int32_t varstart = 0;
//	if (!xdr_int32_t(xdrs, &varstart)) std::cerr<<"problem in readCData."<<std::endl;
//	if (varstart != VARSTART)
//	{
//	  e->Throw("Lost track in VARIABLE definition .");
//	}
//    fillVariableData(xdrs, ret);
//
//    return ret;
//  }
	
	u_int64_t writeHeapVariable(EnvT* e, XDR *xdrs, DPtr ptr, bool isObject=false) {
    //what is passed is the list of existent heap positions occupied.
    //we  write only the ones that are actuall in , depending, the 
    if (heapIndexMapSave.find(ptr) == heapIndexMapSave.end()) {
      if (DEBUG_SAVERESTORE) std::cerr<<"ignoring unused heap_index "<<ptr<<std::endl;
      return savePosition(); //do nothing.
    }
    
    bool isSysVar=false;
    bool readonly=false;
    u_int64_t cur=writeNewRecordHeader(xdrs, HEAP_DATA); //HEAP_DATA
    int32_t heap_index=ptr;
    if (DEBUG_SAVERESTORE) {
      if (isObject) {
        std::cerr << "write OBJ at heap_index " << heap_index << std::endl;
      } else {
        std::cerr << "write PTR at heap_index " << heap_index << std::endl;
      }
    }
    //rest is normally the same as for any other variable
    xdr_int32_t(xdrs, &heap_index);
    int32_t heap_type = 0x02;
    if (isObject) heap_type = 0x04;
    xdr_int32_t(xdrs, &heap_type); 

    // start of TYPEDESC. Structures may be objects, in which case ptr.second is negative.
    BaseGDL* var;
    try{
    if (isObject) var=e->GetObjHeap(ptr); else var=e->GetHeap(ptr); //TRICK!
    } catch( GDLInterpreter::HeapException& hEx)
    {
      e->Throw("ID <"+i2s(ptr)+"> not found.");      
    }
    if (var==NULL) return updateNewRecordHeader(xdrs, cur); //unexistent var
    if (DEBUG_SAVERESTORE) std::cerr<<var->TypeStr()<<" @ "<<std::hex<<var<<std::dec<<std::endl;
    writeVariableHeader(xdrs, var, isSysVar, readonly, isObject );
    // !NULL variable stops here since no data
    if (var->N_Elements() == 0) return updateNewRecordHeader(xdrs, cur);
    // varstat=7 to read data
    int32_t varstart = VARSTART;
    xdr_int32_t(xdrs, &varstart);
    writeVariableData(xdrs, var);
    return updateNewRecordHeader(xdrs, cur);
  }   
  void restoreNormalVariable(EnvT* e, std::string varName, BaseGDL* ret) {
    //write variable back
    EnvStackT& callStack = e->Interpreter()->CallStack();
    DLong curlevnum = callStack.size();
    // the caller is $MAIN$ or a user routine (EnvUDT, not EnvT)
    EnvUDT* caller = callStack[curlevnum - 1];
    DSubUD* pro = static_cast<DSubUD*> (caller->GetPro());
    //    cout << "nVar:" << nVar << endl;
    //    cout << pro->Name() << endl;
    int xI = pro->FindVar(varName);
    //    cout << "varName: " << varName << " xI: " << xI << endl;
    SizeT s;
    if (xI != -1)
    {
      s = xI;
      //      cout << "Found Already existing Var \""<< varName <<" s=" << s << endl;
      // with recursion, an inner call may have added this variable but not its entry in this call
      while (caller->EnvSize() <= s) caller->AddEnv();
      //the existing var is deleted (including heap if it pointed to heap values), and restored anew.
      GDLDelete(caller->GetTheKW(s));
      caller->GetTheKW(s) = ret;

    } else
    {
      BaseGDL** varPtr = pro->GetCommonVarPtr(varName);
      if (varPtr)
      {
        pro->ReplaceExistingCommonVar(varName, ret);
      } else
      {
        s = pro->AddVar(varName);
        while (caller->EnvSize() <= s) caller->AddEnv(); // same as above
        caller->GetTheKW(s) = ret;
      }
    }
  }
  
  void restoreSystemVariable(EnvT* e, std::string sysVarNameFull, RestoredValue value, bool rdOnly = false) {
    BaseGDL* ret = value.get();
    //more or less a copy of "DEFSYSV" code...
    if (sysVarNameFull.length() < 2 || sysVarNameFull[0] != '!')
    {
      Warning("Not restoring illegal system variable name: " + sysVarNameFull + ".");
      return;
    }
    // strip "!", uppercase
    DString sysVarName = StrUpCase(sysVarNameFull.substr(1));

    DVar* sysVar = FindInVarList(sysVarList, sysVarName);

    if (sysVar == NULL)
    {
      // define new
      auto newSysVar = std::make_unique<DVar>(sysVarName, ret);
      value.release();
      sysVarList.push_back(newSysVar.get());
      DVar* saved = newSysVar.release();

      // rdOnly is only set at the first definition
      if (rdOnly) sysVarRdOnlyList.push_back(saved);
      return;
    }

    // else: re-set
    // make sure type and size are kept
    BaseGDL* oldVar = sysVar->Data();
    if (oldVar->Type() != ret->Type() || oldVar->N_Elements() != ret->N_Elements())
    {
      Message("Conflicting definition for " + sysVarNameFull + ".");
      return;
    }

    // if struct -> assure equal descriptors
    if (oldVar->Type() == GDL_STRUCT)
    {
      DStructGDL *oldStruct = static_cast<DStructGDL*> (oldVar);
      // types are same -> static cast
      DStructGDL *newStruct = static_cast<DStructGDL*> (ret);

      // note that IDL handles different structs more relaxed
      // ie. just the structure pattern is compared.
      if (*oldStruct->Desc() != *newStruct->Desc())
      {
        Warning("Conflicting definition for " + sysVarNameFull + ".");
        return;
      }

      DVar* sysVarRdOnly = FindInVarList(sysVarRdOnlyList, sysVarName);
      if (sysVarRdOnly != NULL)
      {
        // rdOnly set and is already rdOnly: do nothing
        if (rdOnly) return;

        // else complain
        Warning("Attempt to write to a readonly variable: " + sysVarNameFull + ".");
      } else
      {
        // not read only
        GDLDelete(oldVar);
        sysVar->Data() = value.release();
      }
    }
  }

  // realloc can grow the output in place. XDR borrows the completed buffer.
  using InflateBuffer = std::unique_ptr<char, decltype(&std::free)>;

  XDR* uncompress_trick(FILE* fid, XDR* xdrsmem, InflateBuffer& expanded,
                        DULong64 nextptr, DULong64 currentptr, DULong64 fileSize) {
    expanded.reset();
    if (nextptr <= currentptr || nextptr > fileSize)
      throw GDLException("error in pointers, please report.");
    const uLong limit = (std::numeric_limits<u_int>::max)(); // xdrmem_create length
    if (nextptr - currentptr > limit) throw GDLException("Compressed SAVE record is too large.");
    const uLong compsz = static_cast<uLong>(nextptr - currentptr);
    std::unique_ptr<char[]> compressed(new char[compsz]);
    if (fread(compressed.get(), 1, compsz, fid) != compsz)
      throw GDLException("Error reading compressed SAVE record.");
    z_stream stream{};
    if (inflateInit(&stream) != Z_OK) throw GDLException("Cannot initialize SAVE record decompression.");
    std::unique_ptr<z_stream, decltype(&inflateEnd)> cleanup(&stream, &inflateEnd);
    stream.next_in = reinterpret_cast<Bytef*>(compressed.get());
    stream.avail_in = static_cast<uInt>(compsz);

    uLong capacity = compsz <= limit / 2 ? 2 * compsz : limit;
    for (;;) {
      char* previous = expanded.release();
      char* buffer = static_cast<char*>(std::realloc(previous, capacity));
      if (!buffer) {
        std::free(previous);
        throw GDLException("Not enough memory to uncompress data.");
      }
      expanded.reset(buffer);
      stream.next_out = reinterpret_cast<Bytef*>(buffer) + stream.total_out;
      stream.avail_out = static_cast<uInt>(capacity - stream.total_out);
      const int status = inflate(&stream, Z_NO_FLUSH);
      if (status == Z_STREAM_END) {
        xdrmem_create(xdrsmem, buffer, static_cast<u_int>(stream.total_out), XDR_DECODE);
        break;
      }
      if (status != Z_OK || stream.avail_out != 0 || capacity == limit)
        throw GDLException("fatal error when uncompressing data.");
      capacity = capacity <= limit / 2 ? 2 * capacity : limit;
    }
    return xdrsmem;
  }
  
  bool testSafety() {
    if (sizeof(int8_t) != sizeof(DByte)) return false;
    if (sizeof(int16_t) != sizeof(DInt)) return false;
    if (sizeof(int32_t) != sizeof(DLong)) return false;
    if (sizeof(int64_t) != sizeof(DLong64)) return false;
    if (sizeof(u_int16_t) != sizeof(DUInt)) return false;
    if (sizeof(u_int32_t) != sizeof(DULong)) return false;
    if (sizeof(u_int64_t) != sizeof(DULong64)) return false;    
    if (sizeof(double) != sizeof(DDouble)) return false;    
    if (sizeof(float) != sizeof(DFloat)) return false;    
    return true;
  }

  // new fast restore.

  // The name of the file is complete, it is not expanded here.
  static void RestoreFile(EnvT* e, const std::string& name) {

    // xdr() is used through all the following. I program here xdr to use the 8, 16, 32 and 64 bits length
    // types of GDL/IDL (BYTE,INT,LONG,LONG64). However, a risk exist in some architectures that the real length
     // of DInt, DLong etc is not really the expected one (16 and 32 respectively). So the following is a test on these
    // lengths. If the test fails, 1) GDL is false for this architecture and that needs to be reported and
    // 2) gdl_restore cannot work.

    if (safetyTested == false)
    {
      isSafe = testSafety();
      if (!isSafe) e->Throw("Severe: internal representation of integers in this version of GDL is wrong, please report. Aborting unsafe use of RESTORE.");
      safetyTested = true;
    }
    //if testSafety is correct, DLong and int32_t , DInt and int16_t etc have the same meaning.

    static int VERBOSE = e->KeywordIx("VERBOSE");
    bool verbose = e->KeywordSet(VERBOSE);
    DLong verboselevel=(verbose?1:0);
    if (verbose) e->AssureLongScalarKW(VERBOSE,verboselevel);

    static int DESCRIPTION = e->KeywordIx("DESCRIPTION");
    bool hasDescription = e->KeywordPresent(DESCRIPTION);
    // AC 20200323 : we may have this keyword set but no value in the file : should return "" 
    if (hasDescription)	e->SetKW(DESCRIPTION, new DStringGDL(""));
	
	static int SKIP_EXISTING = e->KeywordIx("SKIP_EXISTING");
	bool doSkipExisting=e->KeywordSet(SKIP_EXISTING);
	
    RestoreHeap heap;

    std::vector<std::pair<std::string, RestoredValue>> variableVector;
    std::vector<std::pair<std::string, RestoredValue>> systemVariableVector;
    std::vector<std::pair<std::string, RestoredValue>> systemReadonlyVariableVector; //for readonly variables

    bool isCompress = false;

    XdrFile file = fopenLocked(name.c_str(), "rb");
    FILE* fid = file.get();
    if (fid == NULL) e->Throw("Error opening file. Unit: XXXX, File: " + name + ".");

    auto restorePosition = [&]() {
      const auto position = tellFile(fid);
      if (position < 0) e->Throw("Error Reading File: " + name + ".");
      return static_cast<uint64_t>(position);
    };
    if (!seekFile(fid, 0, SEEK_END)) e->Throw("Error Reading File: " + name + ".");
    const auto fileSize = restorePosition();
    if (!seekFile(fid, 0)) e->Throw("Error Reading File: " + name + ".");

    XDR xdrMemory;
    XDR* xdrsmem = &xdrMemory;
    XDR* xdrs;
    XDR xdrFile;
    XDR* xdrsfile = &xdrFile;
    xdrstdio_create(xdrsfile, fid, XDR_DECODE);
    xdrs = xdrsfile;
    InflateBuffer expanded(nullptr, &std::free);

    char signature[4];
    if (fread(signature, 1, sizeof signature, fid) != sizeof signature || signature[0] != 'S' || signature[1] != 'R')
    {
      e->Throw("Not a valid save file: " + name + ".");
    }
    if (signature[3]==0x06) isCompress = true; //cerr<<"probably compressed"<<endl;
#define LONG sizeof(int32_t) //sizeof(DInt)
#define ULONG LONG 


    bool isHdr64 = false;
    int isSysVar = 0x00;
    bool isArray = false;
    bool isStructure = false;
    //will start at TMESTAMP
    u_int64_t nextptr = LONG;
    u_int32_t ptr_low, ptr_high;
    int32_t rectype;
    int32_t UnknownLong;
    bool SomethingFussyHappened = true;

    //pass twice. First to define heap variables only (and ancillary data).

    while (1)
    {
      xdrs = xdrsfile; //back to file if we were smarting the xdr to read a char* due to compression.
      if (!seekFile(fid, nextptr)) break;
      if (!xdr_int32_t(xdrs, &rectype)) break;

      if (DEBUG_SAVERESTORE) cerr << "Offset " << nextptr << ": record type " << rectypes[min(23,rectype)] << endl;

      if (rectype == END_MARKER)
      {
        SomethingFussyHappened = false;
        break;
      }
      if (isHdr64)
      {
        u_int64_t my_ulong64;
        if (!xdr_uint64_t(xdrs, &my_ulong64)) break;
        nextptr = my_ulong64; //HDR64 is followed by 2 longs.
        if (!xdr_int32_t(xdrs, &UnknownLong)) break;
        if (!xdr_int32_t(xdrs, &UnknownLong)) break;
      } else //the 2 pointers may point together to a l64 address, bug #1545
      { //we read a sort of BigEndian format
		if (!xdr_uint32_t(xdrs, &ptr_low)) break;
		if (!xdr_uint32_t(xdrs, &ptr_high)) break;
		nextptr = ptr_low;
		u_int64_t tmp = ptr_high;
        nextptr |= (tmp << 32);
        if (!xdr_int32_t(xdrs, &UnknownLong)) break; //only 1 long following in non-HDR64 format
        if (nextptr <=LONG) e->Throw("error in pointers, please report.");
      }

      //dispatch accordingly:

      isSysVar = 0x00;
      isArray = false;
      isStructure = false;
      const auto currentptr = restorePosition();

      switch ((int) rectype) {
        case TIMESTAMP: {
          if (nextptr < 1024)
          {
            //            cerr << "version offset < 1024... probably a compressed file" << endl;
            //            Message("sorry, can''t deal with this yet.  if possible, save without the \"COMPRESS\" flag.");
            isCompress = true;
          }
          if (isCompress) xdrs = uncompress_trick(fid, xdrsmem, expanded, nextptr, currentptr, fileSize);
          if (verbose)
          {
            if (isCompress) Message("Portable (XDR) compressed SAVE/RESTORE file.");
            else Message("Portable (XDR) SAVE/RESTORE file.");
          }
          std::string date, user, host;
          if (!getTimeUserHost(xdrs, date, user, host))
            cerr << "error in TIMESTAMP" << endl;
          else if (verbose)
            Message("Save file written by " + user + "@" + host + ", " + date);
          break;
        }
        case VERSION_MARKER:
          if (isCompress) xdrs = uncompress_trick(fid, xdrsmem, expanded, nextptr, currentptr, fileSize);
          if (!getVersion(xdrs))
          {
            cerr << "error in VERSION" << endl;
            break;
          }
          break;
      case PROMOTE64:
          isHdr64 = true;
		  Message("Using unsupported PROMOTE64 pointers, expect problems.");
          break;
      case IDENTIFICATION:
          if (verbose)
          {
            if (isCompress) xdrs = uncompress_trick(fid, xdrsmem, expanded, nextptr, currentptr, fileSize);
            if (!getIdentification(xdrs))
            {
              cerr << "error in AUTHOR" << endl;
              break;
            }
          }
          break;
      case NOTICE:
          if (isCompress) xdrs = uncompress_trick(fid, xdrsmem, expanded, nextptr, currentptr, fileSize);
          if (!getNotice(xdrs))
          {
            cerr << "error in NOTICE" << endl;
            break;
          }
          break;
        case DESCRIPTION_MARKER:
          if (verbose || hasDescription)
          {
            if (isCompress) xdrs = uncompress_trick(fid, xdrsmem, expanded, nextptr, currentptr, fileSize);
            std::string descr = getDescription(xdrs);
            if (verbose) Message("Description: " + descr);
	    // AC 20200323 no "else" possible here, see above
            if (hasDescription) e->SetKW(DESCRIPTION, new DStringGDL(descr));
          }
          break;
      case COMMONBLOCK:
          if (isCompress) xdrs = uncompress_trick(fid, xdrsmem, expanded, nextptr, currentptr, fileSize);
          if (!defineCommonBlock(e, xdrs, verboselevel))
          {
            cerr << "error in COMMONBLOCK" << endl;
            break;
          }
          break;
      case HEAP_HEADER: // IS IN PREAMBLE since version 5. BEFORE ANY REFERENCE TO HEAP.
          if (isCompress) xdrs = uncompress_trick(fid, xdrsmem, expanded, nextptr, currentptr, fileSize);
        {
          int32_t elementcount;
          if (!xdr_int32_t(xdrs, &elementcount)) break;
          if (DEBUG_SAVERESTORE) cerr << "Heap indexes, " << elementcount << " elements: ";
          for (int32_t i = 0; i < elementcount; ++i)
          {
            int32_t index;
            if (!xdr_int32_t(xdrs, &index)) break;
            if (DEBUG_SAVERESTORE) cerr << index << ",";
          }
          if (DEBUG_SAVERESTORE) cerr << endl;
          break;
        }
        case HEAP_DATA: //define all HEAP_DATA variable but do not fill them yet
          if (isCompress) xdrs = uncompress_trick(fid, xdrsmem, expanded, nextptr, currentptr, fileSize);
        {
          int32_t heap_index = 0;
          if (!xdr_int32_t(xdrs, &heap_index)) break;
          int32_t heap_unknown = 0;
          if (!xdr_int32_t(xdrs, &heap_unknown)) break; // start of TYPEDESC
          bool isObjStruct=false;
          RestoredValue value(getVariable(e, xdrs, isSysVar, isObjStruct));
          BaseGDL* ret = value.get();
          if (ret == NULL)
          {
            e->Throw("error reading heap variable definition.");
          }

          auto entry = heap.entries.emplace(heap_index, RestoredHeapEntry{ret, 0});
          if (!entry.second) e->Throw("Duplicate heap index in " + name + ".");
          entry.first->second.pointer = isObjStruct
              ? e->NewObjHeap(1, static_cast<DStructGDL*>(ret)) : e->NewHeap(1, ret);
          value.release(); // The interpreter heap now owns the value.

          if (ret == NullGDL::GetSingleInstance()) break; //no data follows

          // should be at varstat=VARSTAT to read data
          int32_t varstart = 0;
          if (!xdr_int32_t(xdrs, &varstart)) break;
          if (varstart != VARSTART)
          {
            e->Throw("Lost track in HEAP_DATA definition at offset " + i2s(nextptr));

          }
        }
          break;
        default:
          break;
      }
    }

    if (SomethingFussyHappened)
    {
      e->Throw("Error Reading File: " + name + ".");
    }

    //from then, saveFileHeapMap.second contains heap DPtr.

    //Then on second pass, define normal variables that may be pointers to heap.
    if (DEBUG_SAVERESTORE) cerr << "Second Pass"<<endl;
    nextptr = LONG;
    SomethingFussyHappened = true;

    while (1)
    {

      xdrs = xdrsfile; //back to file if we were smarting the xdr to read a char* due to compression.
      if (!seekFile(fid, nextptr)) break;
      if (!xdr_int32_t(xdrs, &rectype)) break;

      if (DEBUG_SAVERESTORE) cerr << "Offset " << nextptr << ": record type " << rectypes[min(23,rectype)] << endl;

      if (rectype == END_MARKER)
      {
        SomethingFussyHappened = false;
		//test if something behind END_MARKER
		nextptr+=16; //jump to end of normal file, may be EOF
		xdrs = xdrsfile; //back to file if we were smarting the xdr to read a char* due to compression.
		if (!seekFile(fid, nextptr)) break;
		int32_t save_routine_version=0;
		if (!xdr_int32_t(xdrs, &save_routine_version)) break;
		if (save_routine_version != GDL_SAVE_ROUTINES_VERSION) {
		  Message ("This SAVE file ( version "+i2s(save_routine_version)+") is not compatible with Current version ("+i2s(GDL_SAVE_ROUTINES_VERSION)+"), saved routines cannot be restored.");
		  goto endoffile;
		}
		nextptr+=4;
		
		while (1) {
		  xdrs = xdrsfile; //back to file if we were smarting the xdr to read a char* due to compression.
		  if (!seekFile(fid, nextptr)) break;
		  if (!xdr_int32_t(xdrs, &rectype)) break;

		  if (DEBUG_SAVERESTORE) cerr << "Offset " << nextptr << ": record type " << rectypes[min(24,rectype)] << endl;
		  if (isHdr64) {
			u_int64_t my_ulong64;
			if (!xdr_uint64_t(xdrs, &my_ulong64)) break;
			nextptr = my_ulong64;
			if (!xdr_int32_t(xdrs, &UnknownLong)) break;
			if (!xdr_int32_t(xdrs, &UnknownLong)) break;
		  } else {//we read a sort of BigEndian format
			if (!xdr_uint32_t(xdrs, &ptr_low)) break;
			if (!xdr_uint32_t(xdrs, &ptr_high)) break;
			nextptr = ptr_low;
			u_int64_t tmp = ptr_high;
			nextptr |= (tmp << 32);
			if (!xdr_int32_t(xdrs, &UnknownLong)) break;
		  }

		  //dispatch accordingly:

		  isSysVar = 0x00;
		  isArray = false;
		  isStructure = false;
		  const auto currentptr = restorePosition();

		  switch ((int) rectype) {
		  case GDL_END_MARKER:
			goto endoffile;
		  case GDL_COMPILED:
			if (isCompress) xdrs = uncompress_trick(fid, xdrsmem, expanded, nextptr, currentptr, fileSize);
			if (!getDSubUD(e, xdrs, verbose, doSkipExisting)) {
			  cerr << "error in COMPILED" << endl;
        break;
      }
			break;
		  default:
			goto endoffile;
			break;
		  }
		}
	  }
      if (isHdr64)
      {
        u_int64_t my_ulong64;
        if (!xdr_uint64_t(xdrs, &my_ulong64)) break;
        nextptr = my_ulong64;
        if (!xdr_int32_t(xdrs, &UnknownLong)) break;
        if (!xdr_int32_t(xdrs, &UnknownLong)) break;
      } else {//we read a sort of BigEndian format
		if (!xdr_uint32_t(xdrs, &ptr_low)) break;
		if (!xdr_uint32_t(xdrs, &ptr_high)) break;
		nextptr = ptr_low;
		u_int64_t tmp = ptr_high;
        nextptr |= (tmp << 32);
        if (!xdr_int32_t(xdrs, &UnknownLong)) break;
      }

      //dispatch accordingly:

      isSysVar = 0x00;
      isArray = false;
      isStructure = false;
      const auto currentptr = restorePosition();

      switch ((int) rectype) {
      case SYSTEM_VARIABLE:
        if (DEBUG_SAVERESTORE) cerr<<"SYSTEM ";
          isSysVar = 0x02; //see? no break. defines a read-write system variable (default)
      case VARIABLE:
        if (DEBUG_SAVERESTORE) cerr<<"Variable ";
          if (isCompress) xdrs = uncompress_trick(fid, xdrsmem, expanded, nextptr, currentptr, fileSize);
        {
          std::string varName;
          if (!readXdrString(xdrs, varName, 2048)) break;
          if (DEBUG_SAVERESTORE) cerr<<varName<<endl;
          bool isObjStruct=false;
          RestoredValue value(getVariable(e, xdrs, isSysVar, isObjStruct));
          BaseGDL* ret = value.get();
          if (ret == NULL)
          {
            Message("Unable to restore " + varName +".");
            break;
          }
          if (isObjStruct) std::cerr<<"Problem: found an Object in normal variable processing -- should not happen.\n";
          // should be at varstat=VARSTAT to read data
          int32_t varstart = 0;
          if (!xdr_int32_t(xdrs, &varstart)) break;
          if (varstart != VARSTART)
          {
            e->Throw("Lost track in VARIABLE definition at offset " + i2s(nextptr));
          }

          if (const char* error = fillVariableData(xdrs, ret, heap.entries))
            e->Throw(std::string(error) + " in " + name + ".");
          if (isSysVar & 0x03) { //readonly system var
			std::string name=varName.substr(1);
		    if (FindInVarList(sysVarRdOnlyList, name) != NULL) { //exists as readonly
			  if (FindInVarList(sysVarNoSaveList, name) != NULL) { //is a system-defined readonly, not updateable.
				Message("Read only system defined system variable not restored: " + varName);
			  } else {
			    Message("Attempt to write to a readonly variable: " + varName);
			  }
			} else systemReadonlyVariableVector.emplace_back(varName, std::move(value));
		  }
          else if (isSysVar & 0x02) systemVariableVector.emplace_back(varName, std::move(value));
          else variableVector.emplace_back(varName, std::move(value));
        }
          break;
      case HEAP_DATA: //use previous variable, now that the list of heap pointers is complete.
          if (isCompress) xdrs = uncompress_trick(fid, xdrsmem, expanded, nextptr, currentptr, fileSize);
        {
          int32_t heap_index = 0;
          if (!xdr_int32_t(xdrs, &heap_index)) break;
          int32_t heap_unknown = 0;
          if (!xdr_int32_t(xdrs, &heap_unknown)) break; // start of TYPEDESC
          const auto entry = heap.entries.find(heap_index);
          if (entry == heap.entries.end())
            e->Throw("Lost track in HEAP VARIABLE definition at offset " + i2s(nextptr));
          BaseGDL* ret = entry->second.value;
          if (ret == NullGDL::GetSingleInstance()) break; // No VARSTART or payload.
          bool isObjStruct=false;
          {
            RestoredValue descriptor(getVariable(e, xdrs, isSysVar, isObjStruct));
            int32_t varstart;
            if (!descriptor || !xdr_int32_t(xdrs, &varstart) || varstart != VARSTART)
              e->Throw("Lost track in HEAP_DATA definition at offset " + i2s(nextptr));
          }
          if (const char* error = fillVariableData(xdrs, ret, heap.entries))
            e->Throw(std::string(error) + " in " + name + ".");
          if (DEBUG_SAVERESTORE) std::cerr<<"at offset #"<<entry->second.pointer<<std::endl;
        }
          break;
      default:
          break;
      }
    }
endoffile:    
    expanded.reset();
    file.reset();

    if (SomethingFussyHappened) e->Throw("Error Reading File: " + name + ".");
    // Queued variables now own their references. Drop the initial reference
    // from each HEAP_DATA allocation before transferring variables to the caller.
    for (const auto& entry : heap.entries) {
      GDLInterpreter::DecRef(entry.second.pointer);
      GDLInterpreter::DecRefObj(entry.second.pointer);
    }
    heap.entries.clear();

    while (!systemVariableVector.empty())
    {
      restoreSystemVariable(e, systemVariableVector.back().first, std::move(systemVariableVector.back().second));
      if (verbose) Message("Restored system variable: " + (systemVariableVector.back()).first);
      systemVariableVector.pop_back();
    }
    while (!systemReadonlyVariableVector.empty())
    {
      restoreSystemVariable(e, systemReadonlyVariableVector.back().first, std::move(systemReadonlyVariableVector.back().second), true);
      if (verbose) Message("Restored system variable: " + (systemReadonlyVariableVector.back()).first);
      systemReadonlyVariableVector.pop_back();
    }
    while (!variableVector.empty())
    {
      restoreNormalVariable(e, variableVector.back().first, variableVector.back().second.get());
      variableVector.back().second.release();
      if (verbose) Message("Restored variable: " + (variableVector.back()).first+".");
      variableVector.pop_back();
    }
  }

  void gdl_restore(EnvT* e) {
    DString name;
    // IDL allows here also arrays of length 1
    static int FILENAME = e->KeywordIx("FILENAME");
    if (e->NParam() > 0) e->AssureScalarPar<DStringGDL>(0, name);
    else if (e->KeywordPresent(FILENAME)) e->AssureScalarKW<DStringGDL>(FILENAME, name);
    else name = "idlsave.dat";
    RestoreFile(e, gdlpath::Expand(name));
  }

  void RestoreRoutines(const std::string& name, bool verbose) {
    EnvT env(nullptr, libProList[LibProIx("RESTORE")]);
    if (verbose) env.SetKeyword("VERBOSE", new DIntGDL(1));
    RestoreFile(&env, name);
  }

// This adds in heaplist map:: all the OBJ or normal HEAP adresses of variables that are part of any named variable that are to be SAVEd.
// GDL has 2 heaplists, one for OBJ and the other for normal pointers, but I've insured that the index in these maps is common, so
// it is just as if there was only one heap list, as in IDL.
  void addToHeapList(EnvT* e, BaseGDL* var)
  {
    if (var->Type() == GDL_PTR) {
      for (SizeT ielem = 0; ielem < var->N_Elements(); ++ielem) {
        DPtr subptr = (*static_cast<DPtrGDL*> (var))[ielem];
        if (subptr > 0) {
          const auto itheap = heapIndexMapSave.find(subptr);
          if ( itheap==heapIndexMapSave.end() ) {
            try {
              BaseGDL* v = e->GetHeap(subptr);  //this pointed-to heap value MAY NOT EXIST. It may have been destroyed.
            heapIndexMapSave.emplace(subptr, subptr);
              if (DEBUG_SAVERESTORE)   std::cerr<<"Adding Heaplist PTR: HeapIndex="<<subptr<<", id="<<std::hex<<v<<std::dec<<std::endl;
            if (v && v!=NullGDL::GetSingleInstance()) addToHeapList(e, v);
            } catch( GDLInterpreter::HeapException& hEx)
            {
              if (DEBUG_SAVERESTORE) std::cerr<<"PTR ID<"<<subptr<<"> not found."<<std::endl;      
            }
          }
        }
      }
    } else if (var->Type() == GDL_OBJ) {
      for (SizeT ielem = 0; ielem < var->N_Elements(); ++ielem) {
        DObj subptr = (*static_cast<DObjGDL*> (var))[ielem];
        if (subptr > 0) {
          const auto itheap = heapIndexMapSave.find(subptr);
          if ( itheap==heapIndexMapSave.end() ) {
            try {
              BaseGDL* v = e->GetObjHeap(subptr); //remember subptr IS uniquely increasing between OBJ and PTR Heaps indexes, but v is to be found in OBJ.
              heapIndexMapSave.emplace(subptr, subptr);
              if (DEBUG_SAVERESTORE)   std::cerr<<"Adding Heaplist OBJ: HeapIndex="<<subptr<<", id="<<std::hex<<v<<std::dec<<std::endl;
            if (v && v!=NullGDL::GetSingleInstance() ) addToHeapList(e, v);
            } catch( GDLInterpreter::HeapException& hEx)
            {
              if (DEBUG_SAVERESTORE) std::cerr<<"OBJ ID <"<<subptr<<"> not found."<<std::endl;      
            }
          }
        }
      }
    } else if (var->Type() == GDL_STRUCT) {
      DStructGDL* str = static_cast<DStructGDL*> (var);
      for (SizeT ielem = 0; ielem < var->N_Elements(); ++ielem) {
        for (int itag = 0; itag < str->NTags(); ++itag) {
          BaseGDL* v = str->GetTag(itag, ielem);
          if (v && v!=NullGDL::GetSingleInstance() ) addToHeapList(e, v);
        }
      }
    }
    return;
  }

  u_int64_t writeHeapList(XDR* xdrs) {
// writing heap list for IDL compatiblilty implies to "mimic" the single heap list of IDL.
//We write the PTRs first, then the OBJs after. OBJ ptrs will thus start at the last value held by PTRs plus one.
    int32_t elementcount = heapIndexMapSave.size();
    if (elementcount < 1) return savePosition();
    u_int64_t cur = writeNewRecordHeader(xdrs, HEAP_HEADER); //HEAP_HEADER
    xdr_int32_t(xdrs, &elementcount);
    if (DEBUG_SAVERESTORE) cerr << "Heap indexes, " << elementcount << " elements: ";
    for (const auto& entry : heapIndexMapSave) {
      int32_t index = entry.second;
      xdr_int32_t(xdrs, &index);
      if (DEBUG_SAVERESTORE) cerr << index << ",";
    }
    if (DEBUG_SAVERESTORE) cerr << endl;
    u_int64_t next = updateNewRecordHeader(xdrs, cur);
    return next;
  }

  u_int64_t writeCommonList(EnvT*e, XDR* xdrs, std::string commonname) {
   if (DEBUG_SAVERESTORE) std::cerr<<"Writing Common "<<commonname<<std::endl;
    EnvStackT& callStack = e->Interpreter()->CallStack();
    int32_t curlevnum = callStack.size();
    DSubUD* pro = static_cast<DSubUD*> (callStack[curlevnum - 1]->GetPro());
    DCommon* c=pro->Common(commonname);
    int32_t ncommonvars = c->NVar();
    if (ncommonvars < 1) return savePosition();
    u_int64_t cur = writeNewRecordHeader(xdrs, COMMONBLOCK); //COMMON
    xdr_int32_t(xdrs, &ncommonvars);
    char* name = (char*)commonname.c_str();
    u_int len=c->Name().size();
    xdr_string(xdrs, &name, len);
    char* varnames[ncommonvars];
    u_int lens[ncommonvars];
    for (int i = 0; i < ncommonvars; ++i) {
      varnames[i] = (char*)c->VarName(i).c_str();
     if (DEBUG_SAVERESTORE)     std::cerr<<"        Name   "<<c->VarName(i)<<std::endl;
     }
    for (int i = 0; i < ncommonvars; ++i) lens[i] = c->VarName(i).size();
    for (int i = 0; i < ncommonvars; ++i) xdr_string(xdrs, &varnames[i], lens[i]);    
    u_int64_t next = updateNewRecordHeader(xdrs, cur);
    if (DEBUG_SAVERESTORE) std::cerr<<std::endl;
    return next;
  } 
  bool myfunctionToSortStringsInPair (std::pair<std::string, BaseGDL*> i, std::pair<std::string, BaseGDL*> j) { return (i.first>j.first); }      
  // new fast save.
  static void saveFile(EnvT* e, DString& name) {

    // xdr() is used through all the following. I program here xdr to use the 8, 16, 32 and 64 bits length
    // types of GDL/IDL (BYTE,INT,LONG,LONG64). However, a risk exist in some architectures that the real length
    // of DInt, DLong etc is not really the expected one (16 and 32 respectively). So the following is a test on these
    // lengths. If the test fails, 1) GDL is false for this architecture and that needs to be reported and
    // 2) gdl_restore cannot work.

    if (safetyTested == false)
    {
      isSafe = testSafety();
      if (!isSafe) e->Throw("Severe: internal representation of integers in this version of GDL is wrong, please report. Aborting unsafe use of RESTORE.");
      safetyTested = true;
    }
    //if testSafety is correct, DLong and int32_t , DInt and int16_t etc have the same meaning.
  
    //empty maps etc by security.
    heapIndexMapSave.clear();
    savedStructNames.clear();
    
    static int VERBOSE = e->KeywordIx("VERBOSE");
    bool verbose = e->KeywordSet(VERBOSE);
    DLong verboselevel=(verbose?1:0);
    if (verbose) e->AssureLongScalarKW(VERBOSE,verboselevel);

	//variables or routines, not both. Note this is not a GDL requirement, merely for compatibility.
	bool wantsToSaveVariables=false;
    static int VARIABLES = e->KeywordIx("VARIABLES");
    bool doVars=e->KeywordSet(VARIABLES);
	if (doVars) wantsToSaveVariables=true;
    static int ALL = e->KeywordIx("ALL");
    bool allVars=e->KeywordSet(ALL);
	if (allVars) wantsToSaveVariables=true;
    static int SYSTEM_VARIABLES = e->KeywordIx("SYSTEM_VARIABLES");
    bool doSys=e->KeywordSet(SYSTEM_VARIABLES);
	if (doSys) wantsToSaveVariables=true;
    static int COMM = e->KeywordIx("COMM");
    bool doComm=e->KeywordSet(COMM);
	if (doComm) wantsToSaveVariables=true;
    static int ROUTINES=e->KeywordIx("ROUTINES");
    bool doRoutines =e->KeywordSet(ROUTINES);
	if (doRoutines && wantsToSaveVariables) e->Throw("Conflicting keywords.");
    if (allVars) {
      doSys=true;
      doComm=true;
      doVars=true;
    }

	static int COMPRESS = e->KeywordIx("COMPRESS");
	save_compress = (e->KeywordSet(COMPRESS));

	static int FILENAME = e->KeywordIx("FILENAME");

    static int DESCRIPTION = e->KeywordIx("DESCRIPTION");
    bool needsDescription = e->KeywordPresent(DESCRIPTION);

	static int IGNORE_NOSAVE = e->KeywordIx("IGNORE_NOSAVE");
	bool ignore_nosave=e->KeywordPresent(IGNORE_NOSAVE);
    
    DStringGDL* description=NULL;
    if (needsDescription) description=e->GetKWAs<DStringGDL>(DESCRIPTION);

    std::vector<std::pair<std::string, BaseGDL*> > variableVector;
    std::vector<std::pair<std::string, BaseGDL*> > systemVariableVector;
//    std::vector<std::pair<std::string, BaseGDL*> > systemReadonlyVariableVector; //for readonly variables //not used
    set<string> commonList;
// versioning for safety of future changes in parser (for saved routine code)	
	int32_t save_routine_version = GDL_SAVE_ROUTINES_VERSION;
//Variables
    std::queue<std::pair<std::string, BaseGDL*> >varNameList;

    long nparam=e->NParam();
//Saving routines excludes saving anything else (same as IDL in fact)
	if (doRoutines) {
	  doVars=false;
	  doSys=false;
	  doComm=false;
	} else {
      if (!doComm && !doSys) doVars=(doVars||(nparam==0));
	}

    if (doSys)
    {
      SizeT nVar = sysVarList.size();
      for (SizeT v = 0; v < nVar; ++v)
      {
        DVar* var = sysVarList[v];
        DString sysVarName = var->Name();
        if (FindInVarList(sysVarNoSaveList, sysVarName) != NULL) continue; //only those need to be absent from a SVAE file. User-defined readonly sysVars CAN be written to a SAVE file.
        systemVariableVector.push_back(make_pair("!" + sysVarName, var->Data()));
      }
      std::sort (systemVariableVector.begin(), systemVariableVector.end(),  myfunctionToSortStringsInPair);
    }

    if (doVars) 
    {
      //will list (all) variables, incl. common defined, at desired level.
      EnvStackT& callStack = e->Interpreter()->CallStack();
      DLong curlevnum = callStack.size();
      DSubUD* pro = static_cast<DSubUD*> (callStack[curlevnum-1]->GetPro());

      SizeT nVar = pro->Size(); // # var in GDL for desired level 
      SizeT nComm = pro->CommonsSize(); // # has commons?
      SizeT nTotVar = nVar + nComm; //All the variables availables at that lev.

      if (nTotVar > 0)
      {
        if (nComm > 0)
        {
          DStringGDL* list = static_cast<DStringGDL*> (pro->GetCommonVarNameList());
          for (SizeT i = 0; i < list->N_Elements(); ++i) {
            BaseGDL** var =  pro->GetCommonVarPtr((*list)[i]);
            if (*var != NULL) varNameList.push(make_pair((*list)[i],*var));
          }
        }
        if (nVar > 0 )
        {
          // with recursion, this call may have fewer entries than the routine has variables
          for (SizeT i = 0; i < nVar && i < callStack[curlevnum - 1]->EnvSize(); ++i) {
            BaseGDL* var = callStack[curlevnum - 1]->GetTheKW(i); //NULL variables must be saved too
            if (var != NULL) varNameList.push(make_pair(pro->GetVarName(i),var));
          }
        }
      }
    }

    if (doComm)
    {
      //will list (all) variables, incl. common defined, at desired level.
      EnvStackT& callStack = e->Interpreter()->CallStack();
      DLong curlevnum = callStack.size();
      DSubUD* pro = static_cast<DSubUD*> (callStack[curlevnum - 1]->GetPro());

      SizeT nComm = pro->CommonsSize(); // # has commons?
      if (nComm > 0)
      {
        DStringGDL* list = static_cast<DStringGDL*> (pro->GetCommonVarNameList());
        for (SizeT i = 0; i < list->N_Elements(); ++i)
        {
          DCommonBase* common = pro->FindCommon((*list)[i]);
          commonList.insert(common->Name());
        }
      }
	}

	if (!doRoutines) {
	  for (int i = 0; i < nparam; ++i) {
		BaseGDL* var = e->GetPar(i);
		if (var == NULL) {
		  Message("Undefined item not saved: " + e->GetParString(i));
		} else //var exists, but may have been already done by doVars.
		{
		  if (!doVars) varNameList.push(make_pair(e->GetParString(i), var));
		}
	  }

	  while (!varNameList.empty()) {
		std::string varName = varNameList.front().first;
		BaseGDL* var = varNameList.front().second;
		varNameList.pop();
		if (var->N_Elements() == 0) Message("Undefined item not saved: " + varName + ".");
		else {
		  //sytem variables are saved with /SYSTEM. This is a special case, test: try "SAVE,!P" with IDL:
		  //<Expression> xxx generates an error.
		  if (varName.substr(0, 1) == "<") e->Throw("Expression must be named variable in this context:" + varName);
		  else {
			//examine variable. Cases: in common, normal. remove common name if necessary.
			std::size_t pos = varName.find("(", 0);
			if (pos != std::string::npos) varName = varName.substr(0, pos - 1); //one Blank.
			variableVector.push_back(make_pair(varName, var));
		  }
		}
	  }

	  //Now, do we have heap variables in the variableVector (pointers)? If yes, we add these BaseGDL* to the heaplist unique list.
	  //we then write the heap variables first.
	  //then, anytime a pointer is found in any normal variable, instead of writing the data we will
	  //just write the index of the pointed-to address in the heaplist.
	  std::vector<std::pair<std::string, BaseGDL*> >::iterator itvar;
	  for (itvar = variableVector.begin(); itvar != variableVector.end(); ++itvar) {
		addToHeapList(e, itvar->second);
	  }
	  //NOTE: the following will not presently keep the information of a sysvar and readonly sysvar in heap. Which
	  //is probably overkill?
	  for (itvar = systemVariableVector.begin(); itvar != systemVariableVector.end(); ++itvar) {
		addToHeapList(e, itvar->second);
	  }
	  //    for (itvar=systemReadonlyVariableVector.begin(); itvar!=systemReadonlyVariableVector.end(); ++itvar) {
	  //      addToHeapList(e, itvar->second);
	  //    }    
	}
	
    if (e->KeywordPresent(FILENAME))
    {
      e->AssureScalarKW<DStringGDL>(FILENAME, name);
    } else name = "idlsave.dat";

    name = gdlpath::Expand(name, gdlpath::Access::write);

    XdrFile file = fopenLocked(name.c_str(), "wb+");
    save_fid = file.get();
    if (save_fid == NULL) e->Throw("Error opening file. Unit: XXXX, File: " + name + ".");

    XDR xdrFile;
    XDR* xdrs = &xdrFile;
    xdrstdio_create(xdrs, save_fid, XDR_ENCODE);

    SizeT returned;
    char signature[4]={'S','R',0x00,0x04};
    if (save_compress) signature[3]=0x06;
    returned = fwrite(signature, 4, 1, save_fid);

#define LONG sizeof(int32_t) //sizeof(DInt)
#define ULONG LONG 


    //will start at TIMESTAMP if not /ROUTINE
    u_int64_t nextptr = LONG;
    u_int64_t oldptr = 0;

    seekSaveFile(nextptr);

if (!doRoutines){    
    const int    MAX_DATE_STRING_LENGTH = 80;
    time_t t=time(0);
    struct tm * tstruct;
    tstruct=localtime(&t);
    std::array<char, MAX_DATE_STRING_LENGTH> saveFileDatestring{};
    const char *dateformat="%a %h %d %T %Y";// day,month,day number,time,year
    SizeT res=strftime(saveFileDatestring.data(),saveFileDatestring.size(),dateformat,tstruct);
    std::string saveFileUser = GetEnvString( "USER");
    std::string saveFileHost = ""; //GetEnvString( "HOST");
//    if (saveFileHost == "") saveFileHost = GetEnvString( "HOSTNAME");
//    if (saveFileHost == "") {
#define GDL_HOST_NAME_MAX 255
      char gethost[GDL_HOST_NAME_MAX];
      size_t lgethost=GDL_HOST_NAME_MAX;
      // don't know if this primitive is available on Mac OS X
      int success = gethostname(gethost, lgethost);
      if( success == 0) saveFileHost=string(gethost);
//    }
    //TIMESTAMP
    nextptr=writeTimeUserHost(xdrs, saveFileDatestring.data(), (char*)saveFileUser.c_str(), (char*)saveFileHost.c_str());
    int32_t format=9; //IDL v. 6.1 ++
    DStructGDL* version = SysVar::Version();
    static unsigned osTag = version->Desc()->TagIndex( "OS");
    static unsigned archTag = version->Desc()->TagIndex( "ARCH");
    static unsigned releaseTag = version->Desc()->TagIndex( "RELEASE");
    DString os = (*static_cast<DStringGDL*>( version->GetTag( osTag, 0)))[0];
    DString arch = (*static_cast<DStringGDL*>( version->GetTag( archTag, 0)))[0];
    DString release = (*static_cast<DStringGDL*>( version->GetTag( releaseTag, 0)))[0];
    //VERSION
    nextptr=writeVersion(xdrs, &format, (char*)arch.c_str(), (char*) os.c_str() , (char*) release.c_str());
    //HEAPLIST
    if (heapIndexMapSave.size() > 0) nextptr=writeHeapList(xdrs);
    // promote64: NO!
//    //notice:
//    std::string notice="Made by GDL, a free software program that you can redistribute and/or modify"
//                       " under the terms of the GPL, use at your own risks.";
//    nextptr=writeNotice(xdrs, (char*)notice.c_str());
    if (description!=NULL)  nextptr=writeDescription(xdrs,(char*)((*description)[0].c_str()));
    
    //COMMON
    std::set<std::string>::iterator itcommon;
    for (itcommon=commonList.begin(); itcommon!=commonList.end(); ++itcommon) {      
      nextptr=writeCommonList(e, xdrs, *itcommon);
      if (verboselevel>0) Message("Saved common block: " + *itcommon);
    }
    //HEAP Variables: all terminal variables pointed by, OBJs or PTRs
    oldptr=nextptr; //will test if number goes down: would be an error until the 64 bit xdr write is not fixed
    
    if (heapIndexMapSave.size() > 0) { //there is some heap...
      // The enumeration arrays own one reference to every entry, including unsaved ones.
      auto writeEntries = [&](const auto& entries, bool objects) {
        for (SizeT i = 0; i < entries->N_Elements(); ++i) {
          nextptr = writeHeapVariable(e, xdrs, (*entries)[i], objects);
          if (nextptr < oldptr) return false;
          oldptr = nextptr;
        }
        return true;
      };
      using PtrList = std::unique_ptr<DPtrGDL, GDLValueDeleter>;
      using ObjList = std::unique_ptr<DObjGDL, GDLValueDeleter>;
      if (!writeEntries(PtrList(e->Interpreter()->GetAllHeap()), false)) goto fail;
      if (!writeEntries(ObjList(e->Interpreter()->GetAllObjHeap()), true)) goto fail;
    }

//
//    while (!systemReadonlyVariableVector.empty())
//    {
//      nextptr = writeNormalVariable(xdrs, systemReadonlyVariableVector.back().first, (systemReadonlyVariableVector.back()).second, 0x3);
//      if (verboselevel > 0) Message("Saved variable: " + (systemReadonlyVariableVector.back()).first + ".");
//      systemReadonlyVariableVector.pop_back();
//    }
    while (!systemVariableVector.empty())
    {
      nextptr = writeNormalVariable(xdrs, systemVariableVector.back().first, (systemVariableVector.back()).second, 0x2); if (nextptr < oldptr) goto fail;oldptr=nextptr;
      if (verboselevel > 0) Message("SAVE: Saved system variable: " + (systemVariableVector.back()).first + ".");
      systemVariableVector.pop_back();
    }
    
    while (!variableVector.empty())
    { 
      nextptr=writeNormalVariable(xdrs, variableVector.back().first, (variableVector.back()).second); if (nextptr < oldptr) goto fail;oldptr=nextptr;
      if (verboselevel>0) Message("SAVE: Saved variable: " + (variableVector.back()).first+".");
      variableVector.pop_back();
    }
}
    nextptr=writeEnd(xdrs);
	//write Our save routine library version just after regular end. It will not be seen by IDL.

	xdr_int32_t(xdrs, &save_routine_version);
	
	if (doRoutines) {
	  if (nparam > 0) { //will not check nosave as the names are explicit
		for (int i = 0; i < nparam; ++i) {
		  DString name;
		  bool notFound=true;
		  e->AssureStringScalarPar(i,name);
		  name = StrUpCase(name);
          DPro *p = GetDPro(name);
          if (p && p->GetSCC() != NULL) {
              nextptr = writeDSubUD(xdrs, p, true);
              notFound = false;
          }
		  //May also exist as a FUN, see e.g. TIC & TOC
          DFun * f = GetDFun(name);
          if (f && f->GetSCC() != NULL) {
				nextptr = writeDSubUD(xdrs, f, false);
				notFound = false;
          }
		  if (notFound) Message("Undefined item not saved: "+name);
		}
	  } else { //wil not save NoSave pro/funs unless IGNORE_NOSAVE is set
		for (ProListT::iterator i = proList.begin(); i != proList.end(); ++i) {
		  DPro * p = (*i);
		  //		std::cerr<<"PRO: "<<p->ObjectName()<<std::endl;
		  if (ignore_nosave || !(p->isNoSave())) nextptr = writeDSubUD(xdrs, p, true);
		}
		for (FunListT::iterator i = funList.begin(); i != funList.end(); ++i) {
		  DFun * f = (*i);
		  //		std::cerr<<"FUN: "<<f->ObjectName()<<std::endl;
		  if (ignore_nosave || !(f->isNoSave())) nextptr = writeDSubUD(xdrs, f, false);
		}
		for (SizeT i = 0; i < structList.size(); ++i) {
		  DStructDesc* s=structList[i];
		  for (auto j = 0; j < s->ProList().size(); ++j) {
			DPro * p = (s->ProList())[j];
			if (p->GetSCC() != NULL) if (ignore_nosave || !(p->isNoSave())) nextptr = writeDSubUD(xdrs, p, true);
		  }
		  for (auto j= 0 ; j < s->FunList().size(); ++j) {
			DFun * f = (s->FunList())[j];
  		    if (f->GetSCC() != NULL) if (ignore_nosave || !(f->isNoSave())) nextptr = writeDSubUD(xdrs, f, false);
		  }
		}

	  }
	}
	
    nextptr=writeGDLEnd(xdrs);
    xdr_destroy(xdrs);
    if (fflush(save_fid) != 0 || ferror(save_fid)) e->Throw("Error writing file: " + name + ".");
    if (save_compress) {
      // Records were compressed in place. Discard any bytes beyond the final GDL end marker.
      const auto end = tellFile(save_fid);
#if defined(_WIN32) && !defined(__CYGWIN__)
      if (end < 0 || _chsize_s(_fileno(save_fid), end) != 0)
#else
      if (end < 0 || ftruncate(fileno(save_fid), end) != 0)
#endif
        e->Throw("Error truncating file: " + name + ".");
    }
    return;
    fail:
    xdr_destroy(xdrs);
    e->Throw("GDL cannot yet write such large SAVE files. Try with less values. File "+name+" is invalid, remove it.");  
  }

  void gdl_save(EnvT* e) {
    DString filename;
    try {
      saveFile(e, filename);
    } catch (const SaveWriteError& error) {
      e->Throw(std::string(error.message) + " File: " + filename + ".");
    }
  }

//  void gdl_savetest(EnvT* e) {
//	long nparam = e->NParam();
//	if (nparam > 0) { //will not check nosave as the names are explicit
//	  for (int i = 0; i < nparam; ++i) {
//		DString name;
//		bool notFound = true;
//		e->AssureStringScalarPar(i, name);
//		name = StrUpCase(name);
//		for (ProListT::iterator i = proList.begin(); i != proList.end(); ++i) {
//		  if ((*i)->ObjectName() == name) {
//			std::cout << "-----------------------------------" << (*i)->ObjectName() << "----------------------------------------" << std::endl;
//			antlr::print_tree pt;
//			pt.pr_tree(static_cast<ProgNodeP> ((*i)->GetTree()));
//			break;
//		  }
//		}
//		//May also exist as a FUN, see e.g. TIC & TOC
//		for (FunListT::iterator i = funList.begin(); i != funList.end(); ++i) {
//		  if ((*i)->ObjectName() == name) {
//			std::cout << "-----------------------------------" << (*i)->ObjectName() << "----------------------------------------" << std::endl;
//			antlr::print_tree pt;
//			pt.pr_tree(static_cast<ProgNodeP> ((*i)->GetTree()));
//			break;
//		  }
//		}
//	  }
//	} else {
//	  for (ProListT::iterator i = proList.begin(); i != proList.end(); ++i) {
//		std::cout << "-----------------------------------" << (*i)->ObjectName() << "----------------------------------------" << std::endl;
//		antlr::print_tree pt;
//		pt.pr_tree(static_cast<ProgNodeP> ((*i)->GetTree()));
//	  }
//	  for (FunListT::iterator i = funList.begin(); i != funList.end(); ++i) {
//		std::cout << "-----------------------------------" << (*i)->ObjectName() << "----------------------------------------" << std::endl;
//		antlr::print_tree pt;
//		pt.pr_tree(static_cast<ProgNodeP> ((*i)->GetTree()));
//	  }
//	}
//  }
}

