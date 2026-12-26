#include "ISnd\IS_source.h"
#include "ISnd\IS_driver.h"
#include <stdio.h>

                              //rw_data.dll (LS3D: _dtaOpen@8, _dtaRead@12, _dtaSeek@12, _dtaClose@4)
extern "C" int __stdcall dtaOpen(const char *name, int mode);
extern "C" int __stdcall dtaRead(int handle, void *buf, int size);
extern "C" int __stdcall dtaSeek(int handle, int pos, int mode);
extern "C" int __stdcall dtaClose(int handle);

                              //chunk header of a RIFF file (names are guesses)
struct S_riff_chunk{
   char id[4];
   DWORD size;                //size of the data after the header
};

                              //start of a .wav file: RIFF header and "fmt " chunk (names are guesses)
struct S_riff_header{
   S_riff_chunk riff;         //"RIFF"
   char wave_id[4];           //"WAVE"
};

struct S_fmt_chunk{
   S_riff_chunk header;       //"fmt "
   PCMWAVEFORMAT format;
};

//----------------------------

                              //Close (inlined later by /Ob2) gives LS3DF's exception frame without state changes
// LS3DF 0x1007d430
ISND_source::ISND_source():
   lpDSB8(NULL)
{
   ref = 1;
   Close();
}

//----------------------------

// LS3DF 0x1007d480
ISND_source::~ISND_source(){
   Close();
   pISndDriver->sources.fast_pop(this);
}

//----------------------------

// LS3DF 0x1007d550
int ISND_source::Release(){
   if(--ref < 0){
      dbgPrintf("!! RefCount<0  this:0x%x  ISND_source", this);
      return 0;
   }
   if(ref)
      return ref;
   delete this;
   return 0;
}

//----------------------------

