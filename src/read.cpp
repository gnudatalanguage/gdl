/***************************************************************************
                          read.cpp  -  GDL READ(F/S) functions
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

#include <memory>
#include <string>
#include <iostream>

#include "envt.hpp"
#include "getfmtast.hpp"
#include "basic_pro.hpp"
#include "objects.hpp"
#include "FMTIn.hpp"
#include "dinterpreter.hpp"
#include "gdlfpexceptions.hpp"

//#include "format.g"

#if defined(_WIN32) && !defined(__CYGWIN__)
#include <io.h>
#define isatty _isatty
#endif

namespace lib {
  
  using namespace std;

  void readf_pro(EnvT* e) {
    SizeT nParam = e->NParam();
    if (nParam < 1)
      e->Throw("Incorrect number of arguments.");

    DLong lun;
    e->AssureLongScalarPar(0, lun);

    istream* is;

    bool stdLun = check_lun(e, lun);
    if (stdLun) {
      if (lun != 0)
        e->Throw("Cannot read from stdout and stderr."
          " Unit: " + i2s(lun));
      is = &cin;
    } else {
      if (fileUnits[ lun - 1].F77())
        e->Throw("Formatted IO not allowed with F77_UNFORMATTED "
          "files. Unit: " + i2s(lun));

      if (fileUnits[ lun - 1].SockNum() != -1)
        is = &fileUnits[ lun - 1].SocketInput();
      else if (fileUnits[ lun - 1].Compress())
        is = &fileUnits[ lun - 1].IgzStream();
      else
        is = &fileUnits[ lun - 1].IStream();
    }

    read_is(is, e, 1);
    }

  void read_pro( EnvT* e)
  {
    read_is( &cin, e, 0);
  }
  
  // The format of the FORMAT keyword, without "$": it is not used for input.
  static RefFMTNode InputFormat(EnvT* e) {
	DString format;
	e->AssureScalarKW<DStringGDL>(0, format);
	const auto dollar = format.find('$');
	if (dollar != std::string::npos) format.erase(dollar, 1);
	return GetFMTAST(format);
  }

  // The variable that gets the input. If it is undefined, it is a FLOAT.
  static BaseGDL* InputVariable(EnvT* e, SizeT i) {
	BaseGDL*& par = e->GetPar(i);
	if (par == nullptr) {
	  if (e->LocalPar(i))
		throw GDLException(e->CallingNode(), "Internal error: Input: UNDEF is local.");
	  par = new DFloatGDL(0.0);
	  return par;
	}
	if (!e->GlobalPar(i))
	  throw GDLException(e->CallingNode(),
		"Expression must be named variable in this context: " + e->GetParString(i));

	// a number is not a valid pointer or object
	const DType type = par->Type();
	if (type == GDL_PTR || type == GDL_OBJ)
	  throw GDLException(e->CallingNode(),
		par->TypeStr() + " expression not allowed in this context: " + e->GetParString(i));
	if (type == GDL_STRUCT && static_cast<DStructGDL*>(par)->Desc()->ContainsPtrObject())
	  throw GDLException(e->CallingNode(),
		"Structure with pointers or objects not allowed in this context: " + e->GetParString(i));
	return par;
  }

void read_is(istream* is, EnvT* e, int parOffset) {
	// PROMPT keyword
	BaseGDL* prompt = e->GetKW(4);
	if (prompt != nullptr && !prompt->Scalar())
	  throw GDLException(e->CallingNode(),
	  "PROMPT keyword expression must be a scalar in this context.");

	// FORMAT keyword
	if (e->GetKW(0) != nullptr) {
	  FMTIn Formatter(InputFormat(e), is, e, parOffset, prompt);
	  return;
	}

	// default-format input
	bool noPrompt = true;
	bool lineEnded = true;
	MissingStringIsError(*is);

	ostringstream oss;
	auto showPrompt = [](const std::string& text) {
	  actualPrompt = text;
#if defined(HAVE_LIBREADLINE)
	  cout << flush;
#else
	  cout << text << flush;
#endif
	};

	const SizeT nParam = e->NParam();
	for (SizeT i = parOffset; i < nParam; i++) {
	  BaseGDL* par = e->GetPar(i);
	  // without PROMPT, READ shows an expression as the prompt
	  if (par != nullptr && !e->GlobalPar(i) && prompt == nullptr) {
		if (is == &cin) {
		  par->ToStream(oss);
		  showPrompt(oss.str());
		  noPrompt = false;
		}
		continue;
	  }
	  par = InputVariable(e, i);

	  if (is == &cin && noPrompt) {
		if (prompt != nullptr) {
		  prompt->ToStream(oss);
		  showPrompt(oss.str());
		} else {
		  showPrompt(": ");
		}
	  }

#if defined(HAVE_LIBREADLINE)
	  if (is == &cin && isatty(0)) {
		string line;
		string strTrimLine;

		do {
		  lineEdit = true;
		  //report last math exceptions
		  GDLCheckFPExceptionsAtLineLevel();
		  // both functions allocate the line with malloc()
		  const std::unique_ptr<char, decltype(&free)> cline(SysVar::Edit_Input() != 0 ?
			readline(actualPrompt.c_str()) :
			e->Interpreter()->NoReadline(actualPrompt.c_str()), &free);
		  lineEdit = false;

		  if (!cline) {
			cout << '\n';
			e->Throw("Error encountered reading from: Unit: 0, <stdin> (redirected).");
		  }
		  line = cline.get();

		  strTrimLine = line;
		  StrTrim(strTrimLine);
		} while (strTrimLine.empty() && par->Type() != GDL_STRING);

		istringstream iss(line + "\n");
		par->FromStream(iss);

		if (sigControlC) return;
		continue;
	  }
#endif

	  try {
		par->FromStream(*is);
	  } catch (const GDLConversionException&) { // the next READF starts on the next line
		if (!InputRecordEnded(*is)) DiscardRecord(*is);
		throw;
	  }
	  lineEnded = InputRecordEnded(*is);
	}
	// read until end of line
	if (!lineEnded) DiscardRecord(*is);
}

  void reads(EnvT* e) {
	const SizeT nParam = e->NParam();
	if (nParam < 1) throw GDLException(e->CallingNode(), "READS: Incorrect number of arguments.");

	BaseGDL* p = e->GetPar(0);
	if (p == nullptr) throw GDLException(e->CallingNode(), "Parameter undefined: " + e->GetParString(0));

	if (nParam == 1) return;

	stringstream is;
	{
	  //not optimal if already string, but simplifies code
	  const std::unique_ptr<DStringGDL> lines(static_cast<DStringGDL*> (p->Convert2(GDL_STRING, BaseGDL::COPY)));
	  const SizeT nLines = lines->N_Elements();
	  for (SizeT i = 0; i < nLines; i++) is << (*lines)[i] << '\n';
	}

	// FORMAT keyword
	if (e->GetKW(0) != nullptr) {
	  FMTIn Formatter(InputFormat(e), &is, e, 1, nullptr);
	  return;
	}

	// default-format input
	MissingStringIsError(is);
	for (SizeT i = 1; i < nParam; i++) {
	  BaseGDL* par = InputVariable(e, i);
	  try {
		par->FromStream(is);
	  } catch (const GDLConversionException&) {
		throw;
	  } catch (const GDLIOException&) {
		throw GDLIOException("End of input data encountered: " + e->GetParString(0));
	  }
	}
  }

} // namespace
