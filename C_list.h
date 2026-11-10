// Dynamic array template (LS3DF.dll, game 1.2). Name and methods from LS3D's mangled names (C_list<T>::push_back,
// reserve, fast_pop, exist, size, operator[], clear, operator=); member names and the file name are guesses.
// Layout from the code: data, allocated size, count, grow step (default 128 / sizeof(T), at least 1).

#ifndef __C_LIST_H
#define __C_LIST_H

#include <stddef.h>

#ifndef GHIDRA_TYPES

template<class T>
class C_list{
   T *data;
   int reserved;
   int count;
   int grow;
public:
                              //default grow step: 128 bytes of elements (LS3DF: 32 for pointers, 64 for shorts, 2
                              // for 44-byte elements); at least 1 (LS3DF has no list with larger elements, the
                              // guard is ours)
// LS3DF 0x1007b040
   C_list(): data(NULL), reserved(0), count(0), grow(sizeof(T) > 128 ? 1 : 128 / sizeof(T)){}
   C_list(int grow_size): data(NULL), reserved(0), count(0), grow(grow_size){}
                              //clear() is one more inline level: LightMap::m_CreateLM's early returns then call
                              // the vector deleting destructor as LS3DF (no other function changes)
// LS3DF 0x1005fc90
   ~C_list(){ clear(); }
// LS3DF 0x10034350
   void clear(){
      delete[] data;
      data = NULL;
      count = 0;
      reserved = 0;
   }
// LS3DF 0x1004e6e0 0x1001a170 0x1005bb20 0x1000af20 0x10061790 0x1001a100
   void reserve(int n){
      if(n < count)
         n = count;
      if(reserved < n){
         reserved = n;
         T *new_data = new T[n];
         for(int i = 0; i < count; i++)
            new_data[i] = data[i];
         delete[] data;
         data = new_data;
      }
   }
// LS3DF 0x1004e7a0 0x1004e880 0x1002ad50 0x10041700 0x1005fcd0
   void push_back(const T &t){
      if(count >= reserved){
         reserved += grow;
         T *new_data = new T[reserved];
         for(int i = 0; i < count; i++)
            new_data[i] = data[i];
         delete[] data;
         data = new_data;
      }
      data[count++] = t;
   }
                              //add an element at the end and return it (it is not cleared)
// LS3DF 0x10060190
   T *push_back(){
      if(count >= reserved){
         reserved += grow;
         T *new_data = new T[reserved];
         for(int i = 0; i < count; i++)
            new_data[i] = data[i];
         delete[] data;
         data = new_data;
      }
      return &data[count++];
   }
                              //remove t, the last element takes its place
// LS3DF 0x10005d20
   bool fast_pop(const T &t){
      if(count <= 0)
         return false;
      if(count == 1){
         if(data[0] != t)
            return false;
         count = 0;
         return true;
      }
      T *p = data;
      for(int i = count - 1; i--; p++){
         if(*p == t){
            *p = data[--count];
            return true;
         }
      }
      if(*p != t)
         return false;
      --count;
      return true;
   }
                              //remove element i, the last element takes its place (name not known)
   void fast_remove(int i){
      if(--count)
         data[i] = data[count];
   }
                              //remove the last element (name not known)
   void pop_back(){
      if(count)
         --count;
   }
                              //remove element i, the following ones move down (name not known)
   void remove(int i){
      if(i == count - 1){
         if(count)
            --count;
      }else{
         for(int j = 0; j < count - i - 1; j++)
            data[i + j] = data[i + j + 1];
         if(count)
            --count;
      }
   }
                              //insert t before element i (name not known; shift loop as Insanity3D's
                              // C_vector_any::_Insert)
   void insert(int i, const T &t){
      if(i == count){
         push_back(t);
         return;
      }
      push_back();
      for(int j = count - i - 1; j--; )
         data[i + 1 + j] = data[i + j];
      data[i] = t;
   }
                              //set the number of elements; call reserve first (name is a guess)
   void set_count(int n){ count = n; }
                              //set the grow step (name is a guess)
   void set_grow(int n){ grow = n; }
                              //no code; invented (not in the original): it makes VC6 walk the lists of
                              // CreateAllManagedTextures with a pointer to 'reserved' as LS3DF does (todo)
   void touch_reserved(){ reserved = reserved; }
                              //remove all elements, keep the memory (name not known)
   void reset(){ count = 0; }
                              //add t if it is not in the list yet (name is ours; I3D_driver::Render calls the
                              // push_back of its inlined body as LS3DF does only with this nested form)
   void add_unique(const T &t){
      if(!exist(t))
         push_back(t);
   }
// LS3DF 0x100508d0
   bool exist(const T &t) const{
      T *p = data;
      for(int i = count; i--; p++){
         if(*p == t)
            return true;
      }
      return false;
   }
   const int &size() const{ return count; }
// LS3DF 0x1002add0
   T &operator [](int i) const{ return data[i]; }
                              //first element and one behind the last (names are guesses)
   T *begin() const{ return data; }
   T *end() const{ return data + count; }
// LS3DF 0x100600d0
   C_list &operator =(const C_list &l){
      clear();
      int num = l.count;
      reserve(num);
      count = num;
      while(num--)
         data[num] = l.data[num];
      return *this;
   }
};

#endif   //!GHIDRA_TYPES

#endif