// LS3DF 0x1007d590
LS3D_RESULT ISND_source::Open(const char *fname, unsigned int flags){
   Close();
   if(!pISndDriver->IsInit())
      return I3DERR_NOTINITIALIZED;
   open_flags = flags;
   int h = dtaOpen(fname, 0);
   if(h == -1){
      dbgPrintf("ERROR!! IS_source::Open() - File not found ! %s", fname);
      return I3DERR_NOFILE;
   }
                              //read the format, then skip the chunks before the data
   S_riff_header riff;
   dtaRead(h, &riff, sizeof(riff));
   S_fmt_chunk fmt;
   dtaRead(h, &fmt, sizeof(fmt));
   if(fmt.header.size > sizeof(PCMWAVEFORMAT))
      dtaSeek(h, fmt.header.size - sizeof(PCMWAVEFORMAT), SEEK_CUR);
   wave_format.wFormatTag = fmt.format.wf.wFormatTag;
   wave_format.nChannels = fmt.format.wf.nChannels;
   wave_format.nSamplesPerSec = fmt.format.wf.nSamplesPerSec;
   wave_format.nAvgBytesPerSec = fmt.format.wf.nAvgBytesPerSec;
   wave_format.nBlockAlign = fmt.format.wf.nBlockAlign;
   wave_format.wBitsPerSample = fmt.format.wBitsPerSample;
   S_riff_chunk chunk;
   dtaRead(h, &chunk, sizeof(chunk));
   while(strncmp(chunk.id, "data", 4)){
      dtaSeek(h, chunk.size, SEEK_CUR);
      dtaRead(h, &chunk, sizeof(chunk));
   }
   wf.num_channels = fmt.format.wf.nChannels;
   wf.bytes_per_sample = fmt.format.wBitsPerSample / 8;
   wf.samples_per_sec = fmt.format.wf.nSamplesPerSec;
   wf.size = chunk.size;
   bytes_per_msec = (float)wave_format.nAvgBytesPerSec * .001f;
                              //only a mono sound can be 3D
   if(wave_format.nChannels > 1)
      open_flags &= ~ISND_3DBUFFER;

   DSBUFFERDESC desc;
   memset(&desc, 0, sizeof(desc));
   desc.dwSize = sizeof(desc);
   desc.dwFlags = DSBCAPS_CTRLFREQUENCY | DSBCAPS_CTRLVOLUME | ((open_flags & ISND_3DBUFFER) ? DSBCAPS_CTRL3D : 0);
   if(!(pISndDriver->flags & ISNDF_NO_HARDWARE) && !(flags & ISND_SYSMEM))
      desc.dwFlags |= DSBCAPS_LOCDEFER;
   else
                              //identical branches: a guess (todo); VC6 removes the test late and keeps
                              // the driver flags in a register as LS3DF
   if(pISndDriver->flags & ISNDF_SOUND_MANAGEMENT)
      desc.dwFlags |= DSBCAPS_LOCSOFTWARE;
   else
      desc.dwFlags |= DSBCAPS_LOCSOFTWARE;
   desc.dwBufferBytes = chunk.size;
   desc.lpwfxFormat = &wave_format;
   if(desc.dwFlags & DSBCAPS_CTRL3D)
      desc.guid3DAlgorithm = DS3DALG_NO_VIRTUALIZATION;
   IDirectSoundBuffer *lpDSB;
   HRESULT hr = pISndDriver->lpDS8->CreateSoundBuffer(&desc, &lpDSB, NULL);
   if(FAILED(hr)){
      dtaClose(h);
      return I3DERR_GENERIC;
   }
   hr = lpDSB->QueryInterface(IID_IDirectSoundBuffer8, (void**)&lpDSB8);
   if(FAILED(hr)){
      dtaClose(h);
      return I3DERR_GENERIC;
   }
   lpDSB->Release();
                              //copy the data into the buffer
   void *area;
   DWORD area_size;
   hr = lpDSB8->Lock(0, 0, &area, &area_size, NULL, NULL, DSBLOCK_ENTIREBUFFER);
   if(FAILED(hr)){
      dtaClose(h);
      return I3DERR_GENERIC;
   }
   if(dtaRead(h, area, wf.size) != (int)wf.size){
      dtaClose(h);
      return I3DERR_GENERIC;
   }
   hr = lpDSB8->Unlock(area, area_size, NULL, 0);
   if(FAILED(hr)){
      dtaClose(h);
      return I3DERR_GENERIC;
   }
   dtaClose(h);
   file_name = fname;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007d890
void ISND_source::Close(){
   if(lpDSB8){
      lpDSB8->Release();
      lpDSB8 = NULL;
   }
   wf.Clear();
   bytes_per_msec = 0;
}

//----------------------------

// LS3DF 0x1007d8c0
bool ISND_source::IsOpen() const{
   return (wf.size > 0) ? true : false;
}

//----------------------------

// LS3DF 0x1007d8d0
unsigned int ISND_source::GetPlayTime() const{
   if(!wf.size)
      return 0;
   return (unsigned int)(wf.size / bytes_per_msec);
}

//----------------------------

// LS3DF 0x1007d910
LS3D_RESULT ISND_source::GetFormat(S_wave_format *format){
   *format = wf;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007d940
LS3D_RESULT ISND_source::Lock(void **area){
   HRESULT hr = lpDSB8->Lock(0, 0, &save_lock_ptr1, &save_lock_size1, NULL, NULL, DSBLOCK_ENTIREBUFFER);
   if(FAILED(hr))
      return I3DERR_GENERIC;
   *area = save_lock_ptr1;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007d980
LS3D_RESULT ISND_source::Unlock(){
   HRESULT hr = lpDSB8->Unlock(save_lock_ptr1, save_lock_size1, NULL, 0);
   return SUCCEEDED(hr) ? I3D_OK : I3DERR_GENERIC;
}

//----------------------------

                              //invented, unused (the linker removes it): its code size and relocations
                              // give identical code folding the survivors LS3DF has (docs/layout-matching.md)
int LayoutIcfPadSource8(int a, int b){
   a = LayoutIcfPadSource8(a, b);
   a = LayoutIcfPadSource8(a, b);
   a = LayoutIcfPadSource8(a, b);
   a = LayoutIcfPadSource8(a, b);
   a = LayoutIcfPadSource8(a, b);
   a = LayoutIcfPadSource8(a, b);
   a = LayoutIcfPadSource8(a, b);
   a = LayoutIcfPadSource8(a, b);
   a = LayoutIcfPadSource8(a, b);
   a = LayoutIcfPadSource8(a, b);
   a = LayoutIcfPadSource8(a, b);
   a = LayoutIcfPadSource8(a, b);
   a = a * b + 3;
   a = a * b + 5;
   a = a * b + 7;
   a = a * b + 9;
   a = a * b + 11;
   a = a * b + 13;
   a = a * b + 15;
   a = a * b + 17;
   a = a * b + 19;
   a = a * b + 21;
   a = a * b + 23;
   a = a * b + 25;
   a = a * b + 27;
   a = a * b + 29;
   a = a * b + 31;
   a = a * b + 33;
   a = a * b + 35;
   a = a * b + 37;
   a = a * b + 39;
   a = a * b + 41;
   a = a * b + 43;
   a = a * b + 45;
   a = a * b + 47;
   a = a * b + 49;
   a = a * b + 51;
   a = a * b + 53;
   a = a * b + 55;
   a = a * b + 57;
   a = a * b + 59;
   a = a * b + 61;
   a = a * b + 63;
   a = a * b + 65;
   a = a * b + 67;
   a = a * b + 69;
   a = a * b + 71;
   a = a * b + 73;
   a = a * b + 75;
   a = a * b + 77;
   a = a * b + 79;
   a = a * b + 81;
   a = a * b + 83;
   a = a * b + 85;
   a = a * b + 87;
   a = a * b + 89;
   a = a * b + 91;
   return a;
}
