// Radix sort (LS3DF.dll, game 1.2). The file name follows LS3D's RADIX_S.obj.
// Names of the sort_?_b functions and GlobalStorage* are LS3D's; MakeCountIndicies and Swap are Insanity3D's
// (Base_lib\RadixSort.cpp, Include\Rules.h); the names of the counter tables are ours (VC6 orders uninitialized
// statics in .bss by a hash of their names: count0..count3 give LS3DF's order 1, 2, 0, 3).

#include <string.h>
#include "I3D\RADIX_S.h"

#pragma warning(disable:4731)

                              //counts of the 4 bytes of sort_value; each pass leaves its table zeroed
static unsigned int count0[256];   //LS3DF 0x101c4430
static unsigned int count1[256];   //LS3DF 0x101c3c30
static unsigned int count2[256];   //LS3DF 0x101c4030
static unsigned int count3[256];   //LS3DF 0x101c4830
                              //explicitly zero-initialized: VC6 puts them at the end of .bss, in this order
unsigned char *GlobalStorage = NULL;   //LS3DF 0x101c4c30, temporary buffer, kept between calls
unsigned int GlobalStorageSize = 0;    //LS3DF 0x101c4c34, size of GlobalStorage in bytes

//----------------------------

template<class T>
inline void Swap(T &l, T &r){ T tmp = r; r = l; l = tmp; }

//----------------------------
// Build indicies into tables by count.
// Also clear the counter table (256 values).
static void MakeCountIndicies(unsigned int *indx, unsigned int *count){

   __asm{
      mov eax, indx
      mov edx, count
      xor edi, edi
      xor esi, esi
      xor ebx, ebx
   l:
      mov [eax+ebx*4], edi
      add edi, [edx+ebx*4]
      mov [edx+ebx*4], esi
      inc bl
      jnz l
   }
}

//----------------------------
// Sort by byte 0.
void sort_0_b(sort_entry_32 *dst, sort_entry_32 *src, unsigned int *indx, unsigned int num){

   __asm{
      push ecx
      mov edi, dst
      mov esi, src
      mov edx, indx
      mov ebx, num
      push ebp
      xor eax, eax
   l:
      mov al, [esi]
      mov ebp, [edx+eax*4]
      inc dword ptr [edx+eax*4]
      mov ecx, [esi]
      mov [edi+ebp*8], ecx
      mov ecx, [esi+4]
      mov [edi+ebp*8+4], ecx
      add esi, 8
      dec ebx
      jnz l
      pop ebp
      pop ecx
   }
}

//----------------------------
// Sort by byte 1.
void sort_1_b(sort_entry_32 *dst, sort_entry_32 *src, unsigned int *indx, unsigned int num){

   __asm{
      push ecx
      mov edi, dst
      mov esi, src
      mov edx, indx
      mov ebx, num
      push ebp
      xor eax, eax
   l:
      mov al, [esi+1]
      mov ebp, [edx+eax*4]
      inc dword ptr [edx+eax*4]
      mov ecx, [esi]
      mov [edi+ebp*8], ecx
      mov ecx, [esi+4]
      mov [edi+ebp*8+4], ecx
      add esi, 8
      dec ebx
      jnz l
      pop ebp
      pop ecx
   }
}

//----------------------------
// Sort by byte 2.
void sort_2_b(sort_entry_32 *dst, sort_entry_32 *src, unsigned int *indx, unsigned int num){

   __asm{
      push ecx
      mov edi, dst
      mov esi, src
      mov edx, indx
      mov ebx, num
      push ebp
      xor eax, eax
   l:
      mov al, [esi+2]
      mov ebp, [edx+eax*4]
      inc dword ptr [edx+eax*4]
      mov ecx, [esi]
      mov [edi+ebp*8], ecx
      mov ecx, [esi+4]
      mov [edi+ebp*8+4], ecx
      add esi, 8
      dec ebx
      jnz l
      pop ebp
      pop ecx
   }
}

//----------------------------
// Sort by byte 3.
void sort_3_b(sort_entry_32 *dst, sort_entry_32 *src, unsigned int *indx, unsigned int num){

   __asm{
      push ecx
      mov edi, dst
      mov esi, src
      mov edx, indx
      mov ebx, num
      push ebp
      xor eax, eax
   l:
      mov al, [esi+3]
      mov ebp, [edx+eax*4]
      inc dword ptr [edx+eax*4]
      mov ecx, [esi]
      mov [edi+ebp*8], ecx
      mov ecx, [esi+4]
      mov [edi+ebp*8+4], ecx
      add esi, 8
      dec ebx
      jnz l
      pop ebp
      pop ecx
   }
}

//----------------------------
// Skips sorting certain radix, if all values are similar.
// LS3DF 0x100619b0
void RadixSort32(sort_entry_32 *entries, int num){

   if(!num)
      return;
                              //make counts of all 4 bytes
   __asm{
      push ecx
      mov esi, entries
      mov edi, num
      dec edi
      xor eax, eax
      xor ebx, ebx
   l_count:
      mov edx, [esi+edi*8]
      mov ecx, edx
      mov al, dl
      shr ecx, 16
      inc dword ptr count0[eax*4]
      mov bl, cl
      mov al, dh
      inc dword ptr count2[ebx*4]
      shr ecx, 8
      inc dword ptr count1[eax*4]
      inc dword ptr count3[ecx*4]
      dec edi
      jns l_count
      pop ecx
   }
   unsigned int size = num * sizeof(sort_entry_32);
   if(GlobalStorageSize < size){
      delete[] GlobalStorage;
      GlobalStorage = new unsigned char[size];
      GlobalStorageSize = size;
   }
   sort_entry_32 *temp = (sort_entry_32*)GlobalStorage;
   sort_entry_32 *src = entries, *dst = temp;
   unsigned int index[256];

                              //sort by byte 0
   if(count0[0] == (unsigned int)num)
      count0[0] = 0;
   else
   if(count0[0xff] == (unsigned int)num)
      count0[0xff] = 0;
   else{
      MakeCountIndicies(index, count0);
      sort_0_b(dst, src, index, num);
      Swap((int&)dst, (int&)src);
   }
                              //sort by byte 1
   if(count1[0] == (unsigned int)num)
      count1[0] = 0;
   else
   if(count1[0xff] == (unsigned int)num)
      count1[0xff] = 0;
   else{
      MakeCountIndicies(index, count1);
      sort_1_b(dst, src, index, num);
      Swap((int&)dst, (int&)src);
   }
                              //sort by byte 2
   if(count2[0] == (unsigned int)num)
      count2[0] = 0;
   else
   if(count2[0xff] == (unsigned int)num)
      count2[0xff] = 0;
   else{
      MakeCountIndicies(index, count2);
      sort_2_b(dst, src, index, num);
      Swap((int&)dst, (int&)src);
   }
                              //sort by byte 3 (tests the counters 0x80 and 0x7f, as if signed)
   if(count3[0x80] == (unsigned int)num)
      count3[0x80] = 0;
   else
   if(count3[0x7f] == (unsigned int)num)
      count3[0x7f] = 0;
   else{
      MakeCountIndicies(index, count3);
      sort_3_b(dst, src, index, num);
      Swap((int&)dst, (int&)src);
   }
                              //make sure that data end up back in user's memory
   if(src != entries)
      memcpy(entries, temp, size);
}

//----------------------------
