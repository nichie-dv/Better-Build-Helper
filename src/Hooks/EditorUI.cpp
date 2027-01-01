#include <Geode/Geode.hpp>

using namespace geode::prelude;

#include "UI/BuildHelperPopup.hpp"


#include <Geode/modify/EditorUI.hpp>
class $modify(MyEditorUI, EditorUI) {
    struct Fields {
        bool m_usingVanilla = false;
        bool m_longPressed = false; //set by the commands window when the Build Helper button is held
    };

    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;
        m_fields->m_usingVanilla = Mod::get()->getSettingValue<bool>("use-vanilla-bh");

        //will show in the menu if not scheduled for later
        if (!Mod::get()->getSavedValue<bool>("first-message-shown")) {
            this->schedule(schedule_selector(MyEditorUI::showFirstMessage));
        }
        return true;
    }

    void showFirstMessage(float) {
        auto scene = m_editorLayer->getParent();
        if (!scene || CCDirector::get()->getRunningScene() != scene) return;

        this->unschedule(schedule_selector(MyEditorUI::showFirstMessage));

        std::string msg;
        #ifdef GEODE_IS_MOBILE
        msg = "Thank you for installing <co>Better Build Helper</c>! You can open the <co>Better Build Helper</c> settings menu by long pressing the Build Helper button.";
        #else
        msg = "Thank you for installing <co>Better Build Helper</c>! You can open the <co>Better Build Helper</c> settings menu by long pressing the Build Helper button or shift-clicking it.";
        #endif

        geode::createQuickPopup("Better Build Helper", msg, "OK", nullptr, [](FLAlertLayer*, bool) {
            Mod::get()->setSavedValue("first-message-shown", true);
        });
    }

    //Opens the settings popup for a selection
    void openBuildHelperPopup(CCArray* selection) {
        BuildHelperPopup::create(selection, [this] { EditorUI::dynamicGroupUpdate(false); })->show();
    }

    //The selected objects or the single selected object as an array. nullptr if nothing is selected
    CCArray* buildHelperSelection() {
        if (this->m_selectedObjects && this->m_selectedObjects->count() > 0) return this->m_selectedObjects;
        if (!this->m_selectedObject) return nullptr;

        auto selection = CCArray::create();
        selection->addObject(this->m_selectedObject);
        return selection;
    }

    void dynamicGroupUpdate(bool reGroup) {
        //ignore regroup command
        if (reGroup || m_fields->m_usingVanilla) {
            return EditorUI::dynamicGroupUpdate(reGroup);
        }

        //Release after a long press
        if (m_fields->m_longPressed) {
            m_fields->m_longPressed = false;
            return;
        }

        auto selection = this->buildHelperSelection();
        if (!selection) return EditorUI::dynamicGroupUpdate(reGroup);


        //Shift-click
        if (CCKeyboardDispatcher::get()->getShiftKeyPressed()) {
            return this->openBuildHelperPopup(selection);
        }

        //Normal click
        if (auto res = BBHManager::get().buildHelper(selection); res.isErr()) {
            Notification::create(res.unwrapErr(), NotificationIcon::Error)->show();
        }
    }
};


//the Build Helper button lives in the editor commands window which builds its buttons every time it opens
#include <Geode/modify/EditorCommandsPopup.hpp>
class $modify(MyEditorCommandsPopup, EditorCommandsPopup) {
    struct Fields {
        CCMenuItemSpriteExtra* m_bhButton = nullptr; //a child of this window, so it can't outlive it
        float m_holdTime = 0; //-1 = already opened the popup this press
        bool m_scheduled = false;
    };

    void onBuildWindowContent() {
        m_fields->m_bhButton = nullptr; //rebuilding deletes the old buttons
        EditorCommandsPopup::onBuildWindowContent();

        //each command button is tagged with its EditorCommand
        for (auto button : CCArrayExt<CCNode*>(m_scrollContentMenu->getChildren())) {
            if (button->getTag() == static_cast<int>(EditorCommand::BuildHelper)) {
                m_fields->m_bhButton = typeinfo_cast<CCMenuItemSpriteExtra*>(button);
                break;
            }
        }

        if (!m_fields->m_bhButton) {
            log::warn("Couldn't find the Build Helper button, long press won't work");
            return;
        }
        m_fields->m_bhButton->setID("build-helper-button"_spr);

        //Runs only while this window exists
        if (!m_fields->m_scheduled) {
            m_fields->m_scheduled = true;
            this->schedule(schedule_selector(MyEditorCommandsPopup::checkHold));
        }
    }

    //this sucks im sorry
    void checkHold(float dt) {
        auto button = m_fields->m_bhButton;
        auto ui = static_cast<MyEditorUI*>(m_editorUI);

        if (!button || !button->isSelected()) {
            m_fields->m_holdTime = 0;
            return;
        }

        if (m_fields->m_holdTime == 0) ui->m_fields->m_longPressed = false;
        if (m_fields->m_holdTime < 0) return;

        m_fields->m_holdTime += dt;
        if (m_fields->m_holdTime >= Mod::get()->getSettingValue<float>("hold-time")) {
            m_fields->m_holdTime = -1;
            ui->m_fields->m_longPressed = true;
            ui->openBuildHelperPopup(ui->buildHelperSelection());
        }
    }
};