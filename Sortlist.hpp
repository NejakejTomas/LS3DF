// Sort list template (LS3DF.dll, game 1.2). Name and file name from Insanity3D (Include/Sortlist.hpp).
// LS3DF differs from Insanity3D: no default reserve (def_res); ReAllocate uses the given size; no constructor
// and destructor (the owner calls Init and Free); Reserve allocates the storage. Only the members checked in
// LS3DF are here.

#ifndef __C_SORTLIST_HPP
#define __C_SORTLIST_HPP

#include <string.h>
#include "I3D\RADIX_S.h"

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
public:
   void Init(){
      base = NULL;
      res_num = 0;
      count = 0;
   }
   void Free(){
      delete[] base;
      base = NULL;
      res_num = 0;
      count = 0;
   }

//----------------------------
// Make room for at least num entries; the entries are lost when the storage is made again.
   void Reserve(unsigned int num){
      if(num > res_num){
         if(base)
            delete[] base;
         base = new S_sort_entry[num];
         if(base)
            res_num = num;
      }
   }

//----------------------------
// Add an item with its sort value; false = out of memory.
   bool Add(const T &t, int sort_val){
      if(count == res_num){
         if(!ReAllocate(res_num * 2))
            return false;
      }
      base[count].sort_value = sort_val;
      base[count++].data = (void*)t;
      return true;
   }
   void Clear(){ count = 0; }
   unsigned int Count() const{ return count; }
   void Sort(){ RadixSort32((sort_entry_32*)base, count); }
   T &operator [](unsigned int i){ return (T&)base[i].data; }
};

#endif   //!GHIDRA_TYPES

#endif
