"""
Generate src/BBH/Schema.gen.hpp from FlowVix's gd-info-explorer schema.

On every run the schema is fetched from GitHub. If that works, the parsed
schema is saved to gen/schema.json as a backup; if it fails (offline,
GitHub down, format changed), the backup is used instead.
"""

import json, sys, urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "src" / "BBH" / "Schema.gen.hpp"
BACKUP = ROOT / "gen" / "schema.json"

SCHEMA_URL = "https://raw.githubusercontent.com/FlowVix/gd-info-explorer/main/src/lib/schema.txt"
FETCH_TIMEOUT = 10

#Schema type name -> IDKind
SIMPLE = {
    "GroupID": "Group",
    "ItemID": "Item",
    "TimerID": "Timer",
    "BlockID": "Collision",
    "EffectID": "Area",
    "ControlID": "Control",
    "UniqueID": "SFXUnique",
    "SFXGroup": "SFXGroup",
    "ForceID": "Force",
    #ColorID / ChannelID are global resources, never remapped
}

#Schema types that mean "one of two kinds"; every field of these types needs a CONDITIONAL entry
EITHER = {"ColorOrGroupID", "GroupOrControlID", "GroupOrEffectID", "ItemOrTimerID"}

LISTS = {
    "GroupList": ("List", "Group"),
    "RemapList": ("PairBoth", "Group"),         #orig.new.orig.new
    "AdvRandomList": ("PairFirst", "Group"),    #group.weight
    "SequenceList": ("PairFirst", "Group"),     #group.count
}

#"X or Y" fields: which key decides, and what each value means
#(class, field) -> (kind, type_when_off, type_when_on, selector_key)
CONDITIONAL = {
    ("PulseTrigger", "target_id"): ("Flag", "None", "Group", 52),
    ("StopTrigger", "target_group"): ("Flag", "Group", "Control", 535),
    ("EditAdvancedFollowTrigger", "target_group"): ("Flag", "Group", "Control", 535),
    ("RetargetAdvancedFollowTrigger", "target_group"): ("Flag", "Group", "Control", 535),
    ("EditAreaTrigger", "group_effect_id"): ("Flag", "Group", "Area", 255),
    ("ItemPersistenceTrigger", "item_id"): ("Flag", "Item", "Timer", 494),
    ("CounterLabel", "item_id"): ("Flag", "Item", "Timer", 466),
    ("ItemEditTrigger", "item_id_1"): ("ItemType", "Item", "Timer", 476),
    ("ItemEditTrigger", "item_id_2"): ("ItemType", "Item", "Timer", 477),
    ("ItemEditTrigger", "target_item_id"): ("ItemType", "Item", "Timer", 478),
    ("ItemCompareTrigger", "item_id_1"): ("ItemType", "Item", "Timer", 476),
    ("ItemCompareTrigger", "item_id_2"): ("ItemType", "Item", "Timer", 477),
}

#Fields the schema types as plain Int (or wrongly) that are really IDs
OVERRIDES = {
    ("Common", "linked_group"): "Link",
    ("Common", "enter_channel"): "Enter",
    ("KeyframeObject", "anim_id"): "Keyframe",
    ("RotateTrigger", "rot_target_id"): "Group",
    ("StopAreaTrigger", "effect_id"): "Area",
    ("GradientTrigger", "u_bl"): "Group",
    ("GradientTrigger", "d_br"): "Group",
    ("GradientTrigger", "l_tl"): "Group",
    ("GradientTrigger", "r_tr"): "Group",
    ("GradientTrigger", "gradient_id"): "Gradient",
    ("StaticCameraTrigger", "target_group"): "Group",
    ("SFXTrigger", "group_id_1"): "Group",
    ("SFXTrigger", "group_id_2"): "Group",
    ("TimeControlTrigger", "item_id"): "Timer",
    ("ResetTrigger", "group_id"): "Group",
    ("EnterEffectTrigger", "target_enter_channel"): "Enter",
}

