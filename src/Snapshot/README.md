# UV Snapshot
A Maya plugin allowing for a UV Snapshot along with the background grid.

### Limitations
- Currently the uv_snapshot command only supports setting a required resolution and a path.
- The colors are pre-defined to match the default gray which matches Maya's UV editor.
- Support can be extended to customising colors, if needed.
- Alternatively, if there is a need, this command could also be extended to snapshot individual tile.

### Usage in Maya

This plugin provides the command `uv_snapshot` which can be used as the example below.

```
uv_snapshot
    -output_path "/path/to/directory/uv_snapshot.png"
    -resolution 4096
```
