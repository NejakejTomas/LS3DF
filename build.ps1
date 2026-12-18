# Builds Release\LS3DF.dll with Visual C++ 6.0 SP5 + Processor Pack (toolchain: tools\setup_toolchain.ps1).
#
# The original binary contains __FILE__ strings like "C:\MyProjects\engine8\IGraph\IGraph.cpp" and __LINE__ values.
# The sources set them with #line, each inside #ifndef NO_LINE_DIRECTIVES. -DebugInfo defines NO_LINE_DIRECTIVES:
# #line breaks the line numbers and source paths in the debugger (the messages then differ from LS3DF).
# __DATE__ ("Jun 24 2003") is written as a literal in the source; the PE timestamp is patched after linking.
#
#   .\build.ps1                  compile + link everything listed in sources.txt
#   .\build.ps1 -CompileOnly     compile only (no link)
#   .\build.ps1 -DebugInfo       Debug\LS3DF.dll + LS3DF.pdb for debugging in current Visual Studio; same code,
#                                but linked differently (not byte-identical)
param(
    [string]$VisualStudio = (Join-Path $PSScriptRoot 'Toolchain\VC6'),     # VC6 root (contains VC98 and Common)
    [string]$VisualStudioSp5 = (Join-Path $PSScriptRoot 'Toolchain\VC6-SP5'), # VC6 SP5 without Processor Pack
    [string]$VisualStudioSp3 = (Join-Path $PSScriptRoot 'Toolchain\VC6-SP3'), # VC6 SP3 compiler (only VC98\Bin)
    [string]$VisualStudioSp4 = (Join-Path $PSScriptRoot 'Toolchain\VC6-SP4'), # VC6 SP4 compiler (only VC98\Bin)
    [string]$VisualStudio7 =(Join-Path $PSScriptRoot 'Toolchain\VC7'),     # VS .NET 2002 link (binkw32.lib)
    [string]$DxSdk =(Join-Path $PSScriptRoot 'Toolchain\DXSDK'),          # DirectX 8.1 SDK
    [switch]$CompileOnly,
    [switch]$DebugInfo
)
$ErrorActionPreference = 'Stop'

$output = Join-Path $PSScriptRoot $(if ($DebugInfo) { 'Debug' } else { 'Release' })
$s3tc = "$output\s3tc.lib"
$eaxguid = "$output\eaxguid.lib"

# VC6 AppWizard "Win32 DLL" Release defaults + LS3D_FINAL + /G6 + /Gr. /G6 (and no /Z7, /Zi) is confirmed by the
# S_COMPILE2 record in LS3D (cpu=6, flags=0x201); /Gr (__fastcall by default) by LS3D's mangled names (free and
# static functions are __fastcall, even std::copy). /W3 and the /D defines are a guess.
# /Ob2 (inline any small function, not only the ones marked inline): LS3DF inlines non-inline functions of the same
# file, and its dynamic initializers are single functions (docs/codegen.md, "Inlining").
# BaseClasses: IShow.cpp includes streams.h (DirectShow).
$compileFlags = @('/nologo', '/MT', '/W3', '/GX', '/O2', '/Ob2', '/G6', '/Gr', '/I', $PSScriptRoot, '/I', "$DxSdk\Samples\BaseClasses",
    '/D', 'WIN32', '/D', 'NDEBUG', '/D', '_WINDOWS', '/D', '_MBCS', '/D', '_USRDLL', '/D', 'LS3D_FINAL', '/D', 'LS3D_EXPORTS', '/c')