#Fields whose presence on an object in the selection means the selection
#*owns* that ID (as opposed to just pointing at it).
DEFINES = {
    ("Common", "groups"),
    ("Common", "parent_groups"),
    ("Common", "linked_group"),
    ("Common", "enter_channel"),
    ("Common", "control_id"),
    ("KeyframeObject", "anim_id"),
    ("CollisionBlock", "block_id"),
    ("AreaTrigger", "effect_id"),
    ("GradientTrigger", "gradient_id"),
    ("SFXTrigger", "unique_id"),
    ("SFXTrigger", "sfx_group"),
    ("ForceBlock", "force_id"),
}

#Object IDs the schema maps to the wrong (usually too generic) class
CLASS_OVERRIDES = {
    1931: "OldEndTrigger",          #class exists but no ID maps to it
    3017: "EnterEffectTrigger",     #schema says plain Trigger, loses target_enter_channel
    3018: "EnterEffectTrigger",
    3019: "EnterEffectTrigger",
    3020: "EnterEffectTrigger",
    3021: "EnterEffectTrigger",
}


#Must match bbh::ID in include/Types.hpp.
ID_ORDER = [
    "None", "Group", "Item", "Timer", "Collision", "Area", "Enter",
    "Gradient", "Control", "Link", "Keyframe", "SFXGroup", "SFXUnique", "Force",
]


def warn(msg):
    print(f"schemagen: warning: {msg}", file = sys.stderr)


def parse_schema(txt):
    """Parse gd-info-explorer's schema.txt"""
    classes = {}        #name -> {"inherits": [...], "fields": [{"name", "id", "type"}]}
    id_classes = {}     #object id -> class name
    default = None
    mode = None
    in_enum = False
    cur = None

    for n, raw in enumerate(txt.splitlines(), 1):
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue

        if in_enum:
            in_enum = "}" not in line
            continue

        if line.startswith("$"):
            in_enum = "{" in line and "}" not in line
            mode = None

        elif line.startswith("@"):
            name, _, inherits = line[1:].partition(":")
            cur = classes[name.strip()] = {"inherits": inherits.split(), "fields": []}
            mode = "class"
            
        elif line.startswith("%"):
            default = line[1:].strip()
            mode = "ids"

        elif mode == "class":
            parts = line.split()
            if len(parts) < 3:
                raise ValueError(f"line {n}: expected `name id Type`, got {raw!r}")
            cur["fields"].append({"name": parts[0], "id": int(parts[1]), "type": parts[2]})

        elif mode == "ids":
            oid, cls = line.split()
            id_classes[int(oid)] = cls

        else:
            raise ValueError(f"line {n}: unexpected {raw!r}")

    if not classes or not default or not id_classes:
        raise ValueError("schema is missing classes, the default class, or the object ID table")

    for oid, cls in [(None, default), *id_classes.items()]:
        if cls not in classes:
            raise ValueError(f"object {oid} uses unknown class {cls}")

    return {"classes": classes, "default": default, "ids": id_classes}


def load_schema():
    """Fetch the live schema and refresh the backup or fall back to the backup"""
    try:
        req = urllib.request.Request(SCHEMA_URL, headers = {"User-Agent": "schemagen"})
        with urllib.request.urlopen(req, timeout = FETCH_TIMEOUT) as resp:
            schema = parse_schema(resp.read().decode("utf-8"))
    except Exception as e:
        if not BACKUP.exists():
            sys.exit(f"schemagen: could not fetch schema ({e}) and there is no backup at {BACKUP}")

        warn(f"could not fetch schema ({e}), using backup {BACKUP.name}")
        schema = json.loads(BACKUP.read_text(encoding = "utf-8"))
        schema["ids"] = {int(k): v for k, v in schema["ids"].items()}
        return schema

    write_if_changed(BACKUP, json.dumps(schema, indent = 2) + "\n")
    print("schemagen: using live schema", file = sys.stderr)
    return schema


def flat_fields(schema, cls):
    """[(origin class, field)] for cls, bases first, in order"""
    c = schema["classes"][cls]
    out = []

    for base in c["inherits"]:
        out += flat_fields(schema, base)

    out += [(cls, f) for f in c["fields"]]
    return out


def spec_for(owner, name, ntype):
    key = (owner, name)

    if key in CONDITIONAL:
        return CONDITIONAL[key]

    if key in OVERRIDES:
        return "Single", OVERRIDES[key], "None", 0

    if ntype in EITHER:
        warn(f"{owner}.{name} is {ntype} but has no CONDITIONAL entry, skipping")
        return None

    if ntype in LISTS:
        kind, t = LISTS[ntype]
        return kind, t, "None", 0

    if ntype in SIMPLE:
        return "Single", SIMPLE[ntype], "None", 0

    return None


