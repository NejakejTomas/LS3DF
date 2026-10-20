// CPU detection, from the Processor Pack sample "cpuid.c"
// (VC98\Samples\CPUID). The engine's copy has no _os_support(),
// no os_support member in _p_info, and adds GetCpuSpeed().

#include <windows.h>
#include <mmsystem.h>
#include <string.h>

#define _CPU_FEATURE_MMX    0x0001
#define _CPU_FEATURE_SSE    0x0002
#define _CPU_FEATURE_SSE2    0x0004
#define _CPU_FEATURE_3DNOW  0x0008


#define _MAX_VNAME_LEN	13
#define _MAX_MNAME_LEN	30

typedef struct _processor_info {
    char  v_name[_MAX_VNAME_LEN];       // vendor name
    char  model_name[_MAX_MNAME_LEN];   // Name of model eg. Intel_Pentium_Pro
    int family;                         // family of the processor, eg. Intel_Pentium_Pro is family 6 processor
    int model;                          // madel of processor, eg. Intel_Pentium_Pro is model 1 of family 6 processor
    int stepping;                       // Processor revision number
    int feature;                        // processor Feature ( same as return value).
    int checks;                         // what all bits are checked are set to one.
} _p_info;



// These are the bit flags that get set on calling cpuid
// with register eax set to 1
#define _MMX_FEATURE_BIT        0x00800000
#define _SSE_FEATURE_BIT        0x02000000
#define _SSE2_FEATURE_BIT        0x04000000

// This bit is set when cpuid is called with
// register set to 80000001h (only applicable to AMD)
#define _3DNOW_FEATURE_BIT      0x80000000