# /MAP: function addresses for tools/size_diff.py (doesn't change the DLL).
$linkFlags = @('/nologo', '/dll', '/machine:I386', "/MAP:$output\LS3DF.map")
$linker = Join-Path $PSScriptRoot 'Toolchain\VC6-Link\link.exe'   # link.exe with the qsort of 2003 (setup_toolchain.ps1)
if ($DebugInfo) {
    # Current Visual Studio can't read VC6's PDB (NB10, PDB 2.0), so the objects (VC6, /Z7: same code as without
    # it) are linked with the newest installed linker (PDB 7.0). The code layout differs from the normal build.
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vsPath = & $vswhere -latest -prerelease -products * -property installationPath
    $linker = Get-ChildItem "$vsPath\VC\Tools\MSVC\*\bin\Hostx64\x86\link.exe" |
        Sort-Object { [version]$_.Directory.Parent.Parent.Parent.Name } | Select-Object -Last 1
    if (-not $linker) { throw "no current Visual Studio linker found (needed for -DebugInfo)" }
    $compileFlags += '/Z7', '/D', 'NO_LINE_DIRECTIVES'
    $linkFlags = @('/nologo', '/dll', '/machine:X86', '/DEBUG', "/PDB:$output\LS3DF.pdb",
        '/OPT:REF', '/INCREMENTAL:NO', '/BASE:0x10000000', '/DYNAMICBASE:NO', '/NXCOMPAT:NO', '/SAFESEH:NO')
}
# LS3D's link line, minus the libraries LS3DF does not use, with winmm.lib before vorbisfile.lib (LS3DF's import
# order), and eaxguid.lib and strmbase.lib before winmm.lib (LS3DF's place of the GUIDs and of the WINMM name
# strings, Rich header order). eax.lib and eaxac3.lib (between vorbisfile.lib and strmbase.lib in LS3D's link) add
# nothing to LS3DF: no import, no code. binkw32.lib and rw_data.lib are not here: IShow.cpp and IGraph.cpp pull them
# in with #pragma comment(lib) (LS3DF's Rich header, import order and place of the import thunks;
# docs/toolchain.md); the linker finds them through LIB.
$libraries = @('kernel32.lib', 'user32.lib', 'gdi32.lib', 'winspool.lib', 'comdlg32.lib', 'advapi32.lib',
    'shell32.lib', 'ole32.lib', 'oleaut32.lib', 'uuid.lib', 'odbc32.lib', 'odbccp32.lib',
    'd3d8.lib', 'Dxerr8.lib', 'DInput8.lib', 'dxguid.lib', $s3tc, 'dsound.lib', $eaxguid,
    "$output\strmbase.lib", 'winmm.lib', "$output\imports\vorbisfile.lib")

$env:PATH = "$VisualStudio\VC98\Bin;$VisualStudio\Common\MSDev98\Bin;$env:PATH"
$env:INCLUDE = "$DxSdk\Include;$VisualStudio\VC98\Include"
$env:LIB = "$DxSdk\Lib;$VisualStudio\VC98\Lib;$output\imports"

if (-not (Test-Path "$VisualStudio\VC98\Bin\cl.exe")) {
    throw "VC6 not found in '$VisualStudio'. Run tools\setup_toolchain.ps1 or pass -VisualStudio <path>."
}
New-Item -ItemType Directory -Force $output | Out-Null

