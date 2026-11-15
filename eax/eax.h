// Creative EAX 3.0 declarations used by LS3DF.dll (game 1.2). The SDK header (eax.h) is not available: the GUID
// names come from LS3D's publics (eaxguid.lib), the values from LS3DF; the rest has the names of the EAX 3.0 SDK.

#ifndef __EAX_H
#define __EAX_H

#include <windows.h>

                              //eaxguid.lib (eaxguid.c); same order as in LS3D and LS3DF
DEFINE_GUID(DSPROPSETID_EAX_ReverbProperties,
   0x4a4e6fc1, 0xc341, 0x11d1, 0xb7, 0x3a, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00);
DEFINE_GUID(DSPROPSETID_EAXBUFFER_ReverbProperties,
   0x4a4e6fc0, 0xc341, 0x11d1, 0xb7, 0x3a, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00);
DEFINE_GUID(DSPROPSETID_EAX20_ListenerProperties,
   0x0306a6a8, 0xb224, 0x11d2, 0x99, 0xe5, 0x00, 0x00, 0xe8, 0xd8, 0xc7, 0x22);
DEFINE_GUID(DSPROPSETID_EAX20_BufferProperties,
   0x0306a6a7, 0xb224, 0x11d2, 0x99, 0xe5, 0x00, 0x00, 0xe8, 0xd8, 0xc7, 0x22);
DEFINE_GUID(DSPROPSETID_EAX30_ListenerProperties,
   0xa8fa6882, 0xb476, 0x11d3, 0xbd, 0xb9, 0x00, 0xc0, 0xf0, 0x2d, 0xdf, 0x87);
DEFINE_GUID(DSPROPSETID_EAX30_BufferProperties,
   0xa8fa6881, 0xb476, 0x11d3, 0xbd, 0xb9, 0x00, 0xc0, 0xf0, 0x2d, 0xdf, 0x87);
DEFINE_GUID(CLSID_EAX20_Manager,
   0x60b721a1, 0xf7c8, 0x11d2, 0xa0, 0x2e, 0x00, 0x50, 0x04, 0x06, 0x18, 0xb8);
DEFINE_GUID(IID_EAX20_Manager,
   0x60b721a2, 0xf7c8, 0x11d2, 0xa0, 0x2e, 0x00, 0x50, 0x04, 0x06, 0x18, 0xb8);
DEFINE_GUID(IID_EAX25_Manager,
   0xab6a8d23, 0x8356, 0x11d4, 0x88, 0x13, 0x00, 0x50, 0x04, 0x06, 0x2f, 0x83);
DEFINE_GUID(CLSID_EAXDirectSound,
   0x4ff53b81, 0x1ce0, 0x11d3, 0xaa, 0xb8, 0x00, 0xa0, 0xc9, 0x59, 0x49, 0xd5);
DEFINE_GUID(CLSID_EAXDirectSound8,
   0xca503b60, 0xb176, 0x11d4, 0xa0, 0x94, 0xd0, 0xc0, 0xbf, 0x3a, 0x56, 0x0c);

#ifndef EAX_GUIDS_ONLY       //eaxguid.c: the GUIDs only (I3d_math.h would add a dynamic initializer)

#include "I3D\I3d_math.h"

                              //listener properties (EAXLISTENERPROPERTIES; the SDK's EAXVECTOR is an S_vector here)
struct S_eax3_listener_properties{
   unsigned long ulEnvironment;
   float flEnvironmentSize;
   float flEnvironmentDiffusion;
   long lRoom;
   long lRoomHF;
   long lRoomLF;
   float flDecayTime;
   float flDecayHFRatio;
   float flDecayLFRatio;
   long lReflections;
   float flReflectionsDelay;
   S_vector vReflectionsPan;
   long lReverb;
   float flReverbDelay;
   S_vector vReverbPan;
   float flEchoTime;
   float flEchoDepth;
   float flModulationTime;
   float flModulationDepth;
   float flAirAbsorptionHF;
   float flHFReference;
   float flLFReference;
   float flRoomRolloffFactor;
   unsigned long ulFlags;
};

#define EAX_ENVIRONMENT_UNDEFINED 26
#define EAXLISTENERFLAGS_DEFAULT  0x3f   //all six EAXLISTENERFLAGS_..._SCALE / _LIMIT flags

                              //listener property IDs (DSPROPERTY_EAX_LISTENERPROPERTY)
#define DSPROPERTY_EAXLISTENER_ALLPARAMETERS 1
#define DSPROPERTY_EAXLISTENER_ENVIRONMENT   2
#define DSPROPERTY_EAXLISTENER_ENVIRONMENTSIZE 3
#define DSPROPERTY_EAXLISTENER_ENVIRONMENTDIFFUSION 4
#define DSPROPERTY_EAXLISTENER_ROOM          5
#define DSPROPERTY_EAXLISTENER_ROOMHF        6
#define DSPROPERTY_EAXLISTENER_ROOMLF        7
#define DSPROPERTY_EAXLISTENER_DECAYTIME     8
#define DSPROPERTY_EAXLISTENER_DECAYHFRATIO  9
#define DSPROPERTY_EAXLISTENER_DECAYLFRATIO  10
#define DSPROPERTY_EAXLISTENER_REFLECTIONS   11
#define DSPROPERTY_EAXLISTENER_REFLECTIONSDELAY 12
#define DSPROPERTY_EAXLISTENER_REFLECTIONSPAN 13
#define DSPROPERTY_EAXLISTENER_REVERB        14
#define DSPROPERTY_EAXLISTENER_REVERBDELAY   15
#define DSPROPERTY_EAXLISTENER_REVERBPAN     16
#define DSPROPERTY_EAXLISTENER_ECHOTIME      17
#define DSPROPERTY_EAXLISTENER_ECHODEPTH     18
#define DSPROPERTY_EAXLISTENER_MODULATIONTIME 19
#define DSPROPERTY_EAXLISTENER_MODULATIONDEPTH 20
#define DSPROPERTY_EAXLISTENER_AIRABSORPTIONHF 21
#define DSPROPERTY_EAXLISTENER_HFREFERENCE   22
#define DSPROPERTY_EAXLISTENER_LFREFERENCE   23
#define DSPROPERTY_EAXLISTENER_ROOMROLLOFFFACTOR 24
#define DSPROPERTY_EAXLISTENER_FLAGS         25

#endif   //!EAX_GUIDS_ONLY

#endif
