// Reference-counted string (LS3DF.dll, game 1.2). Names from LS3D's mangled names (C_string, C_string::C_str_base);
// the file name is a guess. The small methods are inline (LS3DF's ~ITexture inlines ~C_string); VC6 emits their
// not-inlined copies in the object that uses them first (LS3D/LS3DF: inside IGraph's code). operator= (const char*)
// and operator[] are inlined in IGraph::CreateITexture and called elsewhere. operator+ is never inlined; it is
// defined before operator[] (LS3DF's copy order).

#ifndef __C_STRING_H
#define __C_STRING_H

#include <string.h>

#ifndef GHIDRA_TYPES

class C_string{
                              //packed as Insanity3D's C_str::C_rep: sizeof 9
#pragma pack(push,1)
   class C_str_base{
   public:
      int ref;
      int size;                  //length without the terminating 0
      char str[1];

      static void *operator new(size_t, size_t len){ return new char[sizeof(int) * 2 + len + 1]; }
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
      int Size() const{ return size; }
      char *GetData(){ return str; }
      int GetRef() const{ return ref; }
//----------------------------
// LS3DF 0x1006fec0
      void Release(){
         if(!--ref)
            delete this;
      }
//----------------------------
                              //out-of-line copy: called by the unwind funclets of IGraph::CreateITexture
// LS3DF 0x1006fed0
      static void operator delete(void *p, size_t){ ::operator delete(p); }
   } *base;
#pragma pack(pop)

public:
   C_string(): base(NULL){}
   C_string(const char *s){
      if(!s)
         base = NULL;
      else{
         size_t len = strlen(s);
         C_str_base *new_base = new(len) C_str_base(s, len);
         base = new_base;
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
//----------------------------
// LS3DF 0x1006ff00
   C_string &operator =(const char *s){
      C_str_base *new_base;
      if(!s)
         new_base = NULL;
      else{
         size_t len = strlen(s);
         new_base = new(len) C_str_base(s, len);
      }
      if(base)
         base->Release();
      base = new_base;
      return *this;
   }
                              //no copy in LS3DF (always inlined)
   C_string &operator +=(const char *s){
      if(!base)
         return operator =(s);
      size_t len = base->Size(), len1 = strlen(s);
      C_str_base *new_base = new(len + len1) C_str_base(base->str, s, len, len1);
      base->Release();
      base = new_base;
      return *this;
   }
                              //empty string: the address of the NULL base pointer (a zero dword)
   operator const char*() const{ return base ? base->GetData() : (const char*)&base; }
   unsigned int Size() const{ return base ? base->size : 0; }
                              //inline, but never inlined (too big); its copy is in IGraph's code
// LS3DF 0x1006ff80
   C_string operator +(const char *s) const{
      if(!base)
         return s;
      size_t l1 = Size(), l2 = strlen(s);
      C_string ret;
      C_str_base *new_base = new(l1 + l2) C_str_base(base->str, s, l1, l2);
      ret.base = new_base;
      return ret;
   }
//----------------------------
// LS3DF 0x10070100
   char &operator [](int i){
      if(base->GetRef() != 1){
         C_str_base *new_base = new(base->Size()) C_str_base(base->str, base->Size());
         base->Release();
         base = new_base;
      }
      return base->str[i];
   }
                              //'this' is not used (name ours)
   int UpperCase(int c) const{
      if(c >= 'a' && c <= 'z')
         return c - 'a' + 'A';
      return c;
   }
//----------------------------
// Compare with 'mask', case-insensitive, with the wildcards '*' (the rest) and '?' (one character); an empty string
// matches only an empty one (Insanity3D: C_str::Matchi).
   bool Match(const C_string &mask) const{
      int len = Size(), mask_len = mask.Size();
      if(!len || !mask_len)
         return (len == mask_len);
      for(const char *cp1 = *this, *cp2 = mask; ; ++cp1, ++cp2){
         switch(*cp2){
         case 0: return !(*cp1);
         case '*': return true;
         case '?':
            if(!*cp1)
               return false;
            break;
         default:
            if(UpperCase(*cp1) != UpperCase(*cp2))
               return false;
         }
      }
   }
                              //as Insanity3D's C_str; at the end of the class: LS3DF's order of the copies
   bool operator ==(const C_string &s) const{
      if(base == s.base)
         return true;
      if(Size() != s.Size())
         return false;
      return !memcmp((const char*)*this, (const char*)s, Size());
   }
};

#endif   //!GHIDRA_TYPES

#endif
