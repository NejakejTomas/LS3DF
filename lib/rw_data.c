// Exports of rw_data.dll (Illusion's archive reader) for its import library (build.ps1). Decorated names
// (_dtaOpen@8) can't be written in a .def file, so they are exported from this object file.
// The hint of an import is the index of its name in the sorted export list. LS3DF's hints (_dtaClose@4 = 3,
// ..., _dtaWrite@12 = 17) need at least 18 names; the game's rw_data.dll exports only 12. The "Unknown" names are
// placeholders that fill the gaps, so the hints come out as in LS3DF.
#pragma comment(linker, "/EXPORT:_dtaBin2Text@8")
#pragma comment(linker, "/EXPORT:_dtaBin2TextUnknown1@0")
#pragma comment(linker, "/EXPORT:_dtaBin2TextUnknown2@0")
#pragma comment(linker, "/EXPORT:_dtaClose@4")
#pragma comment(linker, "/EXPORT:_dtaCreate@4")
#pragma comment(linker, "/EXPORT:_dtaCreateUnknown1@0")
#pragma comment(linker, "/EXPORT:_dtaDelete@4")
#pragma comment(linker, "/EXPORT:_dtaDumpMemoryLeaks@4")
#pragma comment(linker, "/EXPORT:_dtaDumpMemoryLeaksUnknown1@0")
#pragma comment(linker, "/EXPORT:_dtaGetTime@12")
#pragma comment(linker, "/EXPORT:_dtaOpen@8")
#pragma comment(linker, "/EXPORT:_dtaOpenUnknown1@0")
#pragma comment(linker, "/EXPORT:_dtaOpenWrite@8")
#pragma comment(linker, "/EXPORT:_dtaRead@12")
#pragma comment(linker, "/EXPORT:_dtaSeek@12")
#pragma comment(linker, "/EXPORT:_dtaSetDtaFirstForce@0")
#pragma comment(linker, "/EXPORT:_dtaSetDtaFirstForceUnknown1@0")
#pragma comment(linker, "/EXPORT:_dtaWrite@12")
