#include <Geode/Geode.hpp>

using namespace geode::prelude;

#include "../BBH/BetterBH.hpp"

#include <Geode/modify/LevelEditorLayer.hpp>
class $modify(MyLevelEditorLayer, LevelEditorLayer) {
    bool init(GJGameLevel* level, bool noUI) {
        BBHManager::get().clearUndoState();
        return LevelEditorLayer::init(level, noUI);
    }

    void undoLastAction() {
        auto& bbh = BBHManager::get();
        bool paired = bbh.isPairedUndo(m_undoObjects ? m_undoObjects->lastObject() : nullptr);

        LevelEditorLayer::undoLastAction();
        if (!paired) return;

        LevelEditorLayer::undoLastAction();
        bbh.markRedo(m_redoObjects ? m_redoObjects->lastObject() : nullptr);
    }

    void redoLastAction() {
        auto& bbh = BBHManager::get();
        bool paired = bbh.isPairedRedo(m_redoObjects ? m_redoObjects->lastObject() : nullptr);

        LevelEditorLayer::redoLastAction();
        if (!paired) return;

        LevelEditorLayer::redoLastAction();
        bbh.markUndo(m_undoObjects ? m_undoObjects->lastObject() : nullptr);
    }
};