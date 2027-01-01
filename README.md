![Mod Version](https://api.geode-sdk.org/v1/mods/nichie.better-build-helper/status_badge?stat=version)
![Downloads](https://api.geode-sdk.org/v1/mods/nichie.better-build-helper/status_badge?stat=downloads)
![GD Version](https://api.geode-sdk.org/v1/mods/nichie.better-build-helper/status_badge?stat=gd_version)
![Geode Version](https://api.geode-sdk.org/v1/mods/nichie.better-build-helper/status_badge?stat=geode_version)

# Better Build Helper

<img src="logo.png" width="150" alt="Better Build Helper logo"/>

A replacement for the Geometry Dash editor's Build Helper. It gives copied objects unused IDs so they don't interfere with the original, with settings for each ID type.

## Features

- Remaps groups, items, timers, collision blocks, area effects, enter channels, gradients, control IDs, link groups, keyframe animations, SFX groups, unique SFX and force blocks. Triggers that point at a remapped ID are updated to the new one.
- Per ID type: on/off, which IDs to remap (**Owned**, **Target** or **All**), a minimum ID (**Offset**) and **Consecutive** IDs.
- **Preserve Parent Groups**: the copy becomes the parent of its new groups.
- A preview of how many IDs of each type will change.
- Undo restores the original objects in one step.

Hold the Build Helper button, or shift-click it, to open the settings. A normal click runs it with the saved settings.

## API

TODO: add build helper for level strings (v1.0.0)

Other mods can use Better Build Helper without requiring it. Add it to your `mod.json`:

```json
"dependencies": {
    "nichie.better-build-helper": { "version": ">=v0.1.0", "required": false }
}
```

```cpp
#include <nichie.better-build-helper/BetterBuildHelper.hpp>

//run Better Build Helper on objects in the editor (they're replaced by their copies)
auto copies = bbh::api::buildHelper(objects);

//remap an object string (the copy/paste format) against the IDs used in the open level
auto remapped = bbh::api::remapObjects(str);

//or with your own options
auto options = bbh::Options::defaults();
options[bbh::ID::Group].m_policy = bbh::Policy::All;
auto custom = bbh::api::remapObjectsWith(str, options);

//lowest unused ID of a type
int group = bbh::api::nextFree(bbh::ID::Group).unwrapOr(0);

//which IDs buildHelper would remap, without changing anything
auto ids = bbh::api::preview(objects);

//the user's settings
auto current = bbh::api::getOptions();
bbh::api::setOptions(options);
```

| Function | Returns |
|---|---|
| `buildHelper(objects)` | the copies that replaced `objects` |
| `remapObjects(str)` | the remapped string, using the user's settings |
| `remapObjectsWith(str, options)` | the remapped string, using `options` |
| `nextFree(type)` | the lowest ID of `type` nothing in the level uses |
| `preview(objects)` | the old IDs of each type that would be remapped |
| `getOptions()` / `setOptions(options)` | the user's settings / replaces and saves them |

Every function returns a `geode::Result`. If Better Build Helper isn't installed, or no level is open in the editor, it returns an `Err`.

## Building

```sh
geode build
```

The ID tables in `src/BBH/Schema.gen.hpp` are generated from [gd-info-explorer](https://flowvix.github.io/gd-info-explorer) by `gen/schemagen.py`, which runs during the build when Python is installed. Without it, the committed `Schema.gen.hpp` is used.
