# ciPlatformWin.c and mainWin.c

## 1. The names in a zip
The last 64 KB of the release's zip, by a range request to the download, which does not count against GitHub's hourly
allowance. The list of files is at a zip's end. Only the names at the top of its `x64` and `arm64` folders are wanted, and any other folder at its own top, as a Live script.

## 2. The version of a file
The Windows builds have no version resource, but each holds its version as text: `V1.2.0` in an application, `1.2.0` in a
plug-in. So the file is searched for text that is a version and nothing else. One with the `V` counts before one without (a
library inside may have a plain one), and `V0.0.1`, which the update check tests itself with, never does. A development build's
`V1.2.0-3-gabc` is found too, and is then "another build". Read once for each file, by its size and time.

## 3. The window
SynthLib's panel view is made for a host's window and is put in this one, as its VST3 wrapper does. A dragged edge keeps the
drawing's shape; a maximised window has it in the middle. The dialogs are the system's, through SynthLib, and need the version 6
common controls the manifest asks for.

## 4. Tested
2026-12-24, Windows 11 on ARM, both builds: the list, installing, updating an older plug-in, a plug-in for both machines, the
Start menu, removing, and removing one that is in use, all under `SYNTHLIB_UPDATE_ROOT`. Not tested: Windows' question when the
real VST3 folder needs an administrator, and a PC with an Intel or AMD processor.
