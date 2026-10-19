// Reference-counted string (LS3DF.dll, game 1.2). Names from LS3D's mangled names (C_string, C_string::C_str_base);
// the file name is a guess. The small methods are inline (LS3DF's ~ITexture inlines ~C_string); VC6 emits their
// not-inlined copies in the object that uses them first (LS3D/LS3DF: inside IGraph's code). operator=, operator+
// and operator[] are called, not inlined, from other files, so they are defined in IGraph.cpp, where their code is.

#ifndef __C_STRING_H
#define __C_STRING_H

#include <string.h>

#ifndef GHIDRA_TYPES

class C_string{
   class C_str_base{
   public:
      int ref;
      int size;                  //length without the terminating 0
      char str[1];

      static void *operator new(size_t, int len){ return ::operator new(sizeof(int) * 2 + len + 1); }
      static void operator delete(void *p, size_t){ ::operator delete(p); }
//----------------------------
// LS3DF 0x1006fe20
      C_str_base(const void *src, int len){
         ref = 1;
         size = len;
         memcpy(str, src, len);
         str[len] = 0;
      }
//----------------------------
// LS3DF 0x1006fe60
      C_str_base(const char *s1, const char *s2, int len1, int len2){
         ref = 1;
         size = len1 + len2;
         memcpy(str, s1, len1);
         memcpy(str + len1, s2, len2);
         str[size] = 0;
      }
//----------------------------
// LS3DF 0x1006fec0
      void Release(){
         if(!--ref)
            delete this;
      }
   } *base;

public:
   C_string(): base(NULL){}
   C_string(const char *s){
      base = NULL;
      if(s){
         int len = strlen(s);
         base = new(len) C_str_base(s, len);
      }
   }
   C_string(const C_string &s): base(s.base){
      if(base)
         ++base->ref;
   }
//----------------------------
// LS3DF 0x1006fee0
   ~C_string(){
      if(base)
         base->Release();
   }
   C_string &operator =(const C_string &s){
      if(s.base)
         ++s.base->ref;
      if(base)
         base->Release();
      base = s.base;
      return *this;
   }
                              //empty string: the address of the NULL base pointer (a zero dword)
   operator const char*() const{ return base ? base->str : (const char*)&base; }
                              //not inline: LS3DF's ITexture::Close calls it; defined in IGraph.cpp
   C_string &operator =(const char *s);
   C_string operator +(const char *s) const;
   char &operator [](int i);
};

#endif   //!GHIDRA_TYPES

#endif
