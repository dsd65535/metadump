# metadump
Crawl a file hierarchy and record metadata for each node

## Build

```
make
```

## Use

To create an archive named `<name>` starting at path `<starting/path>`:
```
./bin/metadump <name>.metatree <name>.metadata <starting/path>
```

To draw it as a tree:
```
./bin/draw_tree <name>.metatree
```

To parse file or folder at `<starting/path>/<file/path>`
```
./bin/parse <name>.metatree <name>.metadata <file/path>
```

To parse file or folder at `<starting/path>`
```
./bin/parse <name>.metadata
```

## Caveats

The software uses system structs (`statx`, `fsxattr`, `dirent`).
So, parsing is only guaranteed to work on the system that created the archive.

By default, `metadump` does not follow mountpoints or links.

By default, any failed `statx`, `opendir` or `readdir` stops the whole crawl.
Partial outputs can still be parsed up to the stopping point.

If a file hierarchy changes while `metadump` is crawling it,
results may be inconsistent.
In particular, ensure that `metadump`'s output files
are not inside the file hierarchy it is crawling,
as they grow continuously during the run.
It is recommended to run against a filesystem mounted with `ro`,
or against a snapshot,
though no warning is issued otherwise.

`metadump` attempts to open and read every entry, including device nodes and FIFOs.
It is recommended to run against a filesystem mounted with `nodev`,
which prevents device nodes from being opened,
though no warning is issued otherwise.
