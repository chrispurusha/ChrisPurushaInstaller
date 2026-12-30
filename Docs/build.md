# Building ChrisPurushaInstaller

`./do-build`, with SynthLib checked out beside this folder. `./do-release` makes the `.dmg`, the Windows zip and the Linux archive; `tools/do-windows` cross-builds the Windows version with llvm-mingw, and `../SynthLib/tools/do-linux-app .` the Linux one with zig. `test/do-test` drives it
against the real releases inside a folder of its own. It is built on [SynthLib](https://github.com/chrispurusha/SynthLib).

## Adding a plug-in or application

No new installer is needed. See [Docs/adding-products.md](adding-products.md).
