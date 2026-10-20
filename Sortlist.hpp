// Sort list template (LS3DF.dll, game 1.2). Name and file name from Insanity3D (Include/Sortlist.hpp).
// LS3DF differs from Insanity3D: no default reserve (def_res); ReAllocate uses the given size. Only the members
// checked in LS3DF are here.

#ifndef __C_SORTLIST_HPP
#define __C_SORTLIST_HPP

#include <string.h>

                              //a data item with its sort value (Insanity3D names)
struct S_sort_entry{
   int sort_value;
   void *data;
};

#ifndef GHIDRA_TYPES

template<class T>
class C_sort_list{
   S_sort_entry *base;
   unsigned int res_num;      //+0x04, allocated entries
   unsigned int count;        //+0x08

                              //resize the storage to new_res entries; false = out of memory
// LS3DF 0x10041770
   bool ReAllocate(unsigned int new_res){
      S_sort_entry *new_base = new S_sort_entry[new_res];
      if(!new_base)
         return false;
      memcpy(new_base, base, count * sizeof(S_sort_entry));
      res_num = new_res;
      delete[] base;
      base = new_base;
      return true;
   }
};

#endif   //!GHIDRA_TYPES

#endif
