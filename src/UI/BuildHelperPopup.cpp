#include "BuildHelperPopup.hpp"

#include <Geode/Geode.hpp>

using namespace geode::prelude;

#include <string_view>

#include "../../include/Types.hpp"

BuildHelperPopupSprite* BuildHelperPopupSprite::create(
    CCSize size,
    CCSprite* mainSprite,
    const char* mainLabel,
    std::vector<std::string> cells,
    MainCallback mainCallback,
    CellCallback cellCallback,
    EditCallback editCallback
) {
    auto ret = new BuildHelperPopupSprite();
    if (ret->init(size, mainSprite, mainLabel, std::move(cells), std::move(mainCallback), std::move(cellCallback), std::move(editCallback))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool BuildHelperPopupSprite::init(
    CCSize size,
    CCSprite* mainSprite,
    const char* mainLabel,
    std::vector<std::string> cells,
    MainCallback mainCallback,
    CellCallback cellCallback,
    EditCallback editCallback
) {
    if (!CCNode::init()) return false;

    //Stored before resizeNode which creates the buttons that call them
    this->m_mainCallback = std::move(mainCallback);
    this->m_cellCallback = std::move(cellCallback);
    this->m_editCallback = std::move(editCallback);

    this->setAnchorPoint({0.5f, 0.5f});

    this->m_content = CCNode::create();
    this->m_content->setAnchorPoint({0.5f, 0.5f});

    //Positions and scales are all set in resizeNode; added in draw order
    this->m_background = geode::NineSlice::create("GJ_square05.png");
    this->m_background->setID("background");
    this->m_content->addChild(this->m_background);

    if (mainSprite) {
        this->m_mainSprite = mainSprite;
        this->m_mainSpriteScale = mainSprite->getScale(); //resizeNode overwrites the scale so keep the one it came with
        this->m_mainSprite->setID("main-sprite");
        this->m_content->addChild(this->m_mainSprite);
    }

    this->m_mainLabel = geode::Label::create(mainLabel, "bigFont.fnt");
    this->m_mainLabel->setID("main-label");
    this->m_content->addChild(this->m_mainLabel);

    //Buttons are made in updateCells once their size is known
    for (auto& text : cells) {
        Cell cell;
        cell.m_text = std::move(text);
        this->m_cells.push_back(std::move(cell));
    }

    this->resizeNode(size);

    return true;
}

//Whole buncha bullshit
void BuildHelperPopupSprite::resizeNode(CCSize size) {
    float padding = std::min(6.0f, std::min(size.width, size.height) * 0.1f);
    float colGap = 3, cellGap = 2;

    this->setContentSize(size);
    this->m_content->setContentSize(size);
    this->m_background->setContentSize(size);
    this->m_background->setPosition({size.width / 2, size.height / 2});

    //Area inside the boxs edge
    float innerWidth = size.width - padding * 2;
    float innerHeight = size.height - padding * 2;

    //Cells are squares stacked down the right side
    float cellCount = static_cast<float>(this->m_cells.size());
    float cellSize = cellCount > 0 ? (innerHeight - cellGap * (cellCount - 1)) / cellCount : 0;
    float mainWidth = cellCount > 0 ? innerWidth - cellSize - colGap : innerWidth;

    this->m_mainRect = {padding, padding, mainWidth, innerHeight};

    //Bottom 30% of the main area holds the label, the rest the sprite; label only fills it all
    float labelHeight = innerHeight * (this->m_mainSprite ? 0.3f : 1);
    this->m_mainLabel->setLimitLabelWidth(mainWidth, 0.75f, 0.1f);
    this->m_mainLabel->setPosition({padding + mainWidth / 2, padding + labelHeight / 2});

    if (this->m_mainSprite) {
        float spriteBottom = padding + labelHeight;
        float spriteHeight = innerHeight - labelHeight;
        limitNodeSize(this->m_mainSprite, {mainWidth, spriteHeight}, this->m_mainSpriteScale, 0.1f);
        this->m_mainSprite->setPosition({padding + mainWidth / 2, spriteBottom + spriteHeight / 2});
    }

    //Top to bottom
    for (int i = 0; i < this->m_cells.size(); i++) {
        this->m_cells[i].m_rect = {
            size.width - padding - cellSize,
            size.height - padding - cellSize - i * (cellSize + cellGap),
            cellSize,
            cellSize
        };
    }

    this->refresh();
    this->updateCells();
    this->placeEditToggler(cellCount > 0 ? cellSize * 0.8f : innerHeight * 0.25f);
}

void BuildHelperPopupSprite::placeEditToggler(float size) {
    if (!this->m_editCallback) return;

    if (!this->m_editToggler) {
        this->m_editToggler = geode::Toggler::createWithStandardSprites(
            [this](geode::Toggler*, bool) {
                if (this->m_editCallback) this->m_editCallback();
            }
        );
        this->m_editToggler->setID("edit-toggler");
        this->m_editToggler->setAnchorPoint({0.5f, 0.5f});

        //It sits on top of the main button so it gets the touch first and keeps it
        this->m_editToggler->setTouchPriority(this->m_mainButton->getTouchPriority() - 1);
        this->m_editToggler->setSwallowTouches(true);
        this->m_editToggler->setDragCancelDistance(10.f);
        this->m_mainButton->addChild(this->m_editToggler, 1);
    }

    //Fit it in a size x size square
    auto togglerSize = this->m_editToggler->getContentSize();
    float scale = size / std::max(togglerSize.width, togglerSize.height);
    this->m_editToggler->setScale(scale);

    //Top left of the main area, in main button space
    float inset = 2;
    this->m_editToggler->setPosition({
        inset + size / 2,
        this->m_mainRect.size.height - inset - size / 2
    });
    this->m_editToggler->setToggled(this->m_editSelected);
}

void BuildHelperPopupSprite::setEditSelected(bool selected) {
    this->m_editSelected = selected;
    if (this->m_editToggler) this->m_editToggler->setToggled(selected);
}

CCSprite* BuildHelperPopupSprite::makeCellSprite(int index, bool on) {
    auto& cell = this->m_cells[index];
    CCSize size = cell.m_rect.size;

    auto content = CCNode::create();
    content->setContentSize(size);

    //Button texture stretched to fill the cell
    auto box = CCSprite::create(on ? "GJ_button_01.png" : "geode.loader/GE_button_05.png");
    if (!box) return nullptr;
    box->setScaleX(size.width / box->getContentWidth());
    box->setScaleY(size.height / box->getContentHeight());
    box->setPosition({size.width / 2, size.height / 2});
    content->addChild(box);

    auto label = geode::Label::create(cell.m_text, "bigFont.fnt");
    label->setLimitLabelWidth(size.width * 0.6f, 0.6f, 0.1f);
    label->setPosition({size.width / 2, size.height / 2});
    content->addChild(label);

    //Flattened so the cell fades evenly too
    return flattenNode(content);
}

void BuildHelperPopupSprite::updateCells() {
    for (size_t i = 0; i < this->m_cells.size(); ++i) {
        auto& cell = this->m_cells[i];

        auto offSprite = this->makeCellSprite(i, false);
        auto onSprite = this->makeCellSprite(i, true);
        if (!offSprite || !onSprite) continue;

        if (!cell.m_toggler) {
            cell.m_toggler = geode::Toggler::create(
                offSprite,
                onSprite,
                [this, i](geode::Toggler*, bool) {
                if (this->m_cellCallback) this->m_cellCallback(i);
                }
            );

            cell.m_toggler->setID(fmt::format("cell-{}", i));
            cell.m_toggler->setAnchorPoint({0.5f, 0.5f});
            cell.m_toggler->setSwallowTouches(false);
            cell.m_toggler->setDragCancelDistance(10.f);
            this->m_mainButton->addChild(cell.m_toggler, 1);

        } else {
            cell.m_toggler->setOffNode(offSprite);
            cell.m_toggler->setOnNode(onSprite);
        }

        //Main button space starts at the main area's corner
        cell.m_toggler->setPosition({
            cell.m_rect.getMidX() - this->m_mainRect.origin.x,
            cell.m_rect.getMidY() - this->m_mainRect.origin.y
        });
    }

    this->showCellStates();
}

void BuildHelperPopupSprite::showCellStates() {
    for (size_t i = 0; i < this->m_cells.size(); ++i) {
        if (auto toggler = this->m_cells[i].m_toggler)
            toggler->setToggled(static_cast<int>(i) == this->m_selectedCell);
    }

    this->setActive(this->m_active); //the shown sprites may have changed
}

void BuildHelperPopupSprite::setSelectedCell(int index) {
    this->m_selectedCell = index;
    this->showCellStates();
}

void BuildHelperPopupSprite::refresh() {
    auto flattened = flattenNode(this->m_content);
    if (!flattened) return;
    this->m_flattened = flattened;
    this->m_flattened->setID("flattened");

    if (!this->m_mainButton) {
        this->m_mainButton = geode::Button::createWithNode(this->m_flattened, [this](geode::Button*) {
            if (this->m_mainCallback) this->m_mainCallback();
        });
        this->m_mainButton->setID("main-button");
        this->m_mainButton->setScaleMultiplier(1.05f);
        this->m_mainButton->setAnchorPoint({0.5f, 0.5f});
        this->m_mainButton->setSwallowTouches(false);
        this->m_mainButton->setDragCancelDistance(10.f);
        this->addChild(this->m_mainButton);
    } else {
        this->m_mainButton->setDisplayNode(this->m_flattened);
    }

    //Touch area is only the main part
    auto size = this->getContentSize();
    this->m_mainButton->setContentSize(this->m_mainRect.size);
    this->m_mainButton->setPosition({this->m_mainRect.getMidX(), this->m_mainRect.getMidY()});
    this->m_flattened->setPosition({
        size.width / 2 - this->m_mainRect.origin.x,
        size.height / 2 - this->m_mainRect.origin.y
    });

    this->setActive(this->m_active);
}

//Greyed out and faded when inactive
static void applyActiveLook(CCNode* node, bool active) {
    auto rgba = typeinfo_cast<CCRGBAProtocol*>(node);
    if (!rgba) return;
    rgba->setColor(active ? ccColor3B{255, 255, 255} : ccColor3B{120, 120, 120});
    rgba->setOpacity(active ? 255 : 160);
}

void BuildHelperPopupSprite::setActive(bool active) {
    this->m_active = active;

    //Each part is one flattened texture so each dims evenly
    if (this->m_flattened) applyActiveLook(this->m_flattened, active);
    for (auto& cell : this->m_cells) {
        if (!cell.m_toggler) continue;

        //Both since either can be the one shown
        applyActiveLook(cell.m_toggler->getOffNode(), active);
        applyActiveLook(cell.m_toggler->getOnNode(), active);
    }
}








BuildHelperPopup* BuildHelperPopup::create(CCArray* selection, geode::Function<void()> vanilla) {
    auto ret = new BuildHelperPopup();
    if (ret->init(selection, std::move(vanilla))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool BuildHelperPopup::init(CCArray* selection, geode::Function<void()> vanilla) {
    if (!geode::Popup::init({500, 270})) return false;

    this->setID("bbh-popup"_spr);
    CCSize scrollSize = {190, 170};

    this->m_vanilla = std::move(vanilla);
    
    this->m_selection = selection;
    auto applyButton = geode::Button::createWithNode(
        ButtonSprite::create("Apply"),
        [this](geode::Button*) {
            if (auto res = BBHManager::get().buildHelper(this->m_selection); res.isErr()) {
                Notification::create(res.unwrapErr(), NotificationIcon::Error)->show();
                return;
            }
            this->onClose(nullptr);
        }
    );
    applyButton->setID("apply-button");
    this->m_buttonMenu->addChildAtPosition(applyButton, Anchor::Bottom, {-5, 28});

    auto vanillaApplyButton = geode::Button::createWithNode(
        ButtonSprite::create("Vanilla"),
        [this](geode::Button*) {
            if (this->m_vanilla) this->m_vanilla();
            this->onClose(nullptr);
        }
    );
    vanillaApplyButton->setID("vanilla-apply-button");
    this->m_buttonMenu->addChildAtPosition(vanillaApplyButton, Anchor::Bottom, {-155, 28});

    auto scrollBG = geode::NineSlice::create("square02b_001.png");
    scrollBG->setID("scroll-bg");
    scrollBG->setColor({0, 0, 0});
    scrollBG->setOpacity(150);
    scrollBG->setContentSize({scrollSize.width + 5, scrollSize.height});
    this->m_mainLayer->addChildAtPosition(scrollBG, Anchor::Right, {-120, 0});


    this->m_buttonScrollLayer = ScrollLayer::create(scrollSize);
    this->m_buttonScrollLayer->setID("button-scroll-layer");
    this->m_buttonScrollLayer->ignoreAnchorPointForPosition(false);
    this->m_buttonScrollLayer->setAnchorPoint({0.5f, 0.5f});
    this->m_mainLayer->addChildAtPosition(this->m_buttonScrollLayer, Anchor::Right, {-120, 0});

    auto scrollBar = geode::Scrollbar::create(this->m_buttonScrollLayer);
    scrollBar->setID("scrollbar");
    this->m_mainLayer->addChildAtPosition(scrollBar, Anchor::Right, {-15, 0});


    this->m_scrollButtonMenu = CCMenu::create();
    this->m_scrollButtonMenu->setID("scroll-button-menu");
    this->m_scrollButtonMenu->ignoreAnchorPointForPosition(false);
    this->m_scrollButtonMenu->setContentSize({scrollSize.width - 10, 0});
    this->m_scrollButtonMenu->setLayout(
        RowLayout::create()
            ->setGap(m_gap)
            ->setGrowCrossAxis(true)
            ->setAutoScale(false)
            ->setAxisAlignment(AxisAlignment::Center)
    );
    this->m_buttonScrollLayer->m_contentLayer->addChild(this->m_scrollButtonMenu);



    for (auto type : bbh::kIDs) {
        if (type == bbh::ID::eCount) continue;
        this->createAndAddButton(type);
    }
    this->updateEntries();
    this->m_scrollButtonMenu->updateLayout();


    auto content = this->m_buttonScrollLayer->m_contentLayer;
    float height = std::max(this->m_scrollButtonMenu->getContentHeight() + 10, scrollSize.height);
    content->setContentSize({scrollSize.width, height});
    this->m_scrollButtonMenu->setAnchorPoint({0.5f, 1.f});
    this->m_scrollButtonMenu->setPosition({scrollSize.width / 2, height - 5});
    this->m_buttonScrollLayer->scrollToTop();


    auto resetButton = geode::Button::createWithNode(
        ButtonSprite::create("Reset"),
        [this](geode::Button* sender) {
            auto& manager = BBHManager::get();
            manager.m_settings.m_options = bbh::Options::defaults();
            manager.save();
            this->updateEntries();
            this->updateEditing();
            this->m_preserveParentToggle->setToggled(manager.m_settings.m_options.m_preserveParentGroups);
        }
    );
    resetButton->setID("reset-button");
    this->m_buttonMenu->addChildAtPosition(resetButton, Anchor::BottomRight, {-120, 28});


    auto parentLabel = geode::Label::create("Preserve parent groups", "bigFont.fnt");
    parentLabel->setLimitLabelWidth(200);
    parentLabel->setAnchorPoint({0, 0.5f});
    this->m_buttonMenu->addChildAtPosition(parentLabel, Anchor::Left, {55, 30});
    this->m_preserveParentToggle = geode::Toggler::createWithStandardSprites(
        [this](geode::Toggler* sender, bool toggled) {
            auto& manager = BBHManager::get();
            manager.m_settings.m_options.m_preserveParentGroups = toggled;
            manager.save();
        }
    );
    this->m_preserveParentToggle->setID("preserve-parent-toggle");
    this->m_preserveParentToggle->setToggled(BBHManager::get().m_settings.m_options.m_preserveParentGroups);
    this->m_buttonMenu->addChildAtPosition(this->m_preserveParentToggle, Anchor::Left, {30, 30});


    //Preview of what will be remapped
    auto infoBoxBG = geode::NineSlice::create("square02b_001.png");
    infoBoxBG->setID("info-box-bg");
    infoBoxBG->setColor({0, 0, 0});
    infoBoxBG->setOpacity(150);
    infoBoxBG->setContentSize({255, 30});
    this->m_mainLayer->addChildAtPosition(infoBoxBG, Anchor::Left, {140, 70});

    this->m_previewLabel = geode::Label::create("", "chatFont.fnt");
    this->m_previewLabel->setID("preview-label");
    this->m_mainLayer->addChildAtPosition(this->m_previewLabel, Anchor::Left, {140, 70});


    //Per-type settings for the last clicked type
    this->m_editingLabel = geode::Label::create("", "goldFont.fnt");
    this->m_editingLabel->setID("editing-label");
    this->m_editingLabel->setAnchorPoint({0, 0.5f});
    this->m_mainLayer->addChildAtPosition(this->m_editingLabel, Anchor::Left, {20, 0});

    auto offsetLabel = geode::Label::create("Offset", "bigFont.fnt");
    offsetLabel->setID("offset-label");
    offsetLabel->setScale(0.4f);
    offsetLabel->setAnchorPoint({0, 0.5f});
    this->m_mainLayer->addChildAtPosition(offsetLabel, Anchor::Left, {20, -25});

    this->m_offsetInput = geode::TextInput::create(60, "1");
    this->m_offsetInput->setID("offset-input");
    this->m_offsetInput->setCommonFilter(CommonFilter::Uint);
    this->m_offsetInput->setMaxCharCount(10);
    this->m_offsetInput->setScale(0.7f);
    this->m_offsetInput->setCallback([this](std::string text) {
        //Empty or 0 while typing counts as 1, the lowest ID
        int offset = utils::numFromString<int>(text).unwrapOr(1);
        offset = std::clamp(offset, 1, bbh::maxID(this->m_editing));

        auto& manager = BBHManager::get();
        manager.m_settings.m_options[this->m_editing].m_offset = offset;
        manager.save();
    });
    this->m_mainLayer->addChildAtPosition(this->m_offsetInput, Anchor::Left, {95, -25});

    this->m_consecutiveToggle = geode::Toggler::createWithStandardSprites(
        [this](geode::Toggler* sender, bool toggled) {
            auto& manager = BBHManager::get();
            manager.m_settings.m_options[this->m_editing].m_consecutive = toggled;
            manager.save();
        }
    );
    this->m_consecutiveToggle->setID("consecutive-toggle");
    this->m_consecutiveToggle->setScale(0.6f);
    this->m_buttonMenu->addChildAtPosition(this->m_consecutiveToggle, Anchor::Left, {150, -25});

    auto consecutiveLabel = geode::Label::create("Consecutive", "bigFont.fnt");
    consecutiveLabel->setID("consecutive-label");
    consecutiveLabel->setScale(0.4f);
    consecutiveLabel->setAnchorPoint({0, 0.5f});
    this->m_mainLayer->addChildAtPosition(consecutiveLabel, Anchor::Left, {167, -25});

    this->updateEditing();
    this->updatePreview();




    auto infoButton = geode::Button::createWithNode(
        CCSprite::createWithSpriteFrameName("GJ_infoIcon_001.png"),
        [this](geode::Button* sender) {
            auto popup = MDPopup::create(
                "Build Helper Help",
                "\xC2\xA0\n\n"
                "Remaps the IDs of the selected objects to <cg>unused</c> ones, so a copy doesn't interfere with the original.\n\n"
                "## ID Types\n\n"
                "<cy>Click an ID type</c> to turn it on or off.\n\n"
                "<cy>O / T / A</c> choose which IDs of that type get remapped:\n\n"
                "- <cl>Owned</c>: IDs on the objects (a block in group 1)\n"
                "- <cl>Target</c>: IDs the objects point at (a move trigger targeting group 1)\n"
                "- <cl>All</c>: both\n\n"
                "<cy>None</c> pauses all remapping and remembers your choices. "
                "Clicking another type while None is on turns None off and enables only that type.\n\n"
                "## Per Type\n\n"
                "These change the ID type of the type you choose with the checkbox on the top left corner of each.\n\n"
                "<cy>Offset</c>: the lowest ID new values can use. With an offset of <cl>100</c>, groups are remapped to 100 or higher.\n\n"
                "<cy>Consecutive</c>: new IDs must be next to each other (10, 11, 12), skipping gaps between used IDs.\n\n"
                "## Options\n\n"
                "<cy>Preserve Parent Groups</c>: the copy becomes the parent of its new groups. "
                "Off: copies aren't parents, like vanilla.\n\n"
                "<cy>Reset</c>: restores the default settings.",
                "OK"
            );

            //Bug causes text to disappear too early when scrolling
            auto area = popup->m_mainLayer->getChildByType<MDTextArea>(0);
            auto content = area ? area->getScrollLayer()->m_contentLayer->getChildByType<CCMenu>(0) : nullptr;
            if (content) {
                for (auto child : CCArrayExt<CCNode*>(content->getChildren())) {
                    if (auto label = typeinfo_cast<CCLabelBMFont*>(child)) {
                        label->setAnchorPoint({0, 0});
                    }
                }
            }
            popup->show();
        }
    );
    infoButton->setID("info-button");
    infoButton->setZOrder(10);
    this->m_buttonMenu->addChildAtPosition(infoButton, Anchor::TopRight);

    this->setTitle("Build Helper");

    return true;
}

//Policy buttons in the right column, top to bottom
static std::array policyButtons = {bbh::Policy::Owned, bbh::Policy::Target, bbh::Policy::All};


void BuildHelperPopup::createAndAddButton(bbh::ID type) {
    CCSprite* sprite = nullptr;

    switch (type) {
        case bbh::ID::Area:
        sprite = CCSprite::createWithSpriteFrameName("edit_eAreaMoveBtn_001.png");
        break;

        case bbh::ID::Collision: {
            auto label = CCLabelBMFont::create("0", "bigFont.fnt");
            label->setScale(0.5f);

            sprite = CCSprite::createWithSpriteFrameName("edit_eCollisionBlock01_001.png");
            sprite->addChildAtPosition(label, Anchor::Center);
            break;
        }

        case bbh::ID::Control:
        sprite = CCSprite::createWithSpriteFrameName("edit_eStopMoverBtn_001.png");
        break;

        case bbh::ID::Enter:
        sprite = CCSprite::createWithSpriteFrameName("edit_eEnterScaleBtn_001.png");
        break;

        case bbh::ID::Force:
        sprite = CCSprite::createWithSpriteFrameName("edit_eForceBlock01_001.png");
        break;

        case bbh::ID::Gradient:
        sprite = CCSprite::createWithSpriteFrameName("edit_eGradientBtn_001.png");
        break;

        case bbh::ID::Group:
        sprite = CCSprite::createWithSpriteFrameName("edit_eMoveComBtn_001.png");
        break;

        case bbh::ID::Item:
        sprite = CCSprite::createWithSpriteFrameName("edit_eItemEditBtn_001.png");
        break;

        case bbh::ID::Keyframe:
        sprite = CCSprite::createWithSpriteFrameName("keyframeIcon_001.png");
        break;

        case bbh::ID::Link:
        sprite = CCSprite::createWithSpriteFrameName("gj_linkEnableBtn_001.png");
        break;

        case bbh::ID::SFXGroup:
        sprite = CCSprite::createWithSpriteFrameName("edit_eSFXBtn_001.png");
        break;

        case bbh::ID::SFXUnique:
        sprite = CCSprite::createWithSpriteFrameName("GJ_sfxIcon_001.png");
        sprite->setScale(1.5f);
        break;

        case bbh::ID::Timer:
        sprite = CCSprite::createWithSpriteFrameName("edit_eTimeBtn_001.png");
        break;

        //IDK why you would want this but you can do it if you want!!!
        case bbh::ID::None:
        sprite = CCSprite::createWithSpriteFrameName("edit_eeNoneBtn_001.png");
        break;
    }


    //Entry size from how many fit per row
    float rowWidth = this->m_scrollButtonMenu->getContentWidth();
    float width = (rowWidth - m_gap * (m_perRow - 1)) / m_perRow;
    CCSize size = {width, width * m_entryAspect};

    //One cell per policy
    std::vector<std::string> cells;
    if (type != bbh::ID::None) {
        for (auto policy : policyButtons) {
            cells.emplace_back(magic_enum::enum_name(policy).substr(0, 1));
        }
    }

    auto entry = BuildHelperPopupSprite::create(
        size, sprite, bbh::IDName(type).c_str(), std::move(cells),
        [this, type] { this->onEntryClicked(type); },
        [this, type](size_t index) { this->onPolicyClicked(type, policyButtons[index]); },
        //None has no offset or consecutive, so no edit box
        type == bbh::ID::None
            ? BuildHelperPopupSprite::EditCallback()
            : BuildHelperPopupSprite::EditCallback([this, type] { this->setEditing(type); })
    );
    entry->setID(fmt::format("{}-entry", bbh::IDName(type)));
    this->m_entries[static_cast<size_t>(type)] = entry;
    this->m_scrollButtonMenu->addChild(entry);
}

//Policy a type gets when it's switched on - its default, or Owned for types that default to Off
static bbh::Policy onPolicy(bbh::ID type) {
    auto policy = bbh::Options::defaults()[type].m_policy;
    return policy == bbh::Policy::Off ? bbh::Policy::Owned : policy;
}

//Picking a type while None is active - None goes off and every other type is cleared
static void leaveNone(bbh::Options& options) {
    options[bbh::ID::None].m_policy = bbh::Policy::Off;
    for (auto type : bbh::kIDs) {
        if (type != bbh::ID::None) options[type].m_policy = bbh::Policy::Off;
    }
}

void BuildHelperPopup::onEntryClicked(bbh::ID type) {
    auto& manager = BBHManager::get();
    auto& options = manager.m_settings.m_options;

    if (type == bbh::ID::None) {
        auto& none = options[bbh::ID::None].m_policy;
        none = options.isNone() ? bbh::Policy::Off : onPolicy(bbh::ID::None);

    } else if (options.isNone()) {
        leaveNone(options);
        options[type].m_policy = onPolicy(type);

    } else {
        auto& policy = options[type].m_policy;
        policy = policy != bbh::Policy::Off ? bbh::Policy::Off : onPolicy(type);
    }

    this->updateEntries();
    this->setEditing(type);
    manager.save();
}

void BuildHelperPopup::onPolicyClicked(bbh::ID type, bbh::Policy policy) {
    auto& manager = BBHManager::get();
    auto& options = manager.m_settings.m_options;

    if (options.isNone()) {
        leaveNone(options);
        options[type].m_policy = policy;
    } else {
        //Clicking the selected policy turns the type off
        auto& current = options[type].m_policy;
        current = current == policy ? bbh::Policy::Off : policy;
    }

    this->updateEntries();
    this->setEditing(type);
    manager.save();
}

void BuildHelperPopup::updatePreview() {
    size_t objects = this->m_selection ? this->m_selection->count() : 0;
    std::string text;

    if (objects == 0) {
        text = "No objects selected";
    } else if (auto res = BBHManager::get().preview(this->m_selection, BBHManager::get().m_settings.m_options); res.isErr()) {
        text = res.unwrapErr();
    } else {
        //"12 objects: 3 Group, 1 Item"
        auto wanted = res.unwrap();
        std::vector<std::string> parts;
        for (auto type : bbh::kIDs) {
            size_t count = wanted[static_cast<size_t>(type)].size();
            if (count > 0) parts.push_back(fmt::format("{} {}", count, bbh::IDName(type)));
        }

        text = fmt::format("{} object{}: {}", objects, objects == 1 ? "" : "s",
            parts.empty() ? "nothing to remap" : utils::string::join(parts, ", "));
    }

    this->m_previewLabel->setString(text.c_str());
    this->m_previewLabel->setLimitLabelWidth(245, 0.5f, 0.1f);
}

void BuildHelperPopup::setEditing(bbh::ID type) {
    if (type == bbh::ID::None) return;     //None has no offset or consecutive
    this->m_editing = type;
    this->updateEditing();
}

void BuildHelperPopup::updateEditing() {
    auto& remap = BBHManager::get().m_settings.m_options[this->m_editing];

    this->m_editingLabel->setString(bbh::IDName(this->m_editing).c_str());
    this->m_editingLabel->setLimitLabelWidth(120, 0.6f, 0.1f);
    this->m_offsetInput->setString(utils::numToString(remap.m_offset));
    this->m_consecutiveToggle->setToggled(remap.m_consecutive);

    //Only the edited types box is checked. Also unchecks a box clicked while already checked
    for (auto type : bbh::kIDs) {
        if (auto entry = this->m_entries[static_cast<size_t>(type)]) entry->setEditSelected(type == this->m_editing);
    }
}

void BuildHelperPopup::updateEntries() {
    auto& options = BBHManager::get().m_settings.m_options;

    for (auto type : bbh::kIDs) {
        auto entry = this->m_entries[static_cast<size_t>(type)];
        if (!entry) continue;

        bool enabled = type == bbh::ID::None ? options.isNone() : options.isEnabled(type);

        //Only the selected policy lights up, and only while the type is on
        int selected = -1;
        for (size_t i = 0; i < entry->getCellCount(); ++i) {
            if (enabled && options[type].m_policy == policyButtons[i]) selected = static_cast<int>(i);
        }

        entry->setSelectedCell(selected);
        entry->setActive(enabled);
    }

    //Policies changed, so what gets remapped did too. The label doesn't exist yet on the first call from init
    if (this->m_previewLabel) this->updatePreview();
}

