# Adding a plug-in or application

At each check the installer lists the public repositories of `chrispurusha` on GitHub, leaving out forks and archived ones, and
asks each for a file named `installer.txt`. Private repositories are not in that list. So a new product needs two things:

1. **`installer.txt` in the top folder of its repository**, on the default branch and in the release's tag:

   ```
   # comments are ignored
   app|My Editor|Applications|One line on what it is.
   plugin|MySynth|Instruments and effects|One line on what it is.
   ```

   A third kind, `script|SetPad|...`, is a control surface script for Ableton Live: the folder `SetPad`, which goes in Remote
   Scripts in Live's User Library. Its release has one `SetPad-<version>.zip` for the Mac and Windows, named exactly after the
   repository, with that folder at its top and the version in the folder's `version.txt`. Installers before 0.3.0 pass it over.

   `app` is `My Editor.app`; `plugin` is `MySynth.vst3` and `MySynth.component`. An application and a plug-in of the same name share a line in
   the list, and so does an application named after the plug-in with a word added (`GenBridge Monitor`), which that word then
   labels. The third field is a kind, for whoever reads the file; it is not shown.

2. **A release** tagged `V1.2.3` or `V1.2.3-beta.4`, with one `.dmg` holding those bundles at its top level. The projects'
   `do-release` scripts make exactly that.

   For Windows, the release also has a `<name>-<version>-windows.zip` with an `x64` and an `arm64` folder, each holding
   `MySynth.vst3` as a single file or `My Editor.exe`. Only what is in the zip is offered there. Folders beside a zip's one
   application go with it.

   For Linux, a `<name>-<version>-linux.tar.gz` with `MySynth.vst3` as a bundle of both processors, or an `x86_64` and an `aarch64` folder each
   holding the program `My Editor`. Its first file is `Contents.txt`, which SynthLib's release scripts write: only what is named there is offered.

It then appears at the next check. A repository without the file is not offered, whatever it releases.

A repository of many plug-ins can name its own list in place of `plugin` lines:

```
list|products.txt|Instruments and effects
```

with one `name|what it is` a line. AllAlike's `products.txt` is read this way already, so **a new Alike appears with the
AllAlike release that first lists it**. Each has a line of its own, though they share a download. AllAlike's
`installer.txt` holds that `list` line and an `app` line for each Alike that is an application too, which joins the
plug-in's line.

The file is read again at the release's tag, so what is on the main branch but not released yet is not offered. A release from before the file existed gets what the
catalogue says of the repository, or nothing. A file
speaks only for its own repository.

`Resources/catalogue.txt` holds the products there were when the installer was written, for when a repository's own file cannot
be read; the file replaces what the catalogue says of its repository. **Never put a private product in either.**
