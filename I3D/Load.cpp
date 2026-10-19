// Scene loader (LS3DF.dll, game 1.2). The file name follows LS3D's Load.obj.

#include "LS3D.h"

                              //loader callback message for progress (value from LS3DF; name is a guess)
#define LOAD_CBM_PROGRESS     ((LS3D_CALLBACK_MESSAGE)8)
                              //LoadCBflags: report progress (as Insanity3D's I3DLOAD_PROGRESS)
#define LOADCBF_PROGRESS      2
                              //report progress only after it grew by this much
#define PROGRESS_STEP         .02f

LS3D_CALLBACK_PROC *pLoadCallback;
unsigned int LoadCBflags;
void *LoadCbContext;

static float progress_reported;  //last progress sent to the callback (name is a guess)
static float progress_current;   //copy of the last reported progress (name is a guess)

//----------------------------

// LS3DF 0x10060390
void LoadProgress(float progress){
   if(progress_reported + PROGRESS_STEP > progress)
      return;
   if(LoadCBflags & LOADCBF_PROGRESS){
      progress_reported = progress;
      progress_current = progress;
      pLoadCallback(LOAD_CBM_PROGRESS, *(unsigned int*)&progress, 1, LoadCbContext);
   }
}
