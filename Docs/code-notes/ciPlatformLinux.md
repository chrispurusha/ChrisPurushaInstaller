# src/ciPlatformLinux.c

What Linux does its own way; what it shares with Windows is in `src/ciPlatformShared.c`. Downloading and installing are SynthLib's
(`synthlibUpdate.md` §12), and so is running a program to its end.

## 1. What a release holds
A `.zip` has a list at its end, which is how the Windows version sees what is in one. A `.tar.gz` has none, so SynthLib's release scripts put a file `Contents.txt` first in
it, with each plug-in and program on a line. The first 16 KB are fetched and unpacked as far as they go, which `gzip` reports as an error, and the names are read from
that. Only what is named is offered. An archive with no such file, from before 2026-12-25, is taken to hold all its `installer.txt` names.

## 2. What is installed
A Linux bundle has no `Info.plist`, so the version is found in the binary's own text (`ci_find_version()`, shared with Windows): a string that is a version and nothing
else, one with a `V` before it first. For a plug-in that is this machine's `.so`. The answer is kept until the file's size or date changes.

## 3. Trying it
`test/do-test-linux` makes `ciTest` for a Linux machine; see `ciTest.md`.
