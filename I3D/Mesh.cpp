// LS3D's Mesh.obj. LS3DF.dll has no code or data from it except the dynamic initializer of zero_vec
// (I3d_math.h); the rest is not called (dropped by the linker) or left out. Which headers the original included is not known.

#include "I3D\I3d_math.h"

extern "C" void *__cdecl memmove(void *dst, const void *src, unsigned int size);

//----------------------------
                              //invented, unused (the linker removes it), stands for functions of the original that
                              // the linker dropped:
                              // - LS3DF's C library has memmove at the place where an object between I3d_sector and
                              //   cpuid uses it first; LS3D's Mesh.obj has the unused MatchingNearVertices, which
                              //   calls it
                              // - LS3DF's dropped functions have 143 more absolute relocations than ours: the size of
                              //   .reloc in the section header counts them (docs/pe-header.md)
void LayoutPadMesh(const char **dst, const void *src, unsigned int size){
   memmove(dst, src, size);
   dst[0] = (const char*)LayoutPadMesh + 0;
   dst[1] = (const char*)LayoutPadMesh + 1;
   dst[2] = (const char*)LayoutPadMesh + 2;
   dst[3] = (const char*)LayoutPadMesh + 3;
   dst[4] = (const char*)LayoutPadMesh + 4;
   dst[5] = (const char*)LayoutPadMesh + 5;
   dst[6] = (const char*)LayoutPadMesh + 6;
   dst[7] = (const char*)LayoutPadMesh + 7;
   dst[8] = (const char*)LayoutPadMesh + 8;
   dst[9] = (const char*)LayoutPadMesh + 9;
   dst[10] = (const char*)LayoutPadMesh + 10;
   dst[11] = (const char*)LayoutPadMesh + 11;
   dst[12] = (const char*)LayoutPadMesh + 12;
   dst[13] = (const char*)LayoutPadMesh + 13;
   dst[14] = (const char*)LayoutPadMesh + 14;
   dst[15] = (const char*)LayoutPadMesh + 15;
   dst[16] = (const char*)LayoutPadMesh + 16;
   dst[17] = (const char*)LayoutPadMesh + 17;
   dst[18] = (const char*)LayoutPadMesh + 18;
   dst[19] = (const char*)LayoutPadMesh + 19;
   dst[20] = (const char*)LayoutPadMesh + 20;
   dst[21] = (const char*)LayoutPadMesh + 21;
   dst[22] = (const char*)LayoutPadMesh + 22;
   dst[23] = (const char*)LayoutPadMesh + 23;
   dst[24] = (const char*)LayoutPadMesh + 24;
   dst[25] = (const char*)LayoutPadMesh + 25;
   dst[26] = (const char*)LayoutPadMesh + 26;
   dst[27] = (const char*)LayoutPadMesh + 27;
   dst[28] = (const char*)LayoutPadMesh + 28;
   dst[29] = (const char*)LayoutPadMesh + 29;
   dst[30] = (const char*)LayoutPadMesh + 30;
   dst[31] = (const char*)LayoutPadMesh + 31;
   dst[32] = (const char*)LayoutPadMesh + 32;
   dst[33] = (const char*)LayoutPadMesh + 33;
   dst[34] = (const char*)LayoutPadMesh + 34;
   dst[35] = (const char*)LayoutPadMesh + 35;
   dst[36] = (const char*)LayoutPadMesh + 36;
   dst[37] = (const char*)LayoutPadMesh + 37;
   dst[38] = (const char*)LayoutPadMesh + 38;
   dst[39] = (const char*)LayoutPadMesh + 39;
   dst[40] = (const char*)LayoutPadMesh + 40;
   dst[41] = (const char*)LayoutPadMesh + 41;
   dst[42] = (const char*)LayoutPadMesh + 42;
   dst[43] = (const char*)LayoutPadMesh + 43;
   dst[44] = (const char*)LayoutPadMesh + 44;
   dst[45] = (const char*)LayoutPadMesh + 45;
   dst[46] = (const char*)LayoutPadMesh + 46;
   dst[47] = (const char*)LayoutPadMesh + 47;
   dst[48] = (const char*)LayoutPadMesh + 48;
   dst[49] = (const char*)LayoutPadMesh + 49;
   dst[50] = (const char*)LayoutPadMesh + 50;
   dst[51] = (const char*)LayoutPadMesh + 51;
   dst[52] = (const char*)LayoutPadMesh + 52;
   dst[53] = (const char*)LayoutPadMesh + 53;
   dst[54] = (const char*)LayoutPadMesh + 54;
   dst[55] = (const char*)LayoutPadMesh + 55;
   dst[56] = (const char*)LayoutPadMesh + 56;
   dst[57] = (const char*)LayoutPadMesh + 57;
   dst[58] = (const char*)LayoutPadMesh + 58;
   dst[59] = (const char*)LayoutPadMesh + 59;
   dst[60] = (const char*)LayoutPadMesh + 60;
   dst[61] = (const char*)LayoutPadMesh + 61;
   dst[62] = (const char*)LayoutPadMesh + 62;
   dst[63] = (const char*)LayoutPadMesh + 63;
   dst[64] = (const char*)LayoutPadMesh + 64;
   dst[65] = (const char*)LayoutPadMesh + 65;
   dst[66] = (const char*)LayoutPadMesh + 66;
   dst[67] = (const char*)LayoutPadMesh + 67;
   dst[68] = (const char*)LayoutPadMesh + 68;
   dst[69] = (const char*)LayoutPadMesh + 69;
   dst[70] = (const char*)LayoutPadMesh + 70;
   dst[71] = (const char*)LayoutPadMesh + 71;
   dst[72] = (const char*)LayoutPadMesh + 72;
   dst[73] = (const char*)LayoutPadMesh + 73;
   dst[74] = (const char*)LayoutPadMesh + 74;
   dst[75] = (const char*)LayoutPadMesh + 75;
   dst[76] = (const char*)LayoutPadMesh + 76;
   dst[77] = (const char*)LayoutPadMesh + 77;
   dst[78] = (const char*)LayoutPadMesh + 78;
   dst[79] = (const char*)LayoutPadMesh + 79;
   dst[80] = (const char*)LayoutPadMesh + 80;
   dst[81] = (const char*)LayoutPadMesh + 81;
   dst[82] = (const char*)LayoutPadMesh + 82;
   dst[83] = (const char*)LayoutPadMesh + 83;
   dst[84] = (const char*)LayoutPadMesh + 84;
   dst[85] = (const char*)LayoutPadMesh + 85;
   dst[86] = (const char*)LayoutPadMesh + 86;
   dst[87] = (const char*)LayoutPadMesh + 87;
   dst[88] = (const char*)LayoutPadMesh + 88;
   dst[89] = (const char*)LayoutPadMesh + 89;
   dst[90] = (const char*)LayoutPadMesh + 90;
   dst[91] = (const char*)LayoutPadMesh + 91;
   dst[92] = (const char*)LayoutPadMesh + 92;
   dst[93] = (const char*)LayoutPadMesh + 93;
   dst[94] = (const char*)LayoutPadMesh + 94;
   dst[95] = (const char*)LayoutPadMesh + 95;
   dst[96] = (const char*)LayoutPadMesh + 96;
   dst[97] = (const char*)LayoutPadMesh + 97;
   dst[98] = (const char*)LayoutPadMesh + 98;
   dst[99] = (const char*)LayoutPadMesh + 99;
   dst[100] = (const char*)LayoutPadMesh + 100;
   dst[101] = (const char*)LayoutPadMesh + 101;
   dst[102] = (const char*)LayoutPadMesh + 102;
   dst[103] = (const char*)LayoutPadMesh + 103;
   dst[104] = (const char*)LayoutPadMesh + 104;
   dst[105] = (const char*)LayoutPadMesh + 105;
   dst[106] = (const char*)LayoutPadMesh + 106;
   dst[107] = (const char*)LayoutPadMesh + 107;
   dst[108] = (const char*)LayoutPadMesh + 108;
   dst[109] = (const char*)LayoutPadMesh + 109;
   dst[110] = (const char*)LayoutPadMesh + 110;
   dst[111] = (const char*)LayoutPadMesh + 111;
   dst[112] = (const char*)LayoutPadMesh + 112;
   dst[113] = (const char*)LayoutPadMesh + 113;
   dst[114] = (const char*)LayoutPadMesh + 114;
   dst[115] = (const char*)LayoutPadMesh + 115;
   dst[116] = (const char*)LayoutPadMesh + 116;
   dst[117] = (const char*)LayoutPadMesh + 117;
   dst[118] = (const char*)LayoutPadMesh + 118;
   dst[119] = (const char*)LayoutPadMesh + 119;
   dst[120] = (const char*)LayoutPadMesh + 120;
   dst[121] = (const char*)LayoutPadMesh + 121;
   dst[122] = (const char*)LayoutPadMesh + 122;
   dst[123] = (const char*)LayoutPadMesh + 123;
   dst[124] = (const char*)LayoutPadMesh + 124;
   dst[125] = (const char*)LayoutPadMesh + 125;
   dst[126] = (const char*)LayoutPadMesh + 126;
   dst[127] = (const char*)LayoutPadMesh + 127;
   dst[128] = (const char*)LayoutPadMesh + 128;
   dst[129] = (const char*)LayoutPadMesh + 129;
   dst[130] = (const char*)LayoutPadMesh + 130;
   dst[131] = (const char*)LayoutPadMesh + 131;
   dst[132] = (const char*)LayoutPadMesh + 132;
   dst[133] = (const char*)LayoutPadMesh + 133;
   dst[134] = (const char*)LayoutPadMesh + 134;
   dst[135] = (const char*)LayoutPadMesh + 135;
   dst[136] = (const char*)LayoutPadMesh + 136;
   dst[137] = (const char*)LayoutPadMesh + 137;
   dst[138] = (const char*)LayoutPadMesh + 138;
   dst[139] = (const char*)LayoutPadMesh + 139;
   dst[140] = (const char*)LayoutPadMesh + 140;
   dst[141] = (const char*)LayoutPadMesh + 141;
   dst[142] = (const char*)LayoutPadMesh + 142;
}
