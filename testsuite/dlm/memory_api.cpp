#include "includefirst.hpp"
#include "basegdl.hpp"
#include "gdl_export.h"

#include <algorithm>
#include <cstddef>

extern "C" {
void* IDL_MemAlloc(EXPORT_MEMINT, const char*, int);
void* IDL_MemRealloc(void*, EXPORT_MEMINT, const char*, int);
void IDL_MemFree(void*, const char*, int);
char* IDL_GetScratch(EXPORT_VPTR*, EXPORT_MEMINT, EXPORT_MEMINT);
void IDL_Deltmp(EXPORT_VPTR);
EXPORT_VPTR IDL_Gettmp();
EXPORT_StructDefPtr IDL_MakeStruct(char*, EXPORT_STRUCT_TAG_DEF*);
char* IDL_MakeTempStructVector(EXPORT_StructDefPtr, EXPORT_MEMINT, EXPORT_VPTR*, int);
EXPORT_MEMINT IDL_StructTagInfoByName(EXPORT_StructDefPtr, char*, int, EXPORT_VPTR*);
EXPORT_MEMINT IDL_StructTagInfoByIndex(EXPORT_StructDefPtr, int, int, EXPORT_VPTR*);
char* IDL_StructTagNameByIndex(EXPORT_StructDefPtr, int, int, char**);
EXPORT_VPTR IDL_ImportArray(int, EXPORT_MEMINT*, int, UCHAR*, EXPORT_ARRAY_FREE_CB, EXPORT_StructDefPtr);
EXPORT_VPTR IDL_GettmpLong(EXPORT_LONG);
EXPORT_VPTR IDL_CvtMEMINT(int, EXPORT_VPTR[]);
EXPORT_MSG_BLOCK IDL_MessageDefineBlock(char*, int, EXPORT_MSG_DEF*);
void IDL_MessageFromBlock(EXPORT_MSG_BLOCK, int, int, ...);
EXPORT_VPTR IDL_CvtString(int, EXPORT_VPTR[], char*);
char* IDL_MakeTempArray(int, int, EXPORT_MEMINT[], int, EXPORT_VPTR*);
void IDL_VarCopy(EXPORT_VPTR, EXPORT_VPTR);
int IDL_KWProcessByAddr(int, EXPORT_VPTR*, char*, GDL_KW_PAR*, EXPORT_VPTR*, int, int*);
}

namespace {
int cleaned = 0;

void release_array(UCHAR* data) {
  delete[] data;
  ++cleaned;
}

EXPORT_StructDefPtr make_definition() {
  static char tag_name[] = "VALUE";
  EXPORT_STRUCT_TAG_DEF tags[] = {
    {tag_name, nullptr, reinterpret_cast<void*>(GDL_TYP_LONG), 0},
    {}
  };
  return IDL_MakeStruct(nullptr, tags);
}
}

extern "C" EXPORT_VPTR check_dlm_memory(int argc, EXPORT_VPTR[], char*) {
  if (argc != 0) return IDL_GettmpLong(0);

  EXPORT_VPTR scratch = nullptr;
  IDL_GetScratch(&scratch, 10, 1);
  IDL_Deltmp(scratch);
  IDL_Deltmp(scratch);

  auto definition = make_definition();
  EXPORT_VPTR first = nullptr;
  EXPORT_VPTR second = nullptr;
  IDL_MakeTempStructVector(definition, 1, &first, 1);
  IDL_MakeTempStructVector(definition, 1, &second, 1);
  IDL_Deltmp(first);
  EXPORT_VPTR tag = nullptr;
  IDL_StructTagInfoByIndex(second->value.s.sdef, 0, EXPORT_MSG_INFO, &tag);
  if (!tag || tag->type != GDL_TYP_LONG) return IDL_GettmpLong(0);

  char missing[] = "MISSING";
  IDL_StructTagInfoByName(definition, missing, EXPORT_MSG_INFO, nullptr);
  IDL_StructTagInfoByIndex(definition, -1, EXPORT_MSG_INFO, nullptr);
  if (IDL_StructTagNameByIndex(definition, 1, EXPORT_MSG_INFO, nullptr))
    return IDL_GettmpLong(0);

  EXPORT_MEMINT count = 81;
  auto data = new UCHAR[count];
  for (EXPORT_MEMINT i = 0; i < count; ++i) data[i] = static_cast<UCHAR>(i);
  return IDL_ImportArray(1, &count, GDL_TYP_BYTE, data, release_array, nullptr);
}

extern "C" int IDL_KWProcessByAddr(int, EXPORT_VPTR*, char*, GDL_KW_PAR*, EXPORT_VPTR*, int, int*);

// Returns VALUE, or -1 if this keyword is absent or undefined
extern "C" EXPORT_VPTR check_dlm_undefined(int argc, EXPORT_VPTR argv[], char* argk) {
  static EXPORT_LONG value;
  static int specified;
  static GDL_KW_PAR keywords[] = {
    {"VALUE", GDL_TYP_LONG, 1, GDL_KW_ZERO, &specified, reinterpret_cast<char*>(&value)},
    {}
  };
  int cleanup = 0;
  IDL_KWProcessByAddr(argc, argv, argk, keywords, nullptr, 1, &cleanup);
  return IDL_GettmpLong(specified ? value : value - 1);
}

