// Sound driver (LS3DF.dll, game 1.2). The file and folder names are guesses.
// Virtual methods in LS3DF vtable order (ISND_driver 0x1009da88, 15 entries; same as LS3D). VC6 puts overloaded
// virtual functions into the vtable in reverse declaration order. Only the members used by decompiled code are
// declared.

#ifndef __IS_DRIVER_H
#define __IS_DRIVER_H

#include <windows.h>
#include <dsound.h>
#include "LS3D.h"
#include "C_list.h"

                              //member names from Insanity3D
struct ISND_INIT{
   int mix_frequency;
   int num_channels;
   int bits_per_second;
   unsigned int flags;
   void *hwnd;
};

                              //function table of the EAX-AC3 library (eaxac3.lib); its real name and layout
                              // are not known: only the entries IShow uses are named, after their use. The
                              // pointers have no calling convention, so /Gr makes them __fastcall (LS3DF passes
                              // the arguments in ecx, edx)
struct S_eaxac3_functions{
   void *unknown_00[5];
   long (*ClosePlaybackDevice)(int device);  //+0x14
   void *unknown_18[4];
   long (*CloseStream)(int stream);          //+0x28
   void *unknown_2c;
   long (*PlayStream)(int stream, int loop); //+0x30
   long (*StopStream)(int stream);           //+0x34
   long (*PauseStream)(int stream);          //+0x38
   long (*ResumeStream)(int stream);         //+0x3c
};

extern bool ISndIsInit;       //true between Init and Close (LS3D name)

#ifndef GHIDRA_TYPES

class ISND_source;
class ISND_sound;
class ISND_3Dsound;
class ISND_3Dlistener;

class ISND_driver{
   int unknown_04;
   int unknown_08;            //1 after construction
   int unknown_0c;
   int unknown_10;
   int unknown_14;
   int unknown_18;
   int unknown_1c;
   S_eaxac3_functions *eax_ac3;  //+0x20, NULL without EAX-AC3 (name is a guess)
   int unknown_24;
   IDirectSoundBuffer *lpDSP; //+0x28, primary buffer (name from Insanity3D)
   IDirectSound3DListener8 *ds_listener8;  //+0x2c, used by ISND_3Dlistener::Update
   int unknown_30;
   float volume;              //+0x34, global volume (name from Insanity3D)
   unsigned int unknown_38;   //max. frequency from DSCAPS (set by Init)
   unsigned int unknown_3c;   //min. frequency from DSCAPS (set by Init)
   C_list<ISND_source*> sources; //+0x40, created sources; Close lists the unreleased ones (name is a guess)
   int unknown_50;
   int unknown_54;

   ISND_driver();             //private in LS3D (??0ISND_driver@@AAE@XZ)
   ~ISND_driver();            //private in LS3D (??1ISND_driver@@AAE@XZ)

   friend class BreBre;       //creates and deletes it (Globals.cpp)
   friend class ISND_3Dlistener;
   friend class I3D_scene;    //m_UpdateSoundProperties reads unknown_30
   friend class ISND_sound;
   friend class IShow;
public:
   virtual LS3D_RESULT I3DAPI Init(void *hwnd, int mix_frequency, int num_channels, int bits_per_second,
      unsigned int flags);
   virtual LS3D_RESULT I3DAPI Init(ISND_INIT *init);
   virtual void I3DAPI Close();
   virtual bool I3DAPI IsInit() const;
   virtual LS3D_RESULT I3DAPI InitBuffer(int mix_frequency, int num_channels, int bits_per_second);
   virtual LS3D_RESULT I3DAPI SetVolume(float volume);
   virtual LS3D_RESULT I3DAPI GetCaps(unsigned int *const caps) const;
   virtual ISND_source *I3DAPI CreateSource();
   virtual LS3D_RESULT I3DAPI CreateSource(ISND_source **ret);
   virtual ISND_sound *I3DAPI CreateSound();
   virtual LS3D_RESULT I3DAPI CreateSound(ISND_sound **ret);
   virtual ISND_3Dsound *I3DAPI Create3DSound();
   virtual LS3D_RESULT I3DAPI Create3DSound(ISND_3Dsound **ret);
   virtual ISND_3Dlistener *I3DAPI CreateListener();
   virtual LS3D_RESULT I3DAPI CreateListener(ISND_3Dlistener **ret);
};

#endif   //!GHIDRA_TYPES

#endif
