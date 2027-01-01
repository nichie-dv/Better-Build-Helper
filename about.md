# Better Build Helper

A replacement/fix for the vanilla editor's <cy>Build Helper</c> that gives copied objects <cg>unused IDs</c> so they don't interfere with the original, with settings for <co>each ID type</c>.

## What it remaps

<cl>Groups</c>, <cl>items</c>, <cl>timers</c>, <cl>collision blocks</c>, <cl>area effects</c>, <cl>enter channels</c>, <cl>gradients</c>, <cl>control IDs</c>, <cl>link groups</c>, <cl>keyframe animations</c>, <cl>SFX groups</c>, <cl>unique SFX</c> and <cl>force blocks</c>. Triggers that point at a remapped ID are updated to the new one.

## Settings

Hold the Build Helper button or <cy>shift-click</c> it (desktop only), to open the settings. A normal click runs it with your saved settings.

- **<cy>On / off per ID type:</c>** click a type to choose whether it gets remapped. <cy>None</c> pauses all remapping and remembers your choices.

- **<cy>What to remap:</c>** each type can remap <cl>Owned</c> IDs (the ones on the objects, like a block in group 1), <cl>Target</c> IDs (the ones they point at, like a move trigger targeting group 1) or <cl>All</c>.

- **<cy>Offset:</c>** the lowest ID new values can use, per type.

- **<cy>Consecutive:</c>** new IDs must be next to each other.

- **<cy>Preserve Parent Groups:</c>** the copy becomes the parent of its new groups.

- **<cy>Preview:</c>** shows how many IDs of each type will change before you apply.

Undo brings back the original objects <cg>in one step</c>. The vanilla Build Helper is still available from the settings, or always with the <cy>Use vanilla Build Helper</c> setting.



## For developers

TODO: add build helper for level strings (v1.0.0)

Better Build Helper has an API, so other mods can remap IDs or run it themselves. Add it to your `mod.json` dependencies:

```json
"nichie.better-build-helper": { "version": ">=v0.1.0", "required": false }
```

Example:

```cpp
#include <nichie.better-build-helper/BetterBuildHelper.hpp>

//Run Better Build Helper on objects in the editor - The objects are replaced by their copies
if (auto res = bbh::api::buildHelper(objects); res.isOk()) {
    CCArray* copies = res.unwrap();
}

//Remap an object string (the copy/paste format) against the IDs used in the open level
auto remapped = bbh::api::remapObjects(str);

//or with your own options
auto options = bbh::Options::defaults();
options[bbh::ID::Group].m_policy = bbh::Policy::All;
options[bbh::ID::Group].m_offset = 100;
auto custom = bbh::api::remapObjectsWith(str, options);

//Lowest group ID nothing in the level uses
int group = bbh::api::nextFree(bbh::ID::Group).unwrapOr(0);

//Which IDs buildHelper would remap, without changing anything
if (auto res = bbh::api::preview(objects); res.isOk()) {
    auto ids = res.unwrap();
    size_t groups = ids[static_cast<size_t>(bbh::ID::Group)].size();
}

//Read or change the user's settings
auto current = bbh::api::getOptions();
bbh::api::setOptions(options);
```

- **<cy>Every function returns a Result</c>**, so check it before using the value. If Better Build Helper <cr>isn't installed</c>, your mod still loads and every call returns an `Err`.

- **<cy>Editor only:</c>** the functions read the open level to find unused IDs, so they return an `Err` outside the editor.

- **<cy>ID types</c>** are in `bbh::ID`: `Group`, `Item`, `Timer`, `Collision`, `Area`, `Enter`, `Gradient`, `Control`, `Link`, `Keyframe`, `SFXGroup`, `SFXUnique` and `Force`.

- **<cy>Policies</c>** are in `bbh::Policy`: `Off`, `Owned` (IDs on the objects), `Target` (IDs they point at) and `All` (both).

- **<cy>Per-type settings:</c>** `options[type]` has `m_policy`, `m_offset` (lowest ID new values can use) and `m_consecutive` (new IDs must be next to each other).

- **<cy>setOptions</c>** replaces and saves the user's settings. Use `remapObjectsWith` if you only want different settings for one call.
