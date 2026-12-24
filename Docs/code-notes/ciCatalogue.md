# ciCatalogue.c

## 1. Names
Everything read here came over the network. A name turns into a file name and part of a web address, so anything but
letters, digits, space, `-`, `_` and `.` drops the line, and so does a leading `.`. Text to show is cut to ASCII, which is all
the drawn font has.

## 2. A repository's list file
`list|repository|file|group`: the file is read at the release's tag, one `name|what it is` a line, and replaces that repository's
plug-ins, keeping their place and the catalogue's shorter description where it has one. A release without the file keeps
the catalogue's.

## 3. installer.txt
A repository's own word replaces the catalogue's for that repository only: the repository is taken from where the file was
fetched, never from the file.
