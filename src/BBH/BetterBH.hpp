#pragma once

#include <Geode/Geode.hpp>

#include "Remap.hpp"

#include <unordered_set>

using namespace geode::prelude;

struct BBHSettings {
    bool m_legacy = false;                                //Use vanilla build helper
    bool m_automatic = false;                             //Remap on paste
    bbh::Options m_options = bbh::Options::defaults();    //BH options
};

class BBHManager {
public:
    static BBHManager& get() {
        static BBHManager instance;
        return instance;
    }

    Result<std::string> remap(std::string_view objects, bbh::Options& options);
    Result<CCArray*> buildHelper(CCArray* objects);
    Result<int> nextFree(bbh::ID type);

    //The old IDs of each type that buildHelper would remap without changing anything
    Result<bbh::PerIDType<std::vector<int>>> preview(CCArray* objects, bbh::Options& options);

    void load();
    void save();

    bool isPairedUndo(CCObject* top) {
        return (top && m_undoTriggers.contains(top));
    }

    bool isPairedRedo(CCObject* top) {
        return (top && m_redoTriggers.contains(top));
    }

    void markUndo(CCObject* top);
    void markRedo(CCObject* top);

    void clearUndoState();

    BBHSettings m_settings;

protected:
    Result<bbh::UsedIDs> scanLevel();


    std::unordered_set<CCObject*> m_undoTriggers;
    std::unordered_set<CCObject*> m_redoTriggers;
    std::vector<Ref<CCObject>> m_keepAlive;

    BBHManager() = default;
};