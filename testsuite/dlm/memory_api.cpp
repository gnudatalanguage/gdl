#include "includefirst.hpp"
#include "basegdl.hpp"
#include "gdl_export.h"

extern "C" {
char* IDL_GetScratch(EXPORT_VPTR*, EXPORT_MEMINT, EXPORT_MEMINT);
void IDL_Deltmp(EXPORT_VPTR);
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
