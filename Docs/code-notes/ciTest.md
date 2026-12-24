# test/ciTest.c

On Windows: `tools/do-windows --test` makes `ciTest.exe`; set `SYNTHLIB_UPDATE_ROOT` and `APPDATA` to folders of its own first.

`test/do-test <folder> <command>...` drives the model with no window against the real releases. `SYNTHLIB_UPDATE_ROOT`, `HOME` and
`CFFIXED_USER_HOME` all point into the folder, so nothing of the Mac's own is touched and no password is asked for. It is built
with the address and undefined-behaviour sanitizers.

| Setting | |
|---|---|
| `CI_ASK=1` | ask GitHub even within the ten minutes. A check uses about ten of the hour's 60 requests |
| `CI_FAKE=<folder>` | `<repository>.<file>` there stands for that file in that repository, such as `Osmoser.installer.txt` |
| `CI_CATALOGUE=<file>` | in place of `Resources/catalogue.txt` |

With no network: `sandbox-exec -p '(version 1)(allow default)(deny network*)' test/do-test ...`
