# Creates the build toolchain in Toolchain\:
#   VC6      Visual C++ 6.0 Enterprise (CD1) + SP5 + Processor Pack (the engine)
#   VC6-SP5  the same without the Processor Pack (strmbase.lib)
#   VC6-Link VC6's link.exe (unchanged) with the qsort of VC6 SP5's msvcrt.dll (links LS3DF.dll)
#   VC6-SP3  Visual C++ 6.0 (CD1) + SP3 compiler files, only VC98\Bin (s3tc.lib)
#   VC6-SP4  Visual C++ 6.0 (CD1) + SP4 compiler files, only VC98\Bin (eaxguid.lib)
#   VC7      Visual Studio .NET 2002 link 7.00.9466, only the tools (binkw32.lib)
#   DXSDK    DirectX 8.1 SDK: Include, Lib, DirectShow BaseClasses source
# Downloads the original files from the Internet Archive (if missing) and checks their SHA-256. Nothing is installed
# into Windows and no installer is run: files are copied from the ISO and unpacked from the CAB/ZIP archives.
param(
    [string]$Downloads = (Join-Path $PSScriptRoot '..\Toolchain\downloads')   # <item>\<file>, as on archive.org
)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$root = Split-Path $PSScriptRoot -Parent
$toolchain = Join-Path $root 'Toolchain'
$extracted = Join-Path $toolchain 'extracted'
$vc6 = Join-Path $toolchain 'VC6'
$vc6sp5 = Join-Path $toolchain 'VC6-SP5\VC98\Bin'
$vc6sp3 = Join-Path $toolchain 'VC6-SP3\VC98\Bin'
$vc6sp4 = Join-Path $toolchain 'VC6-SP4\VC98\Bin'
$vc7 = Join-Path $toolchain 'VC7'
$dxsdk = Join-Path $toolchain 'DXSDK'

