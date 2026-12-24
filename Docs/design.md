# Design

A small Cocoa application around a C core, drawn with SynthLib's panel view.

| File | Role |
|---|---|
| `src/ciCatalogue.c` | what is on offer: the three text formats |
| `src/ciModel.c` | what is released and installed, and the queue of jobs |
| `src/ciDraw.c` | the window and its buttons |
| `src/ciPlatformMac.m` | fetching text, reading a bundle's version, running applications |
| `src/main.m` | the application, its menus and help |
| `src/ciPlatformWin.c`, `src/mainWin.c` | the same two for Windows |

Downloading, checking, installing and removing are SynthLib's (`src/synthlibUpdate`, its notes §6 and §10), the same code the
products use to update themselves.

## Decisions

- **Per product, both formats together.** The two switches at the top choose the formats.
- **One line for a product**, with its application and its plug-in on it, each installed by itself. No sections.
- **System-wide folders** for new installs, as the `do-plugin` scripts use, so a DAW never lists two copies. An installed
  copy is replaced where it is.
- **No receipts.** Every release carries its version in its `Info.plist`, so what is installed is read from the disk.
- **Remove means the Trash**, and never settings or presets.
- **It updates itself** as every SynthLib product does, and also looks at each check, for the button at the top.

## Windows

- **Applications in the account's own `%LOCALAPPDATA%\Programs`**, with a Start menu entry: no administrator needed.
- **Plug-ins in `%CommonProgramFiles%\VST3`**, where every host looks, so Windows asks. On an ARM PC a new one is a bundle
  with both machines' files, since a DAW there may be an emulated Intel one.
- **Built on the Mac** by `tools/do-windows`; one `.exe`, which needs nothing beside it.

## Later

Linux: the core and the window are portable; it wants a `ciPlatform` and a `main` of its own, and SynthLib's chosen-bundle calls.
