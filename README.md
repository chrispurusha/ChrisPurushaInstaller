# ChrisPurushaInstaller

[![ChrisPurushaInstaller: install, update, remove. For Mac, Windows and Linux](Docs/ChrisPurushaInstaller-promo.png)](https://github.com/chrispurusha/ChrisPurushaInstaller)

One application that installs, updates and removes my plug-ins and applications. For Mac, Windows and Linux (experimental).

Download it from the [releases page](https://github.com/chrispurusha/ChrisPurushaInstaller/releases), and see [Using it](#using-it) for its first start:

| | |
|---|---|
| Mac | `.dmg`: macOS 12 or later, Apple silicon or Intel |
| Windows | `-windows.zip`: Windows 10 or 11. `x64` for an ordinary PC, `arm64` for Windows on ARM |
| Linux | `-linux.tar.gz`: glibc 2.31 or later (Ubuntu 20.04, Debian 11), X11 or XWayland. Intel and ARM |

It is free and open source. Donations are gratefully received: see [Support](#support).

## What it does

- Lists everything of mine that has a release, one product to a line, with its application and its plug-in each installed,
  updated or removed on their own. "Install all" and "Update all" take the lot.
- Moves settings, presets and sounds that are still in their older, hidden folders to one that is easy to find:
  `/Users/Shared/ChrisPurusha` on a Mac, `C:\Users\Public\ChrisPurusha` on Windows, with a folder for each product.
  "Move files" is there when there is something to move, and asks first. Close your DAW before it.
- Reinstall downloads a release again and puts it in place of what is there.
- Looks for its own updates at each check, and installs them from the button at the top.
- Installs plug-ins as VST3, Audio Unit or both, as chosen at the top of the window. On Windows and Linux they are VST3s.
- Checks every download against the checksum GitHub publishes for it, and installs nothing that does not match.
- Clears macOS's quarantine on what it installs, so only the installer itself has to be unlocked.
- Puts scripts for Ableton Live, such as SetPad, in Live's User Library, wherever its settings say that is.
- Remove moves to the Trash, or the Recycle Bin. Settings and presets are left where they are.

It downloads only from the releases of `github.com/chrispurusha`, and sends nothing but the requests for them.

## Using it

### On a Mac

1. Drag `ChrisPurushaInstaller.app` onto Applications, from the `.dmg`.
2. Unlock it once. It is not notarized by Apple, so in Terminal:

   ```
   xattr -dr com.apple.quarantine /Applications/ChrisPurushaInstaller.app
   ```

3. Open it and press Install beside what you want. Then restart your DAW, or have it rescan its plug-ins.

| It says | Meaning |
|---|---|
| a green version | installed, and the newest |
| `1.0.0, new: 1.1.1` | Update replaces it |
| Another build | installed, but not from a numbered release. "Update all" leaves it alone; Replace asks first |
| Add AU, Add VST3 | installed in one format, with the other switched on as well: installs both |
| Reinstall | installed, and the newest: downloads it and installs it again |

An application has to be quit before it can be updated or removed. macOS asks for a password only if a folder needs it.
GitHub answers a limited number of checks an hour, so the installer remembers the last answer for ten minutes; Check
Again asks at once.

### On Windows

Unpack `ChrisPurushaInstaller-<version>-windows.zip`, keep the `ChrisPurushaInstaller.exe` from its `x64` folder (or `arm64`, for
Windows on ARM) where you like, and run it. It is not signed, so the first time Windows says it protected your PC: "More
info", then "Run anyway".

Only what has a Windows version is listed. Applications go in your account's own Programs folder and in the Start menu. Plug-ins go in
`C:\Program Files\Common Files\VST3`, so Windows asks for permission. Quit your DAW before removing a plug-in.

### On Linux

Experimental. Unpack `ChrisPurushaInstaller-<version>-linux.tar.gz` and run `ChrisPurushaInstaller` from its `x86_64` folder (or `aarch64`, for ARM).
It needs X11 or XWayland, OpenGL, libcurl, and zenity or kdialog; its "Read Me First.txt" has the line that installs them.

Only what has a Linux version is listed. Plug-ins go in `~/.vst3`, applications in `~/.local/opt` and in the applications menu. G2Alike needs one more
step for its USB connection, which the installer tells you of.

## Building

See [Docs/build.md](Docs/build.md). It is built on a Mac, with [SynthLib](https://github.com/chrispurusha/SynthLib) checked out beside this folder.

Adding a plug-in or application needs no new installer: see [Docs/adding-products.md](Docs/adding-products.md).

## Support

If this is useful to you, you can [buy me a coffee](https://www.buymeacoffee.com/chrispurusha).

## Licence

GPL v3 or later; see [LICENSE](LICENSE). FreeType is linked in, through SynthLib.

## Working with LLMs

Development started as a solo project. As the project has evolved, I've recently incorporated LLM-assisted development into the workflow, using it as a tool for research, coding, debugging, and experimentation.