extern "C" EXPORT_VPTR check_dlm_tag_error(int, EXPORT_VPTR[], char*) {
  EXPORT_MEMINT count = 1;
  IDL_ImportArray(1, &count, GDL_TYP_BYTE, new UCHAR[count], release_array, nullptr);
  IDL_StructTagNameByIndex(make_definition(), -1, EXPORT_MSG_LONGJMP, nullptr);
  return IDL_GettmpLong(0);
}

// A DLM routine calling another one passes the IDL keyword list itself:
// one string per argument, empty for a plain argument, keywords in alphabetical order.
extern "C" EXPORT_VPTR check_dlm_keywords(int, EXPORT_VPTR[], char*) {
  static EXPORT_LONG first, second;
  static EXPORT_VPTR output;
  static EXPORT_LONG values[4];
  static GDL_KW_ARR_DESC_R descriptor = {reinterpret_cast<char*>(values), 1, 4, 0};
  static GDL_KW_PAR keywords[] = {
    {"DIMS", GDL_TYP_LONG, 1, GDL_KW_ARRAY, nullptr, reinterpret_cast<char*>(&descriptor)},
    {"FIRST", GDL_TYP_LONG, 1, GDL_KW_ZERO, nullptr, reinterpret_cast<char*>(&first)},
    {"OUTPUT", GDL_TYP_UNDEF, 1, GDL_KW_OUT | GDL_KW_ZERO, nullptr, reinterpret_cast<char*>(&output)},
    {"SECOND", GDL_TYP_LONG, 1, GDL_KW_ZERO, nullptr, reinterpret_cast<char*>(&second)},
    {}
  };
  EXPORT_VARIABLE result = {};
  EXPORT_VPTR args[] = {IDL_GettmpLong(1), IDL_GettmpLong(30), IDL_GettmpLong(2), &result, IDL_GettmpLong(20)};
  EXPORT_VPTR plain[5] = {};
  char list[] = "\0FIRST\0\0OUTPUT\0SECOND";
  int cleanup = 0;
  if (IDL_KWProcessByAddr(5, args, list, keywords, plain, 1, &cleanup) != 2) return IDL_GettmpLong(1);
  if (plain[0] != args[0] || plain[1] != args[2]) return IDL_GettmpLong(2);
  if (first != 30 || second != 20 || output != &result) return IDL_GettmpLong(3);

  // same call without any keyword
  char none[] = "\0";
  if (IDL_KWProcessByAddr(2, args, none, keywords, plain, 1, &cleanup) != 2) return IDL_GettmpLong(4);
  if (first != 0 || second != 0 || output != nullptr) return IDL_GettmpLong(5);

  // an array keyword accepts a scalar
  char scalar[] = "\0DIMS";
  if (IDL_KWProcessByAddr(2, args, scalar, keywords, plain, 1, &cleanup) != 1) return IDL_GettmpLong(10);
  if (values[0] != 30) return IDL_GettmpLong(11);

  // a variable receiving a temporary value is not temporary
  IDL_VarCopy(IDL_GettmpLong(7), &result);
  if ((result.flags & GDL_V_TEMP) || result.value.l != 7) return IDL_GettmpLong(6);

  // strings end at the first null
  EXPORT_MEMINT count = 6;
  static UCHAR text[] = {'V', 'A', 'R', 'Y', 0, '|'};
  EXPORT_VPTR bytes = IDL_ImportArray(1, &count, GDL_TYP_BYTE, text, nullptr, nullptr);
  if (IDL_CvtString(1, &bytes, nullptr)->value.str.slen != 4) return IDL_GettmpLong(7);
  EXPORT_MEMINT dims[] = {3, 2};
  bytes = IDL_ImportArray(2, dims, GDL_TYP_BYTE, text, nullptr, nullptr);
  auto strings = reinterpret_cast<EXPORT_STRING*>(IDL_CvtString(1, &bytes, nullptr)->value.arr->data);
  if (strings[0].slen != 3 || strings[1].slen != 1) return IDL_GettmpLong(8);

  // MEMINT has the size of a pointer
  static EXPORT_LONG sizes[] = {2, 3};
  count = 2;
  bytes = IDL_ImportArray(1, &count, GDL_TYP_LONG, reinterpret_cast<UCHAR*>(sizes), nullptr, nullptr);
  auto memints = reinterpret_cast<EXPORT_MEMINT*>(IDL_CvtMEMINT(1, &bytes)->value.arr->data);
  if (memints[0] != 2 || memints[1] != 3) return IDL_GettmpLong(12);
  static EXPORT_LONG64 sizes64[] = {2, 3};
  bytes = IDL_ImportArray(1, &count, GDL_TYP_LONG64, reinterpret_cast<UCHAR*>(sizes64), nullptr, nullptr);
  IDL_CvtMEMINT(1, &bytes);
  if (bytes->type != GDL_TYP_LONG64) return IDL_GettmpLong(13); // the argument itself is unchanged

  // messages come from the block, with or without arguments
  static char block[] = "BLOCK", name0[] = "M0", text0[] = "%NNo argument.", name1[] = "M1", text1[] = "%NValue %d %s.";
  static EXPORT_MSG_DEF messages[] = {{name0, text0}, {name1, text1}};
  EXPORT_MSG_BLOCK defined = IDL_MessageDefineBlock(block, 2, messages);
  IDL_MessageFromBlock(defined, 0, EXPORT_MSG_INFO);
  IDL_MessageFromBlock(defined, -1, EXPORT_MSG_INFO, 5, "given");

  // trailing dimensions of 1 are removed
  EXPORT_MEMINT trailing[] = {1, 6, 1, 1};
  IDL_MakeTempArray(GDL_TYP_BYTE, 4, trailing, GDL_ARR_INI_ZERO, &bytes);
  if (bytes->value.arr->n_dim != 2 || bytes->value.arr->n_elts != 6) return IDL_GettmpLong(9);
  return IDL_GettmpLong(0);
}