def collect(schema, cls):
    """All ID fields of cls with inheritance applied. key -> spec tuple"""
    fields = {}

    #Bases come first, so derived definitions of a key win
    for owner, f in flat_fields(schema, cls):
        spec = spec_for(owner, f["name"], f["type"])

        if spec is None:
            fields.pop(f["id"], None)
            continue

        fields[f["id"]] = (*spec, (owner, f["name"]) in DEFINES, f"{owner}.{f['name']}")
    return fields


def check_tables(schema):
    """Warn about hand-written entries that no longer match any schema field"""
    known = {(cls, f["name"]) for cls, c in schema["classes"].items() for f in c["fields"]}

    for table, keys in (("CONDITIONAL", CONDITIONAL), ("OVERRIDES", OVERRIDES), ("DEFINES", DEFINES)):
        for owner, name in sorted(set(keys) - known):
            warn(f"{table} entry {owner}.{name} is not in the schema")

    for oid, cls in CLASS_OVERRIDES.items():
        if cls not in schema["classes"]:
            warn(f"CLASS_OVERRIDES maps {oid} to unknown class {cls}")


def write_if_changed(path, text):
    """Skip the write when nothing changed so the build doesn't recompile everything"""
    if path.exists() and path.read_text(encoding = "utf-8") == text:
        return False

    path.write_text(text, encoding = "utf-8")
    return True


def main():
    schema = load_schema()
    check_tables(schema)

    base = collect(schema, schema["default"])
    id_classes = {**schema["ids"], **CLASS_OVERRIDES}

    by_id = {}
    for oid, cls in id_classes.items():
        fields = collect(schema, cls)

        #Objects with nothing beyond the base fall through to k_base
        if fields != base: by_id[oid] = fields

    def rows(fields):
        out = []
        for key, (kind, a, b, sel, defines, origin) in sorted(fields.items()):
            body = f"       {{{key}, Field::{kind}, ID::{a}, ID::{b}, {sel}, {'true' if defines else 'false'}}},"
            out.append((body, origin))

        width = max((len(body) for body, _ in out), default = 0)
        return [f"{body.ljust(width)}    //{origin}" for body, origin in out]

    lines = [
        "//AUTOGENERATED by gen/schemagen.py from https://flowvix.github.io/gd-info-explorer. Do not edit by hand.",
        "#pragma once",
        '#include "Schema.hpp"',
        "",
        "namespace bbh::schema {",
        "",
        "   inline constexpr FieldSpecial k_base[] = {",
        *rows(base),
        "   };",
        "",
    ]
    
    for oid in sorted(by_id):
        fields = by_id[oid]
        lines.append(f"    //{id_classes[oid]}")
        lines.append(f"    inline constexpr FieldSpecial k_{oid}[] = {{")
        lines += rows(fields)
        lines += ["    };", ""]

    referenced = set()
    for fields in [base, *by_id.values()]:
        for kind, a, b, sel, defines, origin in fields.values():
            if not defines:
                referenced.update(t for t in (a, b) if t != "None")

    flags = ", ".join(f"/* {k} */ {'true' if k in referenced else 'false'}" for k in ID_ORDER)
    lines += [
        "    //Indexed by ID - does any field reference this kind without defining it",
        f"    inline constexpr bool k_isReferenced[] = {{{flags}}};",
        "    static_assert(std::size(k_isReferenced) == kIDCount, \"ID_ORDER in schemagen.py is out of date\");",
        "",
    ]

    lines += [
        "    inline std::span<const FieldSpecial> fieldsFor(int objectID) {",
        "        switch (objectID) {",
        *[f"            case {oid}: return k_{oid};" for oid in sorted(by_id)],
        "            default: return k_base;",
        "        }",
        "    }",
        "",
        "} // namespace bbh::schema",
        "",
    ]

    changed = write_if_changed(OUT, "\n".join(lines))
    print(f"schemagen: {'wrote' if changed else 'unchanged'} {OUT.name} ({len(by_id)} object IDs)", file = sys.stderr)


if __name__ == "__main__":
    main()
