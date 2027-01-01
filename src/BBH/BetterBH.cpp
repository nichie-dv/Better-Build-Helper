#include "BetterBH.hpp"

#include <Geode/Geode.hpp>

using namespace geode::prelude;

$on_mod(Loaded) {
    BBHManager::get().load();
}

//Saved keys look like "Group-policy", "Group-offset", "Group-consecutive"
static std::string savedKey(bbh::ID type, std::string_view field) {
    return fmt::format("{}-{}", bbh::IDName(type), field);
}

static bool isPlainObject(int id) {
    return bbh::schema::fieldsFor(id).data() == bbh::schema::k_base;
}

//createObjectFromString does not add linked objects to the dict sometimes
static void relinkObjects(CCArray* objects) {
    auto lel = LevelEditorLayer::get();
    if (!lel || !lel->m_linkedGroupDict) return;

    auto dict = lel->m_linkedGroupDict;

    for (auto obj : CCArrayExt<GameObject*>(objects)) {
        int link = obj->m_linkedGroup;
        if (link <= 0) continue;

        auto entry = dict->objectForKey(link);
        auto arr = typeinfo_cast<CCArray*>(entry);

        //leave GD's data alone instead of writing into it
        if (entry && !arr) {
            log::warn("Linked group {} isn't stored as a CCArray, skipping relink", link);
            continue;
        }

        if (!arr) {
            arr = CCArray::create();
            dict->setObject(arr, link);
        }

        if (!arr->containsObject(obj)) arr->addObject(obj);
        lel->m_lastUsedLinkedID = std::max(lel->m_lastUsedLinkedID, link);
    }
}

//Pasted parent groups come back as copies (+id, cyan in the editor). Build helper replaces the
//originals so make each copy the real parent of its groups again (pink)
static void promoteParents(LevelEditorLayer* lel, CCArray* objects) {
    for (auto obj : CCArrayExt<GameObject*>(objects)) {
        auto records = bbh::parseObjects(obj->getSaveString(lel));
        if (records.empty()) continue;

        auto value = records[0].find(274);
        if (!value) continue;

        for (auto part : geode::utils::string::splitView(*value, '.')) {
            if (!part.starts_with('+')) continue;   //already the real parent

            int group = geode::utils::numFromString<int>(part.substr(1)).unwrapOr(0);
            if (group > 0) lel->promoteGroupParent(obj, group);
        }
    }
}

static void filterParentGroups(std::vector<bbh::ObjectRecord>& records, bbh::IDMap& map, bool preserve) {
    auto& groups = map[static_cast<size_t>(bbh::ID::Group)];

    for (auto& record : records) {
        auto value = record.find(274);
        if (!value) continue;

        std::vector<std::string> kept;
        if (preserve) {
            for (auto part : geode::utils::string::splitView(*value, '.')) {
                //GD writes established parent groups as +id
                auto id = part.starts_with('+') ? part.substr(1) : part;
                if (groups.contains(geode::utils::numFromString<int>(id).unwrapOr(0))) kept.emplace_back(part);
            }
        }

        if (kept.empty()) std::erase_if(record.m_properties, [](auto& p) { return p.first == 274; });
        else *value = geode::utils::string::join(kept, ".");
    }
}







void BBHManager::load() {
    auto mod = Mod::get();
    auto& options = this->m_settings.m_options;
    auto defaults = bbh::Options::defaults();

    for (auto type : bbh::kIDs) {
        auto& remap = options[type];
        auto& fallback = defaults[type];

        int policy = mod->getSavedValue<int>(savedKey(type, "policy"), static_cast<int>(fallback.m_policy));

        //Ignore values from a newer/corrupted save
        remap.m_policy = magic_enum::enum_cast<bbh::Policy>(policy).value_or(fallback.m_policy);

        remap.m_offset = mod->getSavedValue<int>(savedKey(type, "offset"), fallback.m_offset);
        remap.m_consecutive = mod->getSavedValue<bool>(savedKey(type, "consecutive"), fallback.m_consecutive);
    }

    options.m_preserveParentGroups = mod->getSavedValue<bool>("preserve-parent-groups", defaults.m_preserveParentGroups);
}

void BBHManager::save() {
    auto mod = Mod::get();
    auto& options = this->m_settings.m_options;

    for (auto type : bbh::kIDs) {
        auto& remap = options[type];

        mod->setSavedValue<int>(savedKey(type, "policy"), static_cast<int>(remap.m_policy));
        mod->setSavedValue<int>(savedKey(type, "offset"), remap.m_offset);
        mod->setSavedValue<bool>(savedKey(type, "consecutive"), remap.m_consecutive);
    }

    mod->setSavedValue<bool>("preserve-parent-groups", options.m_preserveParentGroups);
}