# strmbase.lib = DirectX 8.1 SDK DirectShow BaseClasses, built like the SDK's baseclasses.dsp (Release), but with
# VC6 SP5 without Processor Pack (c2 8966), as in LS3DF's Rich header.
# /Gi and /FD from the .dsp are left out: they don't change the generated code. The .dsp's pch (/Yc"streams.h" on
# dllentry.cpp, /Yu"streams.h" on the others) gives LS3DF's order of the inline copies in the objects.
$strmbase = "$output\strmbase.lib"
if (-not (Test-Path $strmbase)) {
    $baseClasses = "$DxSdk\Samples\BaseClasses"
    $strmbaseObjects = Join-Path $output 'strmbase'
    New-Item -ItemType Directory -Force $strmbaseObjects | Out-Null
    $savedPath = $env:PATH
    $env:PATH = "$VisualStudioSp5\VC98\Bin;$env:PATH"
    try {
        $files = Select-String "$baseClasses\baseclasses.dsp" -Pattern '^SOURCE=\.\\(\w+\.cpp)$' |
            ForEach-Object { $_.Matches[0].Groups[1].Value }
        $strmbaseObjectList = @()
        $strmbasePch = "$strmbaseObjects\baseclasses.pch"
        foreach ($file in @('dllentry.cpp') + @($files | Where-Object { $_ -ne 'dllentry.cpp' })) {
            $object = "$strmbaseObjects\" + [IO.Path]::ChangeExtension($file, '.obj')
            $pch = if ($file -eq 'dllentry.cpp') { '/Ycstreams.h' } else { '/Yustreams.h' }
            & cl.exe /nologo /MT /W3 /GX /O2 /I $baseClasses /D NDEBUG /D WIN32 /D _MBCS /D _LIB /D _WIN32_DCOM `
                /D WINVER=0x400 $pch "/Fp$strmbasePch" /c "/Fo$object" "$baseClasses\$file" | Out-Null
            if ($LASTEXITCODE) { throw "strmbase compile failed: $file" }
        }
        foreach ($file in $files) { $strmbaseObjectList += "$strmbaseObjects\" + [IO.Path]::ChangeExtension($file, '.obj') }
        & link.exe /lib /nologo /nodefaultlib "/out:$strmbase" @strmbaseObjectList "$DxSdk\Lib\strmiids.lib"
        if ($LASTEXITCODE) { throw 'strmbase lib failed' }
    } finally {
        $env:PATH = $savedPath
    }
}

# s3tc.lib = S3 texture compression (S3 Inc.), decompiled. It was built apart from the engine: C, with VC6 SP3
# (LS3DF's Rich header: 2 C objects of build 8447 = our @comp.id with VC6-SP3), /O2.
$s3tcObjects = @()
$savedPath = $env:PATH
$env:PATH = "$VisualStudioSp3\VC98\Bin;$env:PATH"
try {
    foreach ($source in @('s3tc\s3_intrf.c', 's3tc\S3_quant.c')) {
        $object = Join-Path $output ([IO.Path]::GetFileNameWithoutExtension($source) + '.obj')
        & cl.exe /nologo /MT /W3 /O2 /c "/Fo$object" (Join-Path $PSScriptRoot $source)
        if ($LASTEXITCODE) { throw "compile failed: $source" }
        $s3tcObjects += $object
    }
} finally {
    $env:PATH = $savedPath
}
& link.exe /lib /nologo "/out:$s3tc" @s3tcObjects
if ($LASTEXITCODE) { throw 's3tc lib failed' }

# eaxguid.lib = the GUIDs of Creative's EAX 3.0 SDK (data only). LS3DF's Rich header: one C++ object of build
# 8799 = VC6 SP4's c2.dll, so it is compiled as C++ (/TP) with VC6-SP4.
$eaxguidObject = "$output\eaxguid.obj"
$savedPath = $env:PATH
$env:PATH = "$VisualStudioSp4\VC98\Bin;$env:PATH"
try {
    & cl.exe /nologo /MT /W3 /O2 /TP /I $PSScriptRoot /c "/Fo$eaxguidObject" (Join-Path $PSScriptRoot 'eax\eaxguid.c')
    if ($LASTEXITCODE) { throw 'compile failed: eax\eaxguid.c' }
} finally {
    $env:PATH = $savedPath
}
& link.exe /lib /nologo "/out:$eaxguid" $eaxguidObject
if ($LASTEXITCODE) { throw 'eaxguid lib failed' }

# Import libraries of the third-party DLLs, made from their export lists in lib\. LS3DF's Rich header shows the
# tools: rw_data.lib and vorbisfile.lib came from VC6 lib, binkw32.lib from VS .NET 2002 lib (Implib700 9466).
# The hint of an import is the index of its name in the sorted export list, so the lists keep all exports. rw_data
# and binkw32 export decorated names (_dtaOpen@8), which a .def file can't express: they come from an object file
# with /EXPORT directives.
$imports = Join-Path $output 'imports'
New-Item -ItemType Directory -Force $imports | Out-Null
foreach ($name in @('rw_data', 'binkw32')) {
    $object = "$imports\$name.obj"
    & cl.exe /nologo /Zl /c "/Fo$object" (Join-Path $PSScriptRoot "lib\$name.c")
    if ($LASTEXITCODE) { throw "compile failed: lib\$name.c" }
    $libLinker = if ($name -eq 'binkw32') { "$VisualStudio7\link.exe" } else { 'link.exe' }
    & $libLinker /lib /nologo /def "/name:$name.dll" "/out:$imports\$name.lib" $object
    if ($LASTEXITCODE) { throw "$name.lib failed" }
}
& link.exe /lib /nologo /machine:IX86 "/def:$PSScriptRoot\lib\vorbisfile.def" "/out:$imports\vorbisfile.lib"
if ($LASTEXITCODE) { throw 'vorbisfile.lib failed' }

$sources = Get-Content (Join-Path $PSScriptRoot 'sources.txt') | Where-Object { $_.Trim() -and -not $_.StartsWith('#') }
$objects = @()
$noPchSources = @('I3D\I3d_area.cpp', 'I3D\load4ds.cpp')
# A pch left from the last build would be used by the first files: mmgr.cpp (no #include) writes an empty one, which
# every later /YX compile uses and never replaces (= no pch). Start each build without one, as a full rebuild.
Remove-Item -LiteralPath "$output\LS3DF.pch" -ErrorAction SilentlyContinue
foreach ($source in $sources) {
    $object = Join-Path $output ([IO.Path]::GetFileNameWithoutExtension($source) + '.obj')
    # /YX (automatic precompiled header, a VC6 project default): changes the order in which the functions of a unit
    # are compiled, and with it the code of functions that pass addresses of locals to inline functions.
    # Files without a pch (a per-file project setting): LS3DF has their header initializers first, and the next
    # files still in the pch (any form in the source that keeps a file out of the pch empties it for the next ones).
    $pch = if ($noPchSources -contains $source) { @() } else { @('/YX', "/Fp$output\LS3DF.pch") }
    & cl.exe @compileFlags @pch "/Fo$object" (Join-Path $PSScriptRoot $source)
    if ($LASTEXITCODE) { throw "compile failed: $source" }
    $objects += $object
}
if ($CompileOnly) {
    return
}

# Resources (the original's were Release\LS3D.res); link.exe turns them into an object with cvtres.
$resources = "$output\LS3D.res"
& rc.exe /i $PSScriptRoot "/fo$resources" (Join-Path $PSScriptRoot 'LS3D.rc')
if ($LASTEXITCODE) { throw 'rc failed' }
$objects += $resources

& $linker @linkFlags "/out:$output\LS3DF.dll" @objects @libraries
if ($LASTEXITCODE) { throw 'link failed' }

if ($DebugInfo) {
    return                    # not byte-identical anyway: keep the link time
}
# VC6 link.exe always writes the current time; set the original one (2003-06-24 13:27:14 UTC).
$dll = "$output\LS3DF.dll"
$timestamp = [uint32]0x3ef851b2
$stream = [IO.File]::Open($dll, 'Open', 'ReadWrite')
try {
    $reader = New-Object IO.BinaryReader $stream
    $writer = New-Object IO.BinaryWriter $stream
    function Read-UInt32([long]$offset) { $stream.Position = $offset; $reader.ReadUInt32() }
    function Read-UInt16([long]$offset) { $stream.Position = $offset; $reader.ReadUInt16() }
    function Write-Timestamp([long]$offset) { $stream.Position = $offset; $writer.Write($timestamp); $writer.Flush() }

    $pe = Read-UInt32 0x3c
    $optional = $pe + 24
    if (Read-UInt32 ($optional + 64)) {
        throw 'PE checksum is set - it would need to be recomputed'
    }
    Write-Timestamp ($pe + 8)
    $exportRva = Read-UInt32 ($optional + 96)
    if ($exportRva) {
        $count = Read-UInt16 ($pe + 6)
        $table = $optional + (Read-UInt16 ($pe + 20))
        for ($i = 0; $i -lt $count; $i++) {
            $section = $table + $i * 40
            $virtualSize = Read-UInt32 ($section + 8)
            $address = Read-UInt32 ($section + 12)
            $rawSize = Read-UInt32 ($section + 16)
            $rawPointer = Read-UInt32 ($section + 20)
            if ($address -le $exportRva -and $exportRva -lt $address + [Math]::Max($virtualSize, $rawSize)) {
                Write-Timestamp ($exportRva - $address + $rawPointer + 4)
            }
        }
    }
}
finally {
    $stream.Dispose()
}
