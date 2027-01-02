# Design

A small application (Cocoa on the Mac) around a C core, drawn with SynthLib's panel view.

| File | Role |
|---|---|
| `src/ciCatalogue.c` | what is on offer: the three text formats |
| `src/ciModel.c` | what is released and installed, and the queue of jobs |
| `src/ciDraw.c` | the window and its buttons |
| `src/ciPlatformMac.m` | fetching text, reading a bundle's version, running applications |
| `src/main.m` | the application, its menus and help |
| `src/ciPlatformWin.c`, `src/mainWin.c` | the same two for Windows |
| `src/ciPlatformLinux.c`, `src/mainLinux.c` | and for Linux |
| `src/ciPlatformShared.c` | what the Windows and Linux ones share |

Downloading, checking, installing and removing are SynthLib's (`src/synthlibUpdate`, its notes §6 and §10), the same code the
products use to update themselves.

## Decisions

- **Per product, both formats together.** The two switches at the top choose the formats.
- **One line for a product**, with its application and its plug-in on it, each installed by itself. No sections.
- **System-wide folders** for new installs, as the `do-plugin` scripts use, so a DAW never lists two copies. An installed
  copy is replaced where it is.
- **No receipts.** Every release carries its version in its `Info.plist`, so what is installed is read from the disk.
- **Remove means the Trash**, and never settings or presets.
- **Files in their older place are offered a move, never moved unasked** (`code-notes/ciModel.md` §9).
- **It updates itself** as every SynthLib product does, and also looks at each check, for the button at the top.

## Windows

- **Applications in the account's own `%LOCALAPPDATA%\Programs`**, with a Start menu entry: no administrator needed.
- **Plug-ins in `%CommonProgramFiles%\VST3`**, where every host looks, so Windows asks. On an ARM PC a new one is a bundle
  with both machines' files, since a DAW there may be an emulated Intel one.
- **Built on the Mac** by `tools/do-windows`; one `.exe`, which needs nothing beside it.

## Linux

- **Everything in the account's own folders**: plug-ins in `~/.vst3`, applications in `~/.local/opt` with an entry in the applications menu. No password.
  A copy in one of the system's plug-in folders is replaced there, and the desktop asks for the password.
- **Dialogs are the desktop's**, through zenity or kdialog.
- **G2Alike's USB rule** is named, with the command for it, and never copied by itself.
- **Built on the Mac** by `../SynthLib/tools/do-linux-app .`; one file, for glibc 2.31 or later.
