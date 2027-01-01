#pragma once

#include "Schema.hpp"

#include <array>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace bbh {

    //Record of an object before it gets pasted/remapped
    struct ObjectRecord {
        std::vector<std::pair<int, std::string>> m_properties;
        std::string m_raw;
        int m_objectID = 1;

        bool parsed() { return m_raw.empty(); }

        std::string* find(int key);
    };

    std::vector<ObjectRecord> parseObjects(std::string_view str);
    std::string serializeObjects(std::vector<ObjectRecord>& records);

    using IDVisitor = std::function<int(ID type, int id, bool defines)>;
    void visitIDs(ObjectRecord& record, IDVisitor func); //By value so a lambda can be passed straight in

    //Shorthand way to combine arrays and other values
    template <class T>
    using PerIDType = std::array<T, kIDCount>;

    struct IDUsage {
        PerIDType<std::set<int>> m_owned;       // = std::array<std::set<int>, kIDCount>;
        PerIDType<std::set<int>> m_targeted;    // = std::array<std::set<int>, kIDCount>;
    };

    IDUsage collectUsage(std::vector<ObjectRecord>& records);
    PerIDType<std::vector<int>> idsToRemap(IDUsage& usage, Options& options);

    using IDMap = PerIDType<std::unordered_map<int, int>>;
    void applyMap(std::vector<ObjectRecord>& records, IDMap& map);

    using UsedIDs = PerIDType<std::unordered_set<int>>;
    void markUsed(ObjectRecord& record, UsedIDs& used);

    geode::Result<IDMap> allocate(PerIDType<std::vector<int>>& wanted, UsedIDs& used, Options& options);

    int maxID(ID type);
}