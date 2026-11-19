// LS3D's mmgr.obj (no code in LS3D either; its folder is not known). LS3DF.dll has no code, data or dynamic
// initializer from it, but LS3DF's Rich header counts 61 C++ objects, so the file still existed.
//an #include: as an empty file it would leave an empty /YX pch, the next files would compile without
// the headers in the pch (LS3DF's ISnd objects show them in it; docs/codegen.md, "A precompiled header ..."); which
// header is not known
#include <stdlib.h>
