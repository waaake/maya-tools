# maya-tools
Maya utility commands and toolkit.

## Steps to Build the Plugin

### Required Dependencies

* Maya

This has been tested on Maya 2022 and above, but may work with older versions too.

### Building

```sh
    cmake -S . -B _build -DCMAKE_BUILD_TYPE=Release -DMAYA_VERSION=2025 -DCMAKE_INSTALL_PREFIX=...
    make -C _build && make install
```

Launch `maya` after setup for it to register this plugin.

### Loading Plugin

You can load the plugin using Maya's Plug-in Manager

 * Maya > Windows > Settings/Preferences > Plug-in Manager
 * In the Window search for maya_tools plugin and check Loaded and/or Auto-Load.

Alternatively, you could load this on startup from python.

```py
import maya.cmds as cmds
cmds.loadPlugin("maya_tools")
```

### Usage

Composite of multiple tools. Each tool directory consists of a README.md for description of the tool and it's specific usage.
