#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Toggler.hpp>

#include "../BBH/BetterBH.hpp"
#include "../../include/Types.hpp"

using namespace geode::prelude;


//One entry drawn as a single texture: icon and label on the left, optional cells stacked on the right
class BuildHelperPopupSprite : public CCNode {
public:
    using MainCallback = geode::Function<void()>;                  //Main part (icon and label) clicked
    using CellCallback = geode::Function<void(size_t index)>;      //Cell toggler clicked, with its index
    using EditCallback = geode::Function<void()>;                  //Edit box in the top left clicked

    static BuildHelperPopupSprite* create(
        CCSize size,
        CCSprite* mainSprite,
        const char* mainLabel,
        std::vector<std::string> cells,
        MainCallback mainCallback,
        CellCallback cellCallback = nullptr,
        EditCallback editCallback = nullptr     //no edit box without one
    );

    void resizeNode(CCSize size);

    //Greys the whole entry out when inactive
    void setActive(bool active);
    //Highlights one cell, -1 for none
    void setSelectedCell(int index);
    //Checks the edit box
    void setEditSelected(bool selected);

    size_t getCellCount() { return m_cells.size(); }



protected:
    bool init(
        CCSize size,
        CCSprite* mainSprite,
        const char* mainLabel,
        std::vector<std::string> cells,
        MainCallback mainCallback,
        CellCallback cellCallback,
        EditCallback editCallback
    );

    static CCSprite* flattenNode(CCNode* node) {
        auto size = node->getContentSize();
        //create takes ints; truncating would cut rows off the top, so round up
        auto rt = CCRenderTexture::create(std::ceil(size.width), std::ceil(size.height));
        if (!rt) return nullptr;

        //draw it with its bottom-left at (0, 0)
        auto oldPos = node->getPosition();
        auto oldScale = node->getScale();
        auto anchor = node->getAnchorPoint();
        node->setScale(1.f);
        node->setPosition(node->isIgnoreAnchorPointForPosition()
            ? CCPoint{0, 0}
            : CCPoint{size.width * anchor.x, size.height * anchor.y});

        rt->begin();
        node->visit();
        rt->end();

        node->setPosition(oldPos);
        node->setScale(oldScale);

        auto sprite = CCSprite::createWithTexture(rt->getSprite()->getTexture());

        sprite->setFlipY(true);
        return sprite;
    }

    void refresh();

    Ref<CCNode> m_content;                      //unflattened original
    CCSprite* m_flattened = nullptr;            //what is actually shown
    geode::NineSlice* m_background = nullptr;
    bool m_active = true;

    CCSprite* m_mainSprite = nullptr;
    float m_mainSpriteScale = 1;                //largest scale resizeNode will use for it
    geode::Label* m_mainLabel = nullptr;
    CCRect m_mainRect;

    //Shows the flattened entry
    geode::Button* m_mainButton = nullptr;
    MainCallback m_mainCallback;

    //Cells are togglers on the entry
    struct Cell {
        geode::Toggler* m_toggler = nullptr;
        std::string m_text;
        CCRect m_rect;
    };

    std::vector<Cell> m_cells;
    int m_selectedCell = -1;
    CellCallback m_cellCallback;

    //Picks this type for the offset/consecutive controls
    geode::Toggler* m_editToggler = nullptr;
    bool m_editSelected = false;
    EditCallback m_editCallback;

    void placeEditToggler(float size);                  //Makes the edit box once and puts it in the top left

    CCSprite* makeCellSprite(int index, bool on);       //Button texture + letter for one cell, flattened
    void updateCells();                                 //Rebuilds both sprites of every cell and places its toggler
    void showCellStates();                              //Toggles each cell to match the selection
};


class BuildHelperPopup : public geode::Popup {
public:
    static BuildHelperPopup* create(CCArray* selection, geode::Function<void()> vanilla);

protected:
    bool init(CCArray* selection, geode::Function<void()> vanilla);

    void createAndAddButton(bbh::ID type);
    void onEntryClicked(bbh::ID type);                          //Main button
    void onPolicyClicked(bbh::ID type, bbh::Policy policy);     //pick a policy
    void updateEntries();                                       //Sets every entry's look from the saved options

    void setEditing(bbh::ID type);  //Picks which type the offset/consecutive controls change
    void updateEditing();           //Sets the offset/consecutive controls and edit boxes from the saved options
    void updatePreview();           //Shows how many IDs of each type the selection would remap

    //Grid settings: entry width is derived from how many fit per row
    int m_perRow = 1;
    float m_gap = 5;
    float m_entryAspect = 0.4f; //height / width

    CCMenu* m_scrollButtonMenu = nullptr;
    ScrollLayer* m_buttonScrollLayer = nullptr;

    //Entry for each ID type, so its look can be updated from the settings
    std::array<BuildHelperPopupSprite*, bbh::kIDCount> m_entries{};

    Ref<CCArray> m_selection;

    //Per-type settings for the last clicked type
    bbh::ID m_editing = bbh::ID::Group;
    geode::Label* m_editingLabel = nullptr;
    geode::TextInput* m_offsetInput = nullptr;
    geode::Toggler* m_consecutiveToggle = nullptr;

    geode::Toggler* m_preserveParentToggle = nullptr;   //kept so Reset can update it
    geode::Label* m_previewLabel = nullptr;             //inside the preview box

    geode::Function<void()> m_vanilla;
};