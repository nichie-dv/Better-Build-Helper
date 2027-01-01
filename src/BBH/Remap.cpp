#include "Remap.hpp"

#include <Geode/Geode.hpp>

using namespace geode::prelude;


namespace bbh {
    int maxID(ID kind) {
        switch (kind) {
            case ID::Link: return 1 << 30;
            default: return 9999;
        }
    }

    

    static std::optional<ObjectRecord> parseObject(std::string_view text) {
        auto parts = utils::string::splitView(text, ',');
        if (parts.size() % 2 != 0) return std::nullopt;

        ObjectRecord record;
        record.m_objectID = 0; //Must be set by key 1 below

        for (size_t i = 0; i < parts.size(); i += 2) {
            auto key = geode::utils::numFromString<int>(parts[i]);
            if (key.isErr()) return std::nullopt;

            record.m_properties.emplace_back(key.unwrap(), std::string(parts[i + 1]));
            if (key.unwrap() == 1) record.m_objectID = geode::utils::numFromString<int>(parts[i + 1]).unwrapOr(0);
        }

        if (record.m_objectID == 0) return std::nullopt;
        return record;
    }

    std::vector<ObjectRecord> parseObjects(std::string_view str) {
        std::vector<ObjectRecord> out;

        for (auto text : geode::utils::string::splitView(str, ';')) {
            if (text.empty()) continue;

            //Anything that doesnt parse is kept as-is
            if (auto record = parseObject(text)) out.push_back(std::move(*record));
            else out.push_back({.m_raw = std::string(text)});
        }

        return out;
    }




    static std::string serializeObject(ObjectRecord& record) {
        if (!record.parsed()) return record.m_raw;

        std::vector<std::string> parts;
        for (auto& [key, value] : record.m_properties) {
            parts.push_back(geode::utils::numToString(key));
            parts.push_back(value);
        }
        return geode::utils::string::join(parts, ",");
    }

    std::string serializeObjects(std::vector<ObjectRecord>& records) {
        std::string out;
        for (auto& record : records) {
            out += serializeObject(record);
            out += ';';
        }
        return out;
    }




    //PerIDType arrays are indexed by the ID's number
    static size_t index(ID type) {
        return static_cast<size_t>(type);
    }

    static int readInt(std::string_view text) {
        return utils::numFromString<int>(text).unwrapOr(0);
    }

    std::string* ObjectRecord::find(int key) {
        for (auto& [k, value] : m_properties) {
            if (k == key) return &value;
        }
        return nullptr;
    }

    //Which ID type a field holds - Flag and ItemType depend on another key on the same object
    static ID resolveType(ObjectRecord& record, FieldSpecial field) {
        auto selector = record.find(field.m_selKey);
        int value = selector ? readInt(*selector) : 0;

        switch (field.m_field) {
            case Field::Flag:
                return value != 0 ? field.m_alt : field.m_type;
                
            case Field::ItemType:
                if (value == 0 || value == 1) return field.m_type; //unset defaults to item
                if (value == 2) return field.m_alt;
                return ID::None; //points/time/attempts aren't IDs

            default:
                return field.m_type;
        }
    }

    static std::string visitValue(std::string_view text, ID type, bool defines, IDVisitor& func) {
        //GD marks some IDs with a leading '+' (ex: 274,+2 for an established parent group). Keep the mark
        std::string_view prefix = text.starts_with('+') ? text.substr(0, 1) : std::string_view{};

        int id = readInt(text.substr(prefix.size()));
        if (id <= 0) return std::string(text);
        return std::string(prefix) + utils::numToString(func(type, id, defines));
    }

    //'.'-separated list
    static void visitList(std::string& value, ID type, bool defines, bool everyOther, IDVisitor& func) {
        std::vector<std::string> out;
        auto parts = utils::string::splitView(value, '.');

        for (size_t i = 0; i < parts.size(); i++) {
            bool isID = !everyOther || i % 2 == 0;
            out.push_back(isID ? visitValue(parts[i], type, defines, func) : std::string(parts[i]));
        }
        value = utils::string::join(out, ".");
    }

