# LS3DF reimplementation

Some day I may write a readme that is not AI slopped (which a person has to read 5 times to even understand what it's trying to say).
A proper readme, with documentation, the process, why some things are as they are, etc. But today is not the day.

Byte identical AI slopped-out (although I started this project a few years back in but reimplemented only a few % of functions and not even byte-identical)
reimplementation of LS3D (**F**inal) engine from Mafia: The City of Lost Heaven. It matches version 1.2 of the game/engine - it's the same version as is currently on Steam and in the official 1.2 patch for the CD version of the game.
It currently still contains some weird padding in order to produce byte identical output, unknown names, and is missing some header only methods/functions that seem to be in the original.
Also, inline assembly does not always have another path, which will block the porting progress in the future.
It is also still missing documentation to some bugs in the original code before I forced Claude to do that.

### Goal
The goal is to have byte identical artifact while having the "prettiest" (not terrible) code as possible. 
This will allow in the end the game to more easily be ported to other architectures and OSses, and overall preserve the game better.

It seems like the original engine used a lot of C casts and `goto`s as seen in the [continuation](https://www.mobygames.com/company/4067/lonely-cat-games-sro/) of the LS3D 
engine - [Insanity3D](https://github.com/mice777/Insanity3D). But it seems like MSVC (VC6) lowers some of higher level control flow constructs
into code that is the same as when written with `goto`s. 
That means it's possible to have "prettier" code than the original while still maintaining byte identical output to the original.

### Building
You need to get [S3TC](https://github.com/NejakejTomas/S3TC) - either by cloning with `--recurse-submodules`, or by by downloading and extracting the zip.
Then run `tools\setup_toolchain.ps1` once, and `build.ps1` to build

Or just use Visual Studio - backup original LS3DF.dll, open VS, right click on LS3DF in Solution Explorer, select Properties.
Select Game in Common Properties, and set Game Folder. Save, close the properties, and hit F5.

### Insanity3D
Insanity is under Apache 2.0 license, and while it was not used as a source, it was used as a code style reference so a
copy of the license is in [Insanity3D-LICENSE](THIRD-PARTY-NOTICES/Insanity3D-LICENSE).