// LS3DF 0x1006ad40
int IsCPUID()
{
    __try {
        _asm
        {
            xor eax, eax
            cpuid
        }
    } __except ( EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    return 1;
}


/***
*
* void map_mname(int, int, const char *, char *) maps family and model to processor name
*
****************************************************/


// LS3DF 0x1006adc0
void map_mname( int family, int model, const char * v_name, char *m_name)
{
    if (!strncmp("AuthenticAMD", v_name, 12))
    {
        switch (family) // extract family code
        {
        case 4: // Am486/AM5x86
            strcpy (m_name,"AMD Am486");
            break;

        case 5: // K6
            switch (model) // extract model code
            {
            case 0:
            case 1:
            case 2:
            case 3:
                strcpy (m_name,"AMD K5");
                break;
            case 4:
                break;  // Not really used
            case 5:
                break;  // Not really used
            case 6:
            case 7:
                strcpy (m_name,"AMD K6");
                break;
            case 8:
                strcpy (m_name,"AMD K6-2");
                break;
            case 9:
            case 10:
            case 11:
            case 12:
            case 13:
            case 14:
            case 15:
                strcpy (m_name,"AMD K6-3");
                break;
            default:
                strcpy (m_name, "Unknown");
            }
            break;

        case 6: // Athlon
            switch(model)  // No model numbers are currently defined
            {
            case 1:
            default:
                strcpy (m_name,"AMD ATHLON");
            }
            break;
        }
    } else if ( !strncmp("GenuineIntel", v_name, 12))
    {
        switch (family) // extract family code
        {
        case 4:
            switch (model) // extract model code
            {
            case 0:
            case 1:
                strcpy (m_name,"INTEL 486DX");
                break;
            case 2:
                strcpy (m_name,"INTEL 486SX");
                break;
            case 3:
                strcpy (m_name,"INTEL 486DX2");
                break;
            case 4:
                strcpy (m_name,"INTEL 486SL");
                break;
            case 5:
                strcpy (m_name,"INTEL 486SX2");
                break;
            case 7:
                strcpy (m_name,"INTEL 486DX2E");
                break;
            case 8:
                strcpy (m_name,"INTEL 486DX4");
                break;
            default:
                strcpy (m_name, "Unknown");
            }
            break;
        case 5:
            switch (model) // extract model code
            {
            case 1:
            case 2:
            case 3:
                strcpy (m_name,"INTEL Pentium");
                break;
            case 4:
                strcpy (m_name,"INTEL Pentium-MMX");
                break;
            default:
                strcpy (m_name, "Unknown");
            }
            break;
        case 6:
            switch (model) // extract model code
            {
            case 1:
                strcpy (m_name,"INTEL Pentium-Pro");
                break;
            case 3:
                strcpy (m_name,"INTEL Pentium-II"); break;
            case 5:
                strcpy (m_name,"INTEL Pentium-II");
                break;  // actual differentiation depends on cache settings
            case 6:
                strcpy (m_name,"INTEL Celeron");
                break;
            case 7:
                strcpy (m_name,"INTEL Pentium-III");
                break;  // actual differentiation depends on cache settings
            default:
                strcpy (m_name, "Unknown");
            }
            break;
        }
    } else if ( !strncmp("CyrixInstead", v_name,12))
    {
        strcpy (m_name,"Unknown");
    } else if ( !strncmp("CentaurHauls", v_name,12))
    {
        strcpy (m_name,"Unknown");
    } else
    {
        strcpy (m_name, "Unknown");
    }

}


/***
*
* int _cpuid (_p_info *pinfo)
*
* Entry:
*
*   pinfo: pointer to _p_info.
*
* Exit:
*
*   Returns int with capablity bit set even if pinfo = NULL
*
****************************************************/


// LS3DF 0x1006b2a0
int _cpuid (_p_info *pinfo)
{

    DWORD dwStandard = 0;
    DWORD dwFeature = 0;
    DWORD dwMax = 0;
    DWORD dwExt = 0;
    int feature = 0;
    union
    {
        char cBuf[12+1];
        struct
        {
            DWORD dw0;
            DWORD dw1;
            DWORD dw2;
        };
    } Ident;

    if (!IsCPUID())
    {
        return 0;
    }

    _asm
    {
        push ebx
        push ecx
        push edx

        // get the vendor string
        xor eax,eax
        cpuid
        mov dwMax,eax
        mov Ident.dw0,ebx
        mov Ident.dw1,edx
        mov Ident.dw2,ecx

        // get the Standard bits
        mov eax,1
        cpuid
        mov dwStandard,eax
        mov dwFeature,edx

        // get AMD-specials
        mov eax,80000000h
        cpuid
        cmp eax,80000000h
        jc notamd
        mov eax,80000001h
        cpuid
        mov dwExt,edx

notamd:
        pop ecx
        pop ebx
        pop edx
    }

    if (dwFeature & _MMX_FEATURE_BIT)
    {
        feature |= _CPU_FEATURE_MMX;
    }
    if (dwExt & _3DNOW_FEATURE_BIT)
    {
        feature |= _CPU_FEATURE_3DNOW;
    }
    if (dwFeature & _SSE_FEATURE_BIT)
    {
        feature |= _CPU_FEATURE_SSE;
    }
    if (dwFeature & _SSE2_FEATURE_BIT)
    {
        feature |= _CPU_FEATURE_SSE2;
    }
    if (pinfo)
    {
        memset(pinfo, 0, sizeof(_p_info));
        pinfo->feature = feature;
        pinfo->family = (dwStandard >> 8)&0xF;  // retriving family
        pinfo->model = (dwStandard >> 4)&0xF;   // retriving model
        pinfo->stepping = (dwStandard) & 0xF;   // retriving stepping
        Ident.cBuf[12] = 0;
        strcpy(pinfo->v_name, Ident.cBuf);
        map_mname(pinfo->family, pinfo->model, pinfo->v_name, pinfo->model_name);
        pinfo->checks = _CPU_FEATURE_MMX |
                        _CPU_FEATURE_SSE |
                        _CPU_FEATURE_SSE2 |
                        _CPU_FEATURE_3DNOW;
    }
   return feature;
}


/***
*
* DWORD GetCpuSpeed() - added by the engine, not in the sample
*
* Exit:
*
*   Returns the CPU clock in MHz, measured with rdtsc over 1 second.
*
****************************************************/


// LS3DF 0x1006b3b0
DWORD GetCpuSpeed()
{
    DWORD tsc_begin = 0, tsc_end = 0;
    DWORD time_begin, time_start;

                              //wait for the start of a new timer tick
    time_begin = timeGetTime();
    while((int)((time_start = timeGetTime()) - time_begin) <= 1);

    _asm
    {
        xor eax, eax
        xor ebx, ebx
        xor ecx, ecx
        xor edx, edx
        cpuid
        rdtsc
        mov tsc_begin, eax
    }
    while((int)(timeGetTime() - time_start) <= 1000);
    _asm
    {
        xor eax, eax
        xor ebx, ebx
        xor ecx, ecx
        xor edx, edx
        cpuid
        rdtsc
        mov tsc_end, eax
    }
    return (tsc_end - tsc_begin) / 1000000;
}