    void visitIDs(ObjectRecord& record, IDVisitor func) {
        if (!record.parsed()) return;

        for (auto field : schema::fieldsFor(record.m_objectID)) {
            auto value = record.find(field.m_key);
            if (!value) continue;

            ID type = resolveType(record, field);
            if (type == ID::None) continue;

            switch (field.m_field) {
                case Field::List:
                case Field::PairBoth:
                    visitList(*value, type, field.m_defines, false, func);
                    break;
                case Field::PairFirst:
                    visitList(*value, type, field.m_defines, true, func);
                    break;
                default:
                    *value = visitValue(*value, type, field.m_defines, func);
                    break;
            }
        }
    }

    IDUsage collectUsage(std::vector<ObjectRecord>& records) {
        IDUsage usage;
        for (auto& record : records) {
            visitIDs(record, [&](ID type, int id, bool defines) {
                (defines ? usage.m_owned : usage.m_targeted)[index(type)].insert(id);
                return id; //unchanged - this only reads
            });
        }
        return usage;
    }

    PerIDType<std::vector<int>> idsToRemap(IDUsage& usage, Options& options) {
        PerIDType<std::vector<int>> out;

        for (auto type : kIDs) {
            if (!options.isEnabled(type)) continue;

            size_t i = index(type);
            auto& owned = usage.m_owned[i];
            auto& targeted = usage.m_targeted[i];
            std::set<int> ids;

            switch (options[type].m_policy) {
                case Policy::Owned:
                    //Like vanilla only owned IDs the selection also targets.
                    //Types nothing can target (link, keyframe...) just need to be owned.
                    for (int id : owned) {
                        if (!schema::k_isReferenced[i] || targeted.contains(id)) ids.insert(id);
                    }
                    break;
                case Policy::Target:
                    ids = targeted;
                    break;
                case Policy::All:
                    ids = owned;
                    ids.insert(targeted.begin(), targeted.end());
                    break;
                default:
                    break;
            }
            out[i].assign(ids.begin(), ids.end());
        }
        return out;
    }

    void applyMap(std::vector<ObjectRecord>& records, IDMap& map) {
        for (auto& record : records) {
            visitIDs(record, [&](ID type, int id, bool) {
                auto& ids = map[index(type)];
                auto it = ids.find(id);
                return it == ids.end() ? id : it->second;
            });
        }
    }

    void markUsed(ObjectRecord& record, UsedIDs& used) {
        visitIDs(record, [&](ID type, int id, bool) {
            used[index(type)].insert(id);
            return id;
        });
    }

    static std::vector<int> freeIDs(std::unordered_set<int>& taken, size_t count, int low, int high, bool consecutive) {
        std::vector<int> out;

        for (int id = low; id <= high && out.size() < count; id++) {
            if (!taken.contains(id)) out.push_back(id);
            else if (consecutive) out.clear();
        }
        return out;
    }

    geode::Result<IDMap> allocate(PerIDType<std::vector<int>>& wanted, UsedIDs& used, Options& options) {
        IDMap map;

        for (auto type : kIDs) {
            size_t i = index(type);
            auto& old = wanted[i];
            if (old.empty()) continue;

            auto& remap = options[type];
            auto fresh = freeIDs(used[i], old.size(), std::max(1, remap.m_offset), maxID(type), remap.m_consecutive);

            if (fresh.size() < old.size()) {
                return Err(fmt::format("Not enough free {} IDs (need {}{})", IDName(type), old.size(), remap.m_consecutive ? " in a row" : ""));
            }

            for (size_t j = 0; j < old.size(); j++) {
                map[i][old[j]] = fresh[j];
                used[i].insert(fresh[j]);
            }
        }
        return Ok(map);
    }

}