Result<bbh::UsedIDs> BBHManager::scanLevel() {
    auto lel = LevelEditorLayer::get();
    if (!lel) return Err("No LevelEditorLayer. Static level scanning to be done soon.");

    bbh::UsedIDs used;
    auto mark = [&](bbh::ID k, int id) { if (id > 0) used[static_cast<size_t>(k)].insert(id); };

    for (auto obj : CCArrayExt<GameObject*>(lel->m_objects)) {
        if (isPlainObject(obj->m_objectID)) {
            if (obj->m_groups) {
                for (int i = 0; i < obj->m_groupCount; i++) {
                    mark(bbh::ID::Group, (*obj->m_groups)[i]);
                }
            }
            mark(bbh::ID::Link, obj->m_linkedGroup);
            mark(bbh::ID::Enter, obj->m_enterChannel);

            continue;
        }


        auto records = bbh::parseObjects(obj->getSaveString(lel));
        for (auto& rec : records) {
            bbh::markUsed(rec, used);
        }
    }

    for (auto [id, o] : CCDictionaryExt<int, CCObject*>(lel->m_linkedGroupDict)) mark(bbh::ID::Link, id);
    for (auto [id, o] : CCDictionaryExt<int, CCObject*>(lel->m_keyframeGroups)) mark(bbh::ID::Keyframe, id);
    for (auto [id, o] : CCDictionaryExt<int, CCObject*>(lel->m_parentGroupsDict)) mark(bbh::ID::Group, id);

    return Ok(std::move(used));
}

Result<std::string> BBHManager::remap(std::string_view objects, bbh::Options& options) {
    auto records = bbh::parseObjects(objects);
    auto usage = bbh::collectUsage(records);
    auto wanted = bbh::idsToRemap(usage, options);

    GEODE_UNWRAP_INTO(auto used, this->scanLevel());
    GEODE_UNWRAP_INTO(auto map, bbh::allocate(wanted, used, options));

    filterParentGroups(records, map, options.m_preserveParentGroups);
    bbh::applyMap(records, map);

    if (!options.m_preserveParentGroups) {
        for (auto& rec : records) {
            std::erase_if(rec.m_properties, [](auto p) { return p.first == 274; });
        }
    }

    return Ok(bbh::serializeObjects(records));
}


//Objects as one save string
static std::string saveString(LevelEditorLayer* lel, CCArray* objects) {
    std::string str;
    for (auto obj : CCArrayExt<GameObject*>(objects)) {
        str += obj->getSaveString(lel);
        str += ';';
    }
    return str;
}

Result<bbh::PerIDType<std::vector<int>>> BBHManager::preview(CCArray* objects, bbh::Options& options) {
    auto lel = LevelEditorLayer::get();
    if (!lel) return Err("No LevelEditorLayer");
    if (!objects) return Ok(bbh::PerIDType<std::vector<int>>{});

    auto records = bbh::parseObjects(saveString(lel, objects));
    auto usage = bbh::collectUsage(records);
    return Ok(bbh::idsToRemap(usage, options));
}

Result<CCArray*> BBHManager::buildHelper(CCArray* objects) {
    auto lel = LevelEditorLayer::get();
    if (!lel) return Err("No LevelEditorLayer. Static level scanning to be done soon.");
    if (!objects || objects->count() == 0) return Ok(CCArray::create());

    auto str = saveString(lel, objects);
    std::vector<Ref<GameObject>> old;
    for (auto obj : CCArrayExt<GameObject*>(objects)) {
        old.emplace_back(obj);
    }

    GEODE_UNWRAP_INTO(auto remapped, this->remap(str, this->m_settings.m_options));
    auto ui = lel->m_editorUI;
    if (ui) ui->deselectAll();

    auto oldArr = CCArray::create();
    for (auto& obj : old) oldArr->addObject(obj);

    auto deleteUndo = UndoObject::createWithArray(oldArr, UndoCommand::DeleteMulti);
    lel->addToUndoList(deleteUndo, false);


    for (auto& obj : old) lel->removeObject(obj, true);

    auto created = lel->createObjectsFromString(remapped, true, true);
    if (!created) created = CCArray::create();

    relinkObjects(created);
    if (this->m_settings.m_options.m_preserveParentGroups) promoteParents(lel, created);

    auto newArr = CCArray::create();
    newArr->addObjectsFromArray(created);


    auto pasteUndo = UndoObject::createWithArray(newArr, UndoCommand::Paste);
    lel->addToUndoList(pasteUndo, false);
    this->markUndo(pasteUndo);

    if (ui) {
        ui->selectObjects(created, true);
        ui->updateButtons();
        ui->updateObjectInfoLabel();
    }
    
    return Ok(created);
}

Result<int> BBHManager::nextFree(bbh::ID type) {
    if (type == bbh::ID::None || type == bbh::ID::eCount) return Err("Invalid ID type");

    bbh::PerIDType<std::vector<int>> wanted;
    wanted[static_cast<size_t>(type)] = {1};

    GEODE_UNWRAP_INTO(auto used, this->scanLevel());
    GEODE_UNWRAP_INTO(auto map, bbh::allocate(wanted, used, this->m_settings.m_options));
    return Ok(map[static_cast<size_t>(type)][1]);
}


void BBHManager::markUndo(CCObject* top) {
    if (!top) return;

    this->m_undoTriggers.insert(top);
    this->m_keepAlive.emplace_back(top);
}

void BBHManager::markRedo(CCObject* top) {
    if (!top) return;

    this->m_redoTriggers.insert(top);
    this->m_keepAlive.emplace_back(top);
}

void BBHManager::clearUndoState() {
    this->m_undoTriggers.clear();
    this->m_redoTriggers.clear();
    this->m_keepAlive.clear();
}