// Is the argument a named variable?
extern "C" EXPORT_VPTR check_dlm_named(int, EXPORT_VPTR args[], char*) {
  return IDL_GettmpLong(!(args[0]->flags & (GDL_V_TEMP | GDL_V_CONST)));
}

extern "C" EXPORT_LONG check_external_noargs(int argc, void*[]) {
  return argc == 0 && cleaned == 2;
}

extern "C" EXPORT_VPTR check_dlm_varcopy(int argc, EXPORT_VPTR args[], char*) {
  if (argc != 6) return IDL_GettmpLong(0);

  // Check independence before the interpreter copies the results back.
  auto tmp = IDL_Gettmp();
  IDL_VarCopy(args[3], tmp);
  tmp->value.str.s[0] = 'X';
  if (args[3]->value.str.s[0] != 't') return IDL_GettmpLong(0);

  // Move an imported temporary into a named variable and copy it to a temporary.
  const int before = cleaned;
  EXPORT_MEMINT count = 2;
  auto data = new UCHAR[count]{7, 8};
  auto imported = IDL_ImportArray(1, &count, GDL_TYP_BYTE, data, release_array, nullptr);
  IDL_VarCopy(imported, args[5]);
  if (cleaned != before || (args[5]->flags & GDL_V_TEMP) || args[5]->value.arr->data != data)
    return IDL_GettmpLong(0);
  IDL_VarCopy(args[5], tmp);
  if (!(tmp->flags & GDL_V_TEMP) || tmp->value.arr->free_cb == release_array || tmp->value.arr->data == data)
    return IDL_GettmpLong(0);

  // The copied structure must survive replacement of its source on writeback.
  if (args[4]->flags & GDL_V_TEMP) return IDL_GettmpLong(0);
  IDL_VarCopy(args[4], args[5]);
  if (cleaned != before + 1 || tmp->value.arr->data[1] != 8) return IDL_GettmpLong(0);
  IDL_Deltmp(tmp);
  if (!(args[5]->flags & GDL_V_STRUCT) || args[5]->value.s.sdef != args[4]->value.s.sdef)
    return IDL_GettmpLong(0);
  // The nested string array is the first field of both structures.
  reinterpret_cast<EXPORT_STRING*>(args[5]->value.s.arr->data)[1].s[0] = 'X';
  if (reinterpret_cast<EXPORT_STRING*>(args[4]->value.s.arr->data)[1].s[0] != 't')
    return IDL_GettmpLong(0);

  // Replace an array, a scalar, a string and a structure.
  IDL_VarCopy(args[0], args[0]);
  for (int i = 1; i <= 4; ++i) IDL_VarCopy(args[0], args[i]);
  reinterpret_cast<EXPORT_INT*>(args[1]->value.arr->data)[0] = 99;
  return IDL_GettmpLong(cleaned == before + 1);
}

extern "C" EXPORT_VPTR check_mem_realloc(int, EXPORT_VPTR*, char*) {
  constexpr std::size_t count = 97;
  for (int i = 0; i < 64; ++i) {
    auto* ptr = static_cast<UCHAR*>(IDL_MemAlloc(count, nullptr, 0));
    if (!ptr) return IDL_GettmpLong(0);
    for (std::size_t j = 0; j < count; ++j) ptr[j] = static_cast<UCHAR>(j + i);

    for (const auto size : {count * 8, count / 2}) {
      ptr = static_cast<UCHAR*>(IDL_MemRealloc(ptr, size, nullptr, 0));
      if (!ptr) return IDL_GettmpLong(0);
      for (std::size_t j = 0; j < std::min(size, count); ++j)
        if (ptr[j] != static_cast<UCHAR>(j + i)) return IDL_GettmpLong(0);
    }
    // The DLM cleanup owns the other half of the resized allocations.
    if (i % 2 == 0) IDL_MemFree(ptr, nullptr, 0);
  }
  void* ptr = IDL_MemRealloc(nullptr, count, nullptr, 0);
  return IDL_GettmpLong(ptr && IDL_MemRealloc(ptr, 0, nullptr, 0) == nullptr);
}
