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
void IDL_VarCopy(EXPORT_VPTR, EXPORT_VPTR);
EXPORT_StructDefPtr IDL_MakeStruct(char*, EXPORT_STRUCT_TAG_DEF*);
char* IDL_MakeTempStructVector(EXPORT_StructDefPtr, EXPORT_MEMINT, EXPORT_VPTR*, int);
EXPORT_MEMINT IDL_StructTagInfoByName(EXPORT_StructDefPtr, char*, int, EXPORT_VPTR*);
EXPORT_MEMINT IDL_StructTagInfoByIndex(EXPORT_StructDefPtr, int, int, EXPORT_VPTR*);
char* IDL_StructTagNameByIndex(EXPORT_StructDefPtr, int, int, char**);
EXPORT_VPTR IDL_ImportArray(int, EXPORT_MEMINT*, int, UCHAR*, EXPORT_ARRAY_FREE_CB, EXPORT_StructDefPtr);
EXPORT_VPTR IDL_GettmpLong(EXPORT_LONG);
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

extern "C" EXPORT_VPTR check_dlm_tag_error(int, EXPORT_VPTR[], char*) {
  EXPORT_MEMINT count = 1;
  IDL_ImportArray(1, &count, GDL_TYP_BYTE, new UCHAR[count], release_array, nullptr);
  IDL_StructTagNameByIndex(make_definition(), -1, EXPORT_MSG_LONGJMP, nullptr);
  return IDL_GettmpLong(0);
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
