# metadump
Crawl a filesystem hierarchy and record metadata for each node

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
Sorry.
