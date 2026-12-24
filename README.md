# ChrisPurushaInstaller

One application that installs, updates and removes my plug-ins and applications, for macOS 12 or later. Built on
[SynthLib](https://github.com/chrispurusha/SynthLib).

## What it does

- Lists everything of mine that has a release, one product to a line, with its application and its plug-in each installed,
  updated or removed on their own. "Install all" and "Update all" take the lot.
- Reinstall downloads a release again and puts it in place of what is there.
- Looks for its own updates at each check, and installs them from the button at the top.
- Installs plug-ins as VST3, Audio Unit or both, as chosen at the top of the window.
- Checks every download against the checksum GitHub publishes for it, and installs nothing that does not match.
- Clears macOS's quarantine on what it installs, so only the installer itself has to be unlocked.
- Remove moves to the Trash. Settings and presets are left where they are.

It downloads only from the releases of `github.com/chrispurusha`, and sends nothing but the requests for them.

## Using it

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

## Adding a plug-in or application

No new installer is needed. See [Docs/adding-products.md](Docs/adding-products.md).

## Building

`./do-build`, with SynthLib checked out beside this folder. `./do-release` makes the `.dmg`. `test/do-test` drives it
against the real releases inside a folder of its own.

## Working with LLMs

Development started as a solo project. As the project has evolved, I've recently incorporated LLM-assisted development into the workflow, using it as a tool for research, coding, debugging, and experimentation.

## Licence

GPL v3 or later; see [LICENSE](LICENSE). FreeType is linked in, through SynthLib.