# 1. Downloads (Path = folder inside the item). VS6 SP3 comes from a TechNet disc (August 1999), downloaded whole:
#    archive.org's extraction of single files from inside the ISO fails (503).
$files = @(
    @{ Item = 'en_vs6_ent'; Name = 'en_vs6_ent_cd1.iso'; Sha256 = 'd38250b86c3bef0d8123cade40abd1728a776e22e9633683c3e311a913ae0347' },
    @{ Item = 'vs6sp5'; Name = 'vs6sp5.exe'; Sha256 = '10a834041223ad21181c0e87c0a90930d976498556af2e8f959a044101e6a604' },
    @{ Item = 'vcpp5'; Name = 'vcpp5.exe'; Sha256 = '96817df1bb0cb58e5b1d0fbcc5b993a63548182add1fbff66365401203ecfb6c' },
    @{ Item = 'dx81sdk_full'; Name = 'dx81sdk_full.exe'; Sha256 = '73f6791e0ae7f8a1d74f71d8ebe517a79c0cbf03fd344424696fd7a3816d2d02' },
    @{ Item = 'ms-technet-tnsb9908'; Name = 'TNSB9908.iso'; Sha256 = 'f3eefbd0b7d7958a44ef63c2bb28bcf75ef8d5adcd2e65082f54fb399004a928' },
    @{ Item = 'X05-86594'; Name = '2000-08_X05-86594_X05-86829_vs6sp4.7z'; Sha256 = 'd67c8795c59fcbf0d67c468cb747bc28a9f15cb88a532896c1449e1e6da7251a' },
    @{ Item = 'en_vs.net_2002_pro'; Path = 'cd1/'; Name = 'VSPROD1.iso'; Sha256 = '69c8ccb5a382bd79cd2ea21969094b1992be876d27a1839d2e68fd8038666587' }
)
foreach ($file in $files) {
    $path = Join-Path $Downloads "$($file.Item)\$($file.Name)"
    if (-not (Test-Path $path)) {
        New-Item -ItemType Directory -Force (Split-Path $path) | Out-Null
        Write-Host "Downloading $($file.Name)"
        Invoke-WebRequest "https://archive.org/download/$($file.Item)/$($file.Path)$($file.Name)" -OutFile $path `
            -MaximumRetryCount 10 -RetryIntervalSec 60
    }
    if ((Get-FileHash $path -Algorithm SHA256).Hash -ne $file.Sha256) {
        throw "SHA-256 of $path is wrong"
    }
}
$iso = Join-Path $Downloads 'en_vs6_ent\en_vs6_ent_cd1.iso'

# 2. VS6 Enterprise CD1: VC98\Bin, Include, Lib + Common\MSDev98\Bin (mspdb60.dll, rc.exe).
#    pwsh 7 can fail to mount ISOs, so Windows PowerShell 5.1 does it.
$drive = powershell.exe -NoProfile -Command "(Mount-DiskImage -ImagePath '$iso' -PassThru | Get-Volume).DriveLetter"
try {
    New-Item -ItemType Directory -Force "$vc6\VC98", "$vc6\Common\MSDev98\Bin" | Out-Null
    foreach ($folder in 'Bin', 'Include', 'Lib') {
        Copy-Item -Recurse -Force "${drive}:\VC98\$folder" "$vc6\VC98\$folder"
    }
    Get-ChildItem "${drive}:\COMMON\MSDEV98\BIN" -File | Copy-Item -Destination "$vc6\Common\MSDev98\Bin" -Force
} finally {
    powershell.exe -NoProfile -Command "Dismount-DiskImage -ImagePath '$iso'" | Out-Null
}
# The CD stores some C++ library headers under 8.3 names; the VC6 installer renames them.
$longNames = @{ 'ALGRITHM' = 'algorithm'; 'FCTIONAL' = 'functional'; 'STDXCEPT' = 'stdexcept';
    'STREAMBF' = 'streambuf'; 'STRSTREM' = 'strstream'; 'XCEPTION' = 'exception' }
foreach ($short in $longNames.Keys) {
    Rename-Item "$vc6\VC98\Include\$short" $longNames[$short]
}
# The CD tools are the base of VC6-SP3 (SP3 has no cl.exe of its own) and VC6-SP4.
New-Item -ItemType Directory -Force $vc6sp3, $vc6sp4 | Out-Null
Copy-Item "$vc6\VC98\Bin\*" $vc6sp3 -Force
Copy-Item "$vc6\VC98\Bin\*" $vc6sp4 -Force

# 3. SP5 and Processor Pack: cut the CAB out of the IExpress installers and unpack it.
$carve = @"
import struct, sys
data = open(sys.argv[1], 'rb').read()
start = data.find(b'MSCF\0\0\0\0')
open(sys.argv[2], 'wb').write(data[start:start + struct.unpack_from('<I', data, start + 8)[0]])
"@
New-Item -ItemType Directory -Force "$extracted\sp5", "$extracted\sp5files", "$extracted\pp" | Out-Null
python -I -c $carve (Join-Path $Downloads 'vs6sp5\vs6sp5.exe') "$extracted\sp5.cab"
python -I -c $carve (Join-Path $Downloads 'vcpp5\vcpp5.exe') "$extracted\pp.cab"
expand.exe -F:* "$extracted\sp5.cab" "$extracted\sp5" | Out-Null
expand.exe -F:* "$extracted\pp.cab" "$extracted\pp" | Out-Null
# VS6sp51..10.cab is one spanned set; only extrac32 /A follows the chain.
Start-Process extrac32.exe -ArgumentList '/Y', '/E', '/A', '/L', "`"$extracted\sp5files`"", "`"$extracted\sp5\VS6sp51.cab`"" `
    -Wait -NoNewWindow -RedirectStandardOutput "$extracted\extrac32.log"

# 4. SP5 over the CD files.
foreach ($folder in 'bin', 'include', 'lib') {
    Copy-Item -Force -Recurse "$extracted\sp5files\vc98\$folder\*" "$vc6\VC98\$folder\"
}
Get-ChildItem "$extracted\sp5files\common\msdev98\bin" -File | Copy-Item -Destination "$vc6\Common\MSDev98\Bin" -Force

# 5. VC6 SP5 without Processor Pack: same tools, SP5's own back-end c2.dll 12.00.8966 (in SP5 as msvcep.dll).
New-Item -ItemType Directory -Force $vc6sp5 | Out-Null
Copy-Item "$vc6\VC98\Bin\*" $vc6sp5 -Force
Copy-Item "$extracted\sp5files\os\system\msvcep.dll" "$vc6sp5\c2.dll" -Force

# 6. Processor Pack over SP5 (same as its vcpp.inf).
foreach ($file in 'c2.dll', 'ml.exe', 'ml.err', 'h2inc.exe', 'h2inc.err') {
    Copy-Item -Force "$extracted\pp\$file" "$vc6\VC98\Bin\$file"
}
foreach ($file in 'dvec.h', 'fpieee.h', 'fvec.h', 'ivec.h', 'malloc.h', 'mm3dnow.h', 'mmintrin.h') {
    Copy-Item -Force "$extracted\pp\$file" "$vc6\VC98\Include\$file"
}
Copy-Item -Force "$extracted\pp\emmint_1.h" "$vc6\VC98\Include\emmintrin.h"
Copy-Item -Force "$extracted\pp\xmmint_1.h" "$vc6\VC98\Include\xmmintrin.h"
New-Item -ItemType Directory -Force "$vc6\VC98\Samples\CPUID" | Out-Null
foreach ($file in 'main.c', 'cpuid.c', 'cpuid.h') {
    Copy-Item -Force "$extracted\pp\$file" "$vc6\VC98\Samples\CPUID\$file"
}
# VC6-Link: link.exe sorts with msvcrt's qsort; LS3DF was linked with the old algorithm, which orders equal keys
# differently than today's (folding survivors, import tables). msvcrt.dll is a known DLL, only a redirection
# (manifest) changes it, and then for the whole process: Windows' DLLs need functions SP5's msvcrt.dll does not have.
# So the redirected msvcrt.dll only forwards: qsort to SP5's, everything else to a copy of the system's.
$vc6link = Join-Path $toolchain 'VC6-Link'
New-Item -ItemType Directory -Force $vc6link | Out-Null
Copy-Item -Force "$vc6\VC98\Bin\link.exe", "$vc6\VC98\Bin\cvtres.exe" $vc6link
Copy-Item -Force "$extracted\sp5files\os\system\msvcrt.dll" "$vc6link\msvcr6.dll"
Copy-Item -Force "$env:SystemRoot\SysWOW64\msvcrt.dll" "$vc6link\msvcrts.dll"
$savedPath = $env:PATH
$env:PATH = "$vc6\VC98\Bin;$vc6\Common\MSDev98\Bin;$env:PATH"
$exports = dumpbin.exe /exports "$vc6link\msvcrts.dll" | Select-String '^\s+\d+\s+[0-9A-F]+\s+[0-9A-F]{8}\s+(\S+)' |
    ForEach-Object { $_.Matches[0].Groups[1].Value }
@('LIBRARY msvcrt', 'EXPORTS') + ($exports | ForEach-Object { "$_=$($_ -eq 'qsort' ? 'msvcr6' : 'msvcrts').$_" }) |
    Set-Content -Encoding ascii "$vc6link\msvcrt.def"
& link.exe /nologo /dll /noentry /nodefaultlib /machine:I386 "/def:$vc6link\msvcrt.def" "/out:$vc6link\msvcrt.dll" | Out-Null
if ($LASTEXITCODE) { throw 'msvcrt.dll failed' }
$env:PATH = $savedPath
Remove-Item "$vc6link\msvcrt.def", "$vc6link\msvcrt.lib", "$vc6link\msvcrt.exp"
@'
<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
  <file name="msvcrt.dll"/>
</assembly>
'@ | Set-Content -Encoding ascii "$vc6link\link.exe.manifest"

# 7. VC6 SP3 over the CD tools. Part 1 has the back-end c2.dll 12.00.8447 as msvcep.dll (like SP5); part 5 is
#    cabinet 4 of a spanned set (each part's CAB has the name of the part after it) with c1.dll, c1xx.dll
#    (12.00.8472), link.exe and cvtres.exe; extrac32 without /A extracts the files that are whole in it.
#    Only parts 1 and 5 of the 10 on the disc are needed.
New-Item -ItemType Directory -Force "$extracted\sp3", "$extracted\sp3files" | Out-Null
$iso3 = Join-Path $Downloads 'ms-technet-tnsb9908\TNSB9908.iso'
$drive = powershell.exe -NoProfile -Command "(Mount-DiskImage -ImagePath '$iso3' -PassThru | Get-Volume).DriveLetter"
try {
    Copy-Item "${drive}:\VSTUDIO\SP3\VS6SP3_1.EXE", "${drive}:\VSTUDIO\SP3\VS6SP3_5.EXE" $extracted
    Get-ChildItem "$extracted\VS6SP3_*.EXE" | ForEach-Object { $_.IsReadOnly = $false }
} finally {
    powershell.exe -NoProfile -Command "Dismount-DiskImage -ImagePath '$iso3'" | Out-Null
}
python -I -c $carve "$extracted\VS6SP3_1.EXE" "$extracted\sp3_1.cab"
expand.exe -F:msvcep.dll "$extracted\sp3_1.cab" "$extracted\sp3" | Out-Null
python -I -c $carve "$extracted\VS6SP3_5.EXE" "$extracted\sp3_5.cab"
New-Item -ItemType Directory -Force "$extracted\sp3_5" | Out-Null
expand.exe -F:* "$extracted\sp3_5.cab" "$extracted\sp3_5" | Out-Null
Copy-Item (Get-ChildItem "$extracted\sp3_5\*.cab").FullName "$extracted\sp3\Vs6sp3_4.cab"
Start-Process extrac32.exe -ArgumentList '/Y', '/E', '/L', "`"$extracted\sp3files`"", "`"$extracted\sp3\Vs6sp3_4.cab`"" `
    -Wait -NoNewWindow -RedirectStandardOutput "$extracted\extrac32_sp3.log"
foreach ($file in 'c1.dll', 'c1xx.dll', 'link.exe', 'cvtres.exe') {
    Copy-Item -Force "$extracted\sp3files\vc98\bin\$file" "$vc6sp3\$file"
}
Copy-Item -Force "$extracted\sp3\msvcep.dll" "$vc6sp3\c2.dll"

# 8. VC6 SP4 over the CD tools: cl.exe 12.00.8804, c1.dll and c1xx.dll 12.00.8867, back-end c2.dll 12.00.8799
#    (as msvcep.dll, like SP3 and SP5). The 7z holds an MDF image with raw 2448-byte sectors (Mode 1); its
#    2048 data bytes per sector make a normal ISO.
$sp4 = '2000-08_X05-86594_X05-86829_vs6sp4'
tar -xf (Join-Path $Downloads "X05-86594\$sp4.7z") -C $extracted "$sp4/image/vs6sp4.mdf"
if ($LASTEXITCODE) { throw 'SP4 extraction failed' }
$iso4 = "$extracted\vs6sp4.iso"
python -I -c @"
import sys
with open(sys.argv[1], 'rb') as src, open(sys.argv[2], 'wb') as dst:
    while True:
        sector = src.read(2448)
        if len(sector) < 2448:
            break
        dst.write(sector[16:16 + 2048])
"@ "$extracted\$sp4\image\vs6sp4.mdf" $iso4
$drive = powershell.exe -NoProfile -Command "(Mount-DiskImage -ImagePath '$iso4' -PassThru | Get-Volume).DriveLetter"
try {
    foreach ($file in 'cl.exe', 'c1.dll', 'c1xx.dll') {
        Copy-Item -Force "${drive}:\enu\vc98\bin\$file" "$vc6sp4\$file"
    }
    Copy-Item -Force "${drive}:\enu\os\system\msvcep.dll" "$vc6sp4\c2.dll"
} finally {
    powershell.exe -NoProfile -Command "Dismount-DiskImage -ImagePath '$iso4'" | Out-Null
}
Get-ChildItem -Recurse $vc6, (Split-Path (Split-Path $vc6sp5)), (Split-Path (Split-Path $vc6sp3)),
    (Split-Path (Split-Path $vc6sp4)) -File | ForEach-Object { $_.IsReadOnly = $false }

# 9. VS .NET 2002 CD1: link.exe (used as link /lib) and the DLLs it needs; the files are not packed.
$iso7 = Join-Path $Downloads 'en_vs.net_2002_pro\VSPROD1.iso'
$drive = powershell.exe -NoProfile -Command "(Mount-DiskImage -ImagePath '$iso7' -PassThru | Get-Volume).DriveLetter"
try {
    New-Item -ItemType Directory -Force $vc7 | Out-Null
    $vs7 = "${drive}:\Program Files\Microsoft Visual Studio .NET"
    Copy-Item -Force "$vs7\Vc7\bin\link.exe", "$vs7\Common7\IDE\mspdb70.dll",
        "$vs7\Common7\IDE\msobj10.dll", "${drive}:\msvcr70.dll" $vc7
} finally {
    powershell.exe -NoProfile -Command "Dismount-DiskImage -ImagePath '$iso7'" | Out-Null
}
Get-ChildItem $vc7 -File | ForEach-Object { $_.IsReadOnly = $false }

# 10. DirectX 8.1 SDK: the installer is a WinZip self-extractor; take include, lib and the DirectShow BaseClasses.
python -I -c @"
import os, sys, zipfile
archive = zipfile.ZipFile(sys.argv[1])
for info in archive.infolist():
    name = info.filename.replace('\\', '/')
    for prefix, folder in (('DXF/DXSDK/include/', 'Include'), ('DXF/DXSDK/lib/', 'Lib'),
                           ('DXF/DXSDK/samples/Multimedia/DirectShow/BaseClasses/', 'Samples/BaseClasses')):
        if name.startswith(prefix) and not name.endswith('/'):
            parts = name[len(prefix):].split('/')
            assert '..' not in parts
            target = os.path.join(sys.argv[2], folder, *parts)
            os.makedirs(os.path.dirname(target), exist_ok=True)
            open(target, 'wb').write(archive.read(info))
"@ (Join-Path $Downloads 'dx81sdk_full\dx81sdk_full.exe') $dxsdk

Remove-Item -Recurse -Force $extracted
Write-Host "Toolchain ready in $toolchain"
