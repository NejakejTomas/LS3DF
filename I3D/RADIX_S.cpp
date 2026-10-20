// Radix sort (LS3DF.dll, game 1.2). The file name follows LS3D's RADIX_S.obj.
// Global names are not known; they are named after what the code does with them.

#include <string.h>
#include "I3D\RADIX_S.h"

typedef unsigned long dword;

                              //histograms of the 4 bytes of sort_value; each pass leaves its table zeroed
static dword radix_count_1[256];   //LS3DF 0x101c3c30
static dword radix_count_2[256];   //LS3DF 0x101c4030
static dword radix_count_0[256];   //LS3DF 0x101c4430
static dword radix_count_3[256];   //LS3DF 0x101c4830
static void *radix_temp;      //LS3DF 0x101c4c30, temporary buffer, kept between calls
static dword radix_temp_size; //LS3DF 0x101c4c34, size of radix_temp in bytes

//----------------------------
                              //turn the histogram cnt into start offsets (stored into offsets) and zero cnt
                              //__asm: a macro with a hand-written loop (inc bl), see RadixSort32
#define RADIX_PREFIX(cnt) \
   { \
      dword *ofs = offsets; \
      __asm mov eax, ofs \
      __asm mov edx, offset cnt \
      __asm xor edi, edi \
      __asm xor esi, esi \
      __asm xor ebx, ebx \
      __asm l_prefix_##cnt: \
      __asm mov [eax+ebx*4], edi \
      __asm add edi, [edx+ebx*4] \
      __asm mov [edx+ebx*4], esi \
      __asm inc bl \
      __asm jnz l_prefix_##cnt \
   }

//----------------------------
                              //move all entries from src to dst, to the slot given by their byte at byte_index
#define RADIX_SCATTER(byte_index) \
   { \
      dword *ofs = offsets; \
      const sort_entry_32 *s = src; \
      sort_entry_32 *d = dst; \
      __asm push ecx \
      __asm mov edi, d \
      __asm mov esi, s \
      __asm mov edx, ofs \
      __asm mov ebx, num \
      __asm push ebp \
      __asm xor eax, eax \
      __asm l_scatter_##byte_index: \
      __asm mov al, [esi+byte_index] \
      __asm mov ebp, [edx+eax*4] \
      __asm inc dword ptr [edx+eax*4] \
      __asm mov ecx, [esi] \
      __asm mov [edi+ebp*8], ecx \
      __asm mov ecx, [esi+4] \
      __asm mov [edi+ebp*8+4], ecx \
      __asm add esi, 8 \
      __asm dec ebx \
      __asm jnz l_scatter_##byte_index \
      __asm pop ebp \
      __asm pop ecx \
   }

//----------------------------
                              //one pass: skipped when all entries have the same byte (cnt[same] == num), then
                              // only that counter is zeroed
#define RADIX_PASS(cnt, byte_index, same_0, same_1) \
   if(cnt[same_0] == (dword)num) \
      cnt[same_0] = 0; \
   else if(cnt[same_1] == (dword)num) \
      cnt[same_1] = 0; \
   else{ \
      RADIX_PREFIX(cnt); \
      RADIX_SCATTER(byte_index); \
      sort_entry_32 *tmp = src; \
      src = dst; \
      dst = tmp; \
   }

//----------------------------
                              //__asm: LS3DF's loops are hand-written (byte registers, push ebp inside the loop)
//not 100%: same instructions and logic, but other stack slots for the locals (num at ebp-0Ch instead of
// ebp-14h, ...), radix_temp is read before the size test instead of after it, and an extra
// "mov ecx, [dst]" after passes 1 and 2 (786 bytes instead of 793)
// LS3DF 0x100619b0
void RadixSort32(sort_entry_32 *entries, int num){

   if(!num)
      return;
                              //histograms of all 4 bytes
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
      inc dword ptr radix_count_0[eax*4]
      mov bl, cl
      mov al, dh
      inc dword ptr radix_count_2[ebx*4]
      shr ecx, 8
      inc dword ptr radix_count_1[eax*4]
      inc dword ptr radix_count_3[ecx*4]
      dec edi
      jns l_count
      pop ecx
   }
   dword size = num * sizeof(sort_entry_32);
   if(radix_temp_size < size){
      delete[] (char*)radix_temp;
      radix_temp = new char[size];
      radix_temp_size = size;
   }
   sort_entry_32 *temp = (sort_entry_32*)radix_temp;
   sort_entry_32 *src = entries, *dst = temp;
   dword offsets[256];

   RADIX_PASS(radix_count_0, 0, 0, 255);
   RADIX_PASS(radix_count_1, 1, 0, 255);
   RADIX_PASS(radix_count_2, 2, 0, 255);
                              //the highest byte tests the counters 128 and 127 (as if signed)
   RADIX_PASS(radix_count_3, 3, 128, 127);

   if(src != entries)
      memcpy(entries, temp, size);
}
