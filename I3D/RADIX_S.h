#ifndef __RADIX_S_H
#define __RADIX_S_H

//----------------------------
                              //sorting structure - a data item with associated sorting value
struct sort_entry_32{
   int sort_value;
   void *data;
};

//----------------------------
// Sort entries by sort_value (radix sort, 4 passes of 8 bits).
void RadixSort32(sort_entry_32 *entries, int num);

//----------------------------

#endif
