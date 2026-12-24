# Design

A small Cocoa application around a C core, drawn with SynthLib's panel view.

| File | Role |
|---|---|
| `src/ciCatalogue.c` | what is on offer: the three text formats |
| `src/ciModel.c` | what is released and installed, and the queue of jobs |
| `src/ciDraw.c` | the window and its buttons |
| `src/ciPlatformMac.m` | fetching text, reading a bundle's version, running applications |
| `src/main.m` | the application, its menus and help |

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

## Later

Windows and Linux: the core and the window are portable; `ciPlatformMac.m`, `main.m` and SynthLib's chosen-bundle calls are not.
