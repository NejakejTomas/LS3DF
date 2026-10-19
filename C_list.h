// Dynamic array template (LS3DF.dll, game 1.2). Name and methods from LS3D's mangled names (C_list<T>::push_back,
// reserve, fast_pop, exist, size, operator[], clear, operator=); member names and the file name are guesses.
// Layout from the code: data, allocated size, count, grow step (default 2).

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
   C_list(): data(NULL), reserved(0), count(0), grow(2){}
   C_list(int grow_size): data(NULL), reserved(0), count(0), grow(grow_size){}
   ~C_list(){
      delete[] data;
      data = NULL;
      count = 0;
      reserved = 0;
   }
   void clear(){
      delete[] data;
      data = NULL;
      count = 0;
      reserved = 0;
   }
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
                              //remove t, the last element takes its place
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
   bool exist(const T &t) const{
      T *p = data;
      for(int i = count; i--; p++){
         if(*p == t)
            return true;
      }
      return false;
   }
   const int &size() const{ return count; }
   T &operator [](int i) const{ return data[i]; }
                              //first element and one behind the last (names are guesses)
   T *begin() const{ return data; }
   T *end() const{ return data + count; }
   C_list &operator =(const C_list &l){
      clear();
      reserve(l.count);
      count = l.count;
      for(int i = count; i--; )
         data[i] = l.data[i];
      return *this;
   }
};

#endif   //!GHIDRA_TYPES

#endif
