# ciModel.c

Everything runs on the main thread, from a timer; answers arrive on other threads and are left under a lock for the next
tick. One request is out at a time.

## 1. A check
The catalogue, the list of public repositories, each one's `installer.txt`, then each product repository's releases, and its
files at the tag. Only the repository list and the releases count against GitHub's allowance of 60 anonymous requests an
hour, about ten a check. So the answers are kept (`cache.txt`) and used again for ten minutes, and whenever GitHub cannot be
reached; Check Again always asks.

A beta is chosen only when there is no finished release, or a beta is what is installed.

## 2. Installed
Read from the bundles' `Info.plist`, both formats and every copy; the oldest decides. A version that is not a release's
(`1.1.1-3-gabc`, `1.0`) is "another build": it may be newer, so Update all leaves it and Replace asks. A product with no release is
not listed, installed or not; only when GitHub cannot be asked, and never was, does what is installed stay in the list.

## 3. Jobs
One install job for each release, so sixteen plug-ins from one `.dmg` are one download and at most one password. Installing
takes the formats switched on and those already there, whether or not they are current. Reinstall empties the folder of kept
downloads first, so it really is fetched again. Nothing is replaced or removed while the
application itself is running, and quitting waits for a job to end.

## 4. The scan
See `Docs/adding-products.md`. `raw.githubusercontent.com` answers at `HEAD`, whatever the default branch is called, and may be
five minutes behind a push.

## 5. Products
A row is one thing to install, an application or a plug-in; a product is the line of the window that holds one of each. They
belong together when they are of one repository and the application's name is the plug-in's, or starts with it and a space.

## 6. The installer itself
Its own releases are the last thing a check asks for, one more request. The button leads to SynthLib's own update, the same as
the menu item's, which asks, installs and starts the new one. A build that is not a release has no number to compare, so it
shows no button.

## 7. What a download holds
On Windows a release's zip may hold less than its `installer.txt` names: AllAlike's applications are the Mac's only. So the
zip itself is asked (`ciPlatformWin.md` §1), and what is not in it is not listed. The answer is kept beside the release's. When it
cannot be had, everything named is listed, and an install of what is not there says so. A Mac's disk image is not asked: it holds
all that is named.

## 8. Scripts
A script (SetPad) has one form, like an application, but belongs to a host, like a plug-in. It takes the plug-in's place on its
line, labelled Script. SynthLib finds Live's User Library (its `synthlibUpdate.md` §11). Without one the script is still listed, and
Install says why it cannot; "Install all" leaves it out, or everyone without Live would end on an error.

## 9. Files in their older place
Settings, presets and sounds were in each user's hidden library, and are in one shared folder now: SynthLib's `synthlibFolder.md`. When a product's are in the older place still, the header has an amber "Move files of N",
which asks and then moves them all. Only what is installed is offered, and only once every installed copy of it looks in the new place (its §5): an older one is updated first, and then the button appears.
A running application is passed over, and the question asks for the DAW to be closed: a program that is open has the older place in mind, and would make it again at its next save.
