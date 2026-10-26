#include "IGraph\IShow.h"
#include "ISnd\IS_driver.h"
#include "C_list.h"

                              //shows with an open AC3 stream, for the AC3 callback (LS3DF 0x101c5db8; static,
                              // no name in LS3D)
// LS3DF 0x10075890 `dynamic initializer for 'ac3_shows''
static C_list<IShow*> ac3_shows;

//----------------------------
                              //EAX-AC3 stream callback: marks the shows playing 'stream' as finished at its end
// LS3DF 0x100758e0
void __stdcall AC3CallbackFn(unsigned int stream, int event){
   switch(event){
   case EAXAC3_EVENT_END:
      for(int i = ac3_shows.size(); i--; ){
         IShow *show = ac3_shows[i];
         if(stream == (unsigned int)show->ac3_stream)
            show->ac3_finished = true;
      }
      break;
   }
}

//----------------------------

// LS3DF 0x10075920
LS3D_RESULT IShow::AC3Open(const char *name, unsigned int flags){
   AC3Close();
   if(FAILED(pISndDriver->eax_ac3->OpenPlaybackDevice(0)))
      return I3DERR_UNSUPPORTED;
   ac3_device_open = true;
   if(FAILED(pISndDriver->eax_ac3->OpenStream(0, &ac3_stream, AC3CallbackFn, name, 0)))
      return I3DERR_NOFILE;
   if(!ac3_shows.exist(this))
      ac3_shows.push_back(this);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10075a20
void IShow::AC3Close(){
   ac3_paused = false;
   ac3_finished = false;
   ac3_shows.fast_pop(this);
   if(ac3_stream != -1){
      AC3Stop();
      if(FAILED(pISndDriver->eax_ac3->CloseStream(ac3_stream)))
         return;
      ac3_stream = -1;
   }
   if(ac3_device_open){
      if(SUCCEEDED(pISndDriver->eax_ac3->ClosePlaybackDevice(0)))
         ac3_device_open = false;
   }
}

//----------------------------

// LS3DF 0x10075ad0
LS3D_RESULT IShow::AC3Play(bool loop){
   if(ac3_paused){
      ac3_paused = false;
      if(FAILED(pISndDriver->eax_ac3->ResumeStream(ac3_stream)))
         return I3DERR_GENERIC;
   }else{
      if(FAILED(pISndDriver->eax_ac3->PlayStream(ac3_stream, loop)))
         return I3DERR_GENERIC;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10075b30
LS3D_RESULT IShow::AC3Stop(){
   return SUCCEEDED(pISndDriver->eax_ac3->StopStream(ac3_stream)) ? I3D_OK : I3DERR_GENERIC;
}

//----------------------------

// LS3DF 0x10075b60
LS3D_RESULT IShow::AC3Pause(){
   if(FAILED(pISndDriver->eax_ac3->PauseStream(ac3_stream)))
      return I3DERR_GENERIC;
   ac3_paused = true;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10075b90
LS3D_RESULT IShow::AC3SetCurrentTime(int time){
   return SUCCEEDED(pISndDriver->eax_ac3->SetStreamTime(ac3_stream, 0, time)) ? I3D_OK : I3DERR_GENERIC;
}

//----------------------------

// LS3DF 0x10075bc0
LS3D_RESULT IShow::AC3GetCurrentTime(int *time){
   return SUCCEEDED(pISndDriver->eax_ac3->GetStreamTime(ac3_stream, 0, time)) ? I3D_OK : I3DERR_GENERIC;
}

//----------------------------
