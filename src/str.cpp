
/***************************************************************************
                          str.cpp  -  basic string manipulation functions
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

#include <algorithm>
#include <cstdlib>
#include <csignal>
#include <filesystem>
#ifdef _WIN32
#  include <io.h>
#else
#  include <unistd.h>
#endif

#include "str.hpp"
#include "gdlexception.hpp"
#include "gdlpath.hpp"
#include "initsysvar.hpp" // GDLPath();

namespace lib {
  std::string PathSeparator()
  {
#ifdef _WIN32
    if (lib::posixpaths) return std::string ("/");
    return std::string ("\\");
#else
    return std::string ("/");
#endif
  }
  
  std::string SearchPathSeparator()
  {
#ifdef _WIN32
    return std::string (";");
#else
    return std::string (":");
#endif
  }
  
  std::string ParentDirectoryIndicator()
  {
    return std::string ("..");
  }
}
//using namespace std;
//namespace lib {
//bool trace_arg();
//}

//GetEnvString and GetEnvPathString should be able to filter  <IDL_DEFAULT> like things 

std::string GetEnvString(const char* env)
{
  char* c=getenv(env);
  if( !c) return std::string("");
  return std::string(c);
}

//same but for a path: separator will be '\' for _WIN32
std::string GetEnvPathString(const char* env)
{
  std::string ret("");
  char* c=getenv(env);
  if( !c) return ret;
  ret=std::string(c);
#ifdef _WIN32
    std::replace(ret.begin(), ret.end(), '/', '\\');
#endif
  return ret;
}
DLong StrPos(const std::string& s, const std::string& searchStr, long pos, 
	     bool reverseOffset, bool reverseSearch)
{
  if( s == "") return -1;

  long strLen = s.length();
  if( pos == std::string::npos)
    {
      if( reverseSearch || reverseOffset)
	pos = strLen - 1;
      else
	pos = 0;
    }
  else
    {
      if( pos < 0) pos = 0;
      if( reverseOffset)
	pos = strLen - pos - 1;
    }

  if( searchStr == "")
    {
      if( pos >= strLen)
	return strLen - 1; 
      else 
	{
	  if( reverseSearch && pos < 0) return 0;
	  return pos;
	}
    }
  if( pos < 0) return -1;

  std::string::size_type res;
  if( reverseSearch)
    {
      res = s.rfind( searchStr, pos);
      if( res == std::string::npos) return -1;
    }
  else
    {
      res = s.find( searchStr, pos);
      if( res == std::string::npos) return -1;
    }

  return res;
}
//#define STRMID_DEBUG 
std::string StrMid(const std::string& s, long first, long len, bool reverse)
{
#ifdef STRMID_DEBUG
  std::cout << "DebugInfo: StrMid(\"" << s << "\"," << first <<","<<len<<","<<reverse<<") = ";//<<std::endl
#endif

  // (long)std::string::npos == -1
  if( len != std::string::npos && len <= 0)
    {
#ifdef STRMID_DEBUG
      std::cout << "." << std::endl;
#endif
      return std::string("");
    }
  long strLen = s.length();
  if( reverse)
    {
      if( first < 0) return std::string("");
      first = strLen - first -1;
    }

  if( first >= strLen) return std::string("");
  if( first < 0) first = 0; 

#ifdef STRMID_DEBUG
  std::cout << s.substr( first, len)<<"." << std::endl;
#endif
  return s.substr( first, len);
}

std::string StrCompress(const std::string& s, bool removeAll)
{
  SizeT strLen = s.length();
  if( strLen == 0) return std::string("");

  std::string res;

  if( removeAll)
    {
      for( SizeT i=0; i<strLen; ++i)
	if( s[i] != ' ' && s[i] != '\t') res += s[i];
      return res;
    }

  SizeT actPos = 0;
  while( actPos < strLen)
    {
      SizeT first = s.find_first_not_of(" \t",actPos);
      if( first >= strLen)
	{
	  res += " ";
	  break;
	}
      if( first != actPos) res += " ";

      SizeT last  = s.find_first_of(" \t",first);
      if( last >= strLen) last = strLen;
      actPos = last;

      res += s.substr( first, last-first);
    }

  return res;
}

void StrPut(std::string& s1, const std::string& s2, DLong pos)
{
  unsigned len1=s1.length();
  unsigned len2=s2.length();
  if( pos >= len1) return;
  unsigned n = (len1 > pos+len2) ? len2 : len1-pos;
  memcpy(&s1[pos], &s2[0], n); //without problem since C++11 
//twice slower than above:  s1.replace( pos, n, s2, 0, n);
}

std::string StrUpCase(const std::string& s)
{
  unsigned len=s.length();
  char const *sCStr=s.c_str();
  char* r = new char[len+1];
  ArrayGuard<char> guard( r);
  r[len]=0;
  for(unsigned i=0;i<len;i++)
  r[i]=std::toupper(sCStr[i]);
  return std::string(r);
}
void StrUpCaseInplace( std::string& s)
{
  unsigned len=s.length();
  //   char const *sCStr=s.c_str();
  //   char* r = new char[len+1];
  //   ArrayGuard<char> guard( r);
  //   r[len]=0;
  for(unsigned i=0;i<len;i++)
  s[i]=std::toupper(s[i]);
}

std::string StrLowCase(const std::string& s)
{
  unsigned len=s.length();
  char const *sCStr=s.c_str();
  char* r = new char[len+1];
  ArrayGuard<char> guard( r);
  r[len]=0;
  for(unsigned i=0;i<len;i++)
  r[i]=std::tolower(sCStr[i]);
  return std::string(r);
}
void StrLowCaseInplace(std::string& s)
{
  unsigned len=s.length();
  //   char const *sCStr=s.c_str();
  for(unsigned i=0;i<len;i++)
  s[i]=std::tolower(s[i]);
}

// replacement for library routine 
// double strtod( const char* cStart, char** cEnd);
// to hanlde d/D instead of e/E (e. g. 1.2D5)
// this is done very slow by copying the string and replacing the d/D with e/E
// however, it is done only, if strtod stops at a 'd' or 'D' character 
double StrToD( const char* cStart, char** cEnd)
{
  double ret = strtod( cStart, cEnd);
  if( cEnd != NULL && (**cEnd == 'd' || **cEnd == 'D'))
    {
      int dPos = *cEnd - cStart;      

      // copy the string here. This is very slow.
      // but the glibc implementation is hidden
      // I have not investigated further, but I assume this is because processor specific
      // optimizations are used. So it might be ok to copy the string here as in the regular
      // case the optimzed strtod function will make up for the loss.
      std::string cStr( cStart);

      // replace d by e and D by E
      cStr[dPos] = (**cEnd == 'd')? 'e':'E';

      char* cEndD;
      const char* cStrc_str = cStr.c_str();
      
      double retD = strtod( cStrc_str, &cEndD);      
      
      // set end as if orignal string had the d/D replaced
      *cEnd = const_cast<char*>(cStart) + (cEndD - cStrc_str);      
      // return replaced result
      return retD;
    }
  return ret;
}
double Str2D( const char* cStart)
{
  char* cEnd;
  double ret = strtod( cStart, &cEnd);
  if( cEnd == cStart)
    {
      Warning("Type conversion error: "
	      "Unable to convert given STRING: '"+std::string(cStart)+"' to DOUBLE.");
    }
  return ret;
}
long int Str2L( const char* cStart, int base)
{
  char* cEnd;
  long int ret = strtol( cStart, &cEnd, base);
  if( cEnd == cStart)
    {
      Warning("Type conversion error: "
	      "Unable to convert given STRING: '"+std::string(cStart)+"' to LONG.");
    }
  return ret;
}
unsigned long int Str2UL( const char* cStart, int base)
{
  char* cEnd;
  unsigned long int ret = strtoul( cStart, &cEnd, base);
  if( cEnd == cStart)
    {
      Warning("Type conversion error: "
	      "Unable to convert given STRING: '"+std::string(cStart)+"' to ULONG.");
    }
  return ret;
}

double Str2D( const std::string& s)
{
  const char* cStart = s.c_str();
  return Str2D( cStart);
}
long int Str2L( const std::string& s, int base)
{
  const char* cStart = s.c_str();
  return Str2L( cStart, base);
}
unsigned long int Str2UL( const std::string& s, int base)
{
  const char* cStart = s.c_str();
  return Str2UL( cStart, base);
}
// Tries to find file "fn" along GDLPATH.
// If found, sets fn to the full pathname.
// and returns true, else false
// 
// this line is no more true : "If fn starts with '/' or ".." or "./", just checks if it is readable."
// new since AC 11-Sept-2014: we return the absolute path, this is needed
// for outputs in various procedures:
// GDL> HELP, /source  ou HELP, /traceback
// GDL> print, ROUTINE_INFO('dist',/function,/source)

bool CompleteFileName(std::string& fn)
{
  namespace fs = std::filesystem;
  fn = gdlpath::Expand(fn);

  const auto found = [&fn](const std::string& name) {
    if (access(name.c_str(), R_OK) != 0 || gdlpath::IsDirectory(name)) return false;
    std::error_code error;
    const fs::path absolute = fs::canonical(gdlpath::ToPath(name), error);
    fn = error ? name : gdlpath::ToString(absolute);
    return true;
  };

  // try actual directory (or given path)
  if (found(fn)) return true;
  const fs::path path = gdlpath::ToPath(fn);
  if (path.is_absolute() || (!path.empty() && (*path.begin() == "." || *path.begin() == ".."))) return false;

  if (CurrentPathList.empty()) return found("./pro/" + fn); // default path if no path is given
  return std::any_of(CurrentPathList.begin(), CurrentPathList.end(),
                     [&](const std::string& directory) { return found(gdlpath::Join(gdlpath::ExpandHome(directory), fn)); });
}
