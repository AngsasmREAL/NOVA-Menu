#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/ListView.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/MenuLayer.hpp>

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace {

struct FeatureDef {
    char const* id;
    char const* title;
    char const* category;
    char const* description;
    bool implemented;
    bool hasSettings;
};

std::vector<FeatureDef> const& features() {
    static std::vector<FeatureDef> const value = {
        {"noclip", "NoClip", "Gameplay", "Ignore solid blocks and hazard collisions.", true, true},
        {"show-hitboxes", "Show Hitboxes", "Gameplay", "Use Geometry Dash's built-in hitbox display.", true, true},
        {"hide-player", "Hide Player", "Gameplay", "Hide the player sprite without changing collisions.", true, true},
        {"auto-safe-mode", "Auto Safe Mode", "Settings", "Automatically enter Practice Mode when a gameplay cheat is activated.", true, false},
        {"button-draggable", "Draggable Button", "Settings", "Allow the floating NOVA button to be moved by touch.", true, false},
        {"rgb-icons", "RGB Icons", "Cosmetics", "Animated RGB icon colours.", false, false},
        {"custom-trails", "Custom Trails", "Cosmetics", "Trail presets and colour controls.", false, false},
        {"death-effect", "Custom Death Effect", "Cosmetics", "Choose a custom death effect.", false, false},
        {"free-scroll", "Free Scroll", "Editor", "Expanded editor scrolling controls.", false, false},
        {"object-ids", "Show Object IDs", "Editor", "Display object IDs while editing.", false, false},
        {"trigger-view", "Show Triggers", "Editor", "Visualize trigger objects in the editor.", false, false},
        {"menu-theme", "Menu Theme", "Settings", "Choose a NOVA menu colour theme.", false, false},
    };
    return value;
}

std::vector<std::string> const& categories() {
    static std::vector<std::string> const value = {
        "All", "Gameplay", "Cosmetics", "Editor", "Settings"
    };
    return value;
}

bool saved(std::string const& key, bool fallback = false) {
    return Mod::get()->getSavedValue<bool>(key, fallback);
}

void save(std::string const& key, bool value) {
    Mod::get()->setSavedValue<bool>(key, value);
}

bool practiceOnly(std::string const& featureID) {
    return saved("practice-only-" + featureID, false);
}

bool featureEnabled(std::string const& featureID, bool defaultValue = false) {
    if (!saved(featureID, defaultValue)) {
        return false;
    }

    if (practiceOnly(featureID)) {
        auto* play = PlayLayer::get();
        return play && play->m_isPracticeMode;
    }

    return true;
}

bool isCheatEnabledOutsidePracticeOnly() {
    return (saved("noclip", false) && !practiceOnly("noclip")) ||
           (saved("show-hitboxes", false) && !practiceOnly("show-hitboxes"));
}

void applyAutoSafeMode() {
    if (!saved("auto-safe-mode", true) || !isCheatEnabledOutsidePracticeOnly()) {
        return;
    }

    if (auto* play = PlayLayer::get(); play && !play->m_isPracticeMode) {
        play->togglePracticeMode(true);
    }
}

void syncHitboxes() {
    static bool hasSynced = false;
    static bool lastValue = false;
    bool const enabled = featureEnabled("show-hitboxes");

    if (!hasSynced || enabled != lastValue) {
        GameManager::sharedState()->setGameVariable("0166", enabled);
        lastValue = enabled;
        hasSynced = true;
    }
}

bool containsInsensitive(std::string text, std::string query) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    std::transform(query.begin(), query.end(), query.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return text.find(query) != std::string::npos;
}

class FeatureSettingsPopup final : public Popup {
protected:
    std::string m_featureID;
    CCLabelBMFont* m_practiceLabel = nullptr;

    bool init(std::string const& featureID, std::string const& title, std::string const& description) {
        if (!Popup::init(300.f, 174.f)) {
            return false;
        }

        m_featureID = featureID;
        this->setTitle((title + " Settings").c_str());

        auto desc = CCLabelBMFont::create(description.c_str(), "chatFont.fnt");
        desc->setScale(0.58f);
        desc->setWidth(260.f);
        desc->setAlignment(kCCTextAlignmentCenter);
        desc->setPosition({150.f, 112.f});
        m_mainLayer->addChild(desc);

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        m_mainLayer->addChild(menu);

        m_practiceLabel = CCLabelBMFont::create("", "bigFont.fnt");
        m_practiceLabel->setScale(0.52f);
        auto practiceButton = CCMenuItemLabel::create(
            m_practiceLabel, this, menu_selector(FeatureSettingsPopup::onTogglePracticeOnly)
        );
        practiceButton->setPosition({150.f, 62.f});
        menu->addChild(practiceButton);
        this->refreshPracticeLabel();

        auto hint = CCLabelBMFont::create("When enabled, this feature only works in Practice Mode.", "chatFont.fnt");
        hint->setScale(0.48f);
        hint->setPosition({150.f, 34.f});
        m_mainLayer->addChild(hint);

        return true;
    }

    void refreshPracticeLabel() {
        bool const enabled = practiceOnly(m_featureID);
        m_practiceLabel->setString(enabled ? "PRACTICE ONLY: ON" : "PRACTICE ONLY: OFF");
    }

    void onTogglePracticeOnly(CCObject*) {
        bool const next = !practiceOnly(m_featureID);
        save("practice-only-" + m_featureID, next);
        applyAutoSafeMode();
        syncHitboxes();
        this->refreshPracticeLabel();
    }

public:
    static FeatureSettingsPopup* create(std::string const& featureID, std::string const& title, std::string const& description) {
        auto* popup = new FeatureSettingsPopup();
        if (popup && popup->init(featureID, title, description)) {
            popup->autorelease();
            return popup;
        }
        CC_SAFE_DELETE(popup);
        return nullptr;
    }
};

class NovaPopup final : public Popup {
protected:
    std::string m_category = "All";
    std::string m_search;
    ListView* m_categoryList = nullptr;
    ListView* m_featureList = nullptr;
    TextInput* m_searchInput = nullptr;

    bool init() {
        if (!Popup::init(468.f, 286.f)) {
            return false;
        }

        this->setTitle("NOVA MENU");

        auto tabsTitle = CCLabelBMFont::create("TABS", "goldFont.fnt");
        tabsTitle->setScale(0.48f);
        tabsTitle->setPosition({57.f, 231.f});
        m_mainLayer->addChild(tabsTitle);

        auto featuresTitle = CCLabelBMFont::create("FEATURES", "goldFont.fnt");
        featuresTitle->setScale(0.48f);
        featuresTitle->setPosition({164.f, 231.f});
        m_mainLayer->addChild(featuresTitle);

        m_searchInput = TextInput::create(270.f, "Search features...", "bigFont.fnt");
        m_searchInput->setPosition({316.f, 204.f});
        m_searchInput->setTextAlign(TextInputAlign::Left);
        m_searchInput->setCallback([this](std::string const& value) {
            m_search = value;
            this->rebuildFeatureList();
        });
        m_mainLayer->addChild(m_searchInput);

        this->buildCategoryList();
        this->rebuildFeatureList();
        return true;
    }

    void buildCategoryList() {
        if (m_categoryList) {
            m_categoryList->removeFromParentAndCleanup(true);
            m_categoryList = nullptr;
        }

        auto items = CCArray::create();
        for (size_t i = 0; i < categories().size(); ++i) {
            auto row = CCLayerColor::create({31, 35, 46, 255}, 96.f, 31.f);
            auto menu = CCMenu::create();
            menu->setPosition({0.f, 0.f});
            row->addChild(menu);

            auto label = CCLabelBMFont::create(categories()[i].c_str(), "bigFont.fnt");
            label->setScale(0.48f);
            label->setColor(categories()[i] == m_category ? ccColor3B{255, 215, 90} : ccColor3B{235, 235, 235});
            auto button = CCMenuItemLabel::create(label, this, menu_selector(NovaPopup::onCategory));
            button->setTag(static_cast<int>(i));
            button->setPosition({48.f, 15.5f});
            menu->addChild(button);
            items->addObject(row);
        }

        m_categoryList = ListView::create(items, 32.f, 98.f, 185.f);
        m_categoryList->setPosition({8.f, 31.f});
        m_mainLayer->addChild(m_categoryList);
    }

    void rebuildFeatureList() {
        if (m_featureList) {
            m_featureList->removeFromParentAndCleanup(true);
            m_featureList = nullptr;
        }

        auto items = CCArray::create();
        size_t visibleCount = 0;
        for (size_t i = 0; i < features().size(); ++i) {
            auto const& feature = features()[i];
            bool const searchMode = !m_search.empty();
            if (!searchMode && m_category != "All" && m_category != feature.category) {
                continue;
            }
            if (searchMode && !containsInsensitive(
                std::string(feature.title) + " " + feature.description + " " + feature.category,
                m_search
            )) {
                continue;
            }

            auto row = CCLayerColor::create(
                visibleCount % 2 == 0 ? ccColor4B{34, 39, 51, 255} : ccColor4B{27, 32, 43, 255},
                338.f, 34.f
            );

            auto title = CCLabelBMFont::create(feature.title, "bigFont.fnt");
            title->setAnchorPoint({0.f, 0.5f});
            title->setScale(0.47f);
            title->setPosition({9.f, 17.f});
            row->addChild(title);

            auto menu = CCMenu::create();
            menu->setPosition({0.f, 0.f});
            row->addChild(menu);

            if (feature.implemented) {
                bool const enabled = saved(feature.id, std::string(feature.id) == "auto-safe-mode" || std::string(feature.id) == "button-draggable");
                auto stateLabel = CCLabelBMFont::create(enabled ? "ON" : "OFF", "bigFont.fnt");
                stateLabel->setScale(0.48f);
                stateLabel->setColor(enabled ? ccColor3B{100, 235, 135} : ccColor3B{240, 100, 100});
                auto toggle = CCMenuItemLabel::create(stateLabel, this, menu_selector(NovaPopup::onToggleFeature));
                toggle->setTag(static_cast<int>(i));
                toggle->setPosition({309.f, 17.f});
                menu->addChild(toggle);

                if (feature.hasSettings) {
                    CCNode* gearSprite = CCSprite::createWithSpriteFrameName("GJ_optionsBtn_001.png");
                    if (!gearSprite) {
                        gearSprite = CCLabelBMFont::create("SET", "bigFont.fnt");
                    }
                    gearSprite->setScale(0.55f);
                    auto gear = CCMenuItemSpriteExtra::create(
                        gearSprite, this, menu_selector(NovaPopup::onFeatureSettings)
                    );
                    gear->setTag(static_cast<int>(i));
                    gear->setPosition({267.f, 17.f});
                    menu->addChild(gear);
                }
            } else {
                auto soon = CCLabelBMFont::create("SOON", "bigFont.fnt");
                soon->setScale(0.42f);
                soon->setColor({165, 170, 182});
                soon->setPosition({307.f, 17.f});
                row->addChild(soon);
            }

            items->addObject(row);
            ++visibleCount;
        }

        if (visibleCount == 0) {
            auto emptyRow = CCLayerColor::create({34, 39, 51, 255}, 338.f, 34.f);
            auto empty = CCLabelBMFont::create("No matching features", "chatFont.fnt");
            empty->setScale(0.62f);
            empty->setPosition({169.f, 17.f});
            emptyRow->addChild(empty);
            items->addObject(emptyRow);
        }

        m_featureList = ListView::create(items, 35.f, 340.f, 185.f);
        m_featureList->setPosition({116.f, 31.f});
        m_mainLayer->addChild(m_featureList);
    }

public:
    static NovaPopup* create() {
        auto* popup = new NovaPopup();
        if (popup && popup->init()) {
            popup->autorelease();
            return popup;
        }
        CC_SAFE_DELETE(popup);
        return nullptr;
    }

    void onCategory(CCObject* sender) {
        int const index = sender->getTag();
        if (index < 0 || static_cast<size_t>(index) >= categories().size()) {
            return;
        }
        m_category = categories()[static_cast<size_t>(index)];
        this->buildCategoryList();
        this->rebuildFeatureList();
    }

    void onToggleFeature(CCObject* sender) {
        int const index = sender->getTag();
        if (index < 0 || static_cast<size_t>(index) >= features().size()) {
            return;
        }

        auto const& feature = features()[static_cast<size_t>(index)];
        bool const defaultValue = std::string(feature.id) == "auto-safe-mode" || std::string(feature.id) == "button-draggable";
        bool const next = !saved(feature.id, defaultValue);
        save(feature.id, next);

        if (next && (std::string(feature.id) == "noclip" || std::string(feature.id) == "show-hitboxes")) {
            applyAutoSafeMode();
        }

        if (std::string(feature.id) == "auto-safe-mode" && next) {
            applyAutoSafeMode();
        }

        if (std::string(feature.id) == "hide-player" && !next) {
            if (auto* play = PlayLayer::get()) {
                if (play->m_player1) play->m_player1->setVisible(true);
                if (play->m_player2) play->m_player2->setVisible(true);
            }
        }

        syncHitboxes();
        this->rebuildFeatureList();
    }

    void onFeatureSettings(CCObject* sender) {
        int const index = sender->getTag();
        if (index < 0 || static_cast<size_t>(index) >= features().size()) {
            return;
        }
        auto const& feature = features()[static_cast<size_t>(index)];
        auto popup = FeatureSettingsPopup::create(feature.id, feature.title, feature.description);
        if (popup) popup->show();
    }
};

class FloatingButton final : public CCLayer {
    CCPoint m_lastTouch = CCPointZero;
    bool m_touching = false;
    bool m_moved = false;

public:
    static FloatingButton* create() {
        auto* ret = new FloatingButton();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

    bool init() {
        if (!CCLayer::init()) return false;

        this->setContentSize({46.f, 46.f});
        this->setAnchorPoint({0.5f, 0.5f});
        this->setTouchEnabled(true);
        this->setTouchMode(kCCTouchesOneByOne);
        this->setTouchPriority(-500);

        auto bg = CCLayerColor::create({36, 43, 59, 238}, 44.f, 44.f);
        bg->setPosition({1.f, 1.f});
        this->addChild(bg);

        auto border = CCLayerColor::create({110, 178, 255, 255}, 44.f, 2.f);
        border->setPosition({1.f, 43.f});
        this->addChild(border);

        auto label = CCLabelBMFont::create("N", "goldFont.fnt");
        label->setScale(0.9f);
        label->setPosition({23.f, 23.f});
        this->addChild(label);
        return true;
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        auto const point = this->convertToNodeSpace(touch->getLocation());
        if (!CCRect(0.f, 0.f, 46.f, 46.f).containsPoint(point)) {
            return false;
        }
        m_touching = true;
        m_moved = false;
        m_lastTouch = touch->getLocation();
        return true;
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        if (!m_touching || !saved("button-draggable", true)) return;
        auto const current = touch->getLocation();
        auto const delta = current - m_lastTouch;
        if ((delta.x * delta.x + delta.y * delta.y) > 4.f) {
            m_moved = true;
        }
        if (m_moved) {
            auto nextPosition = this->getPosition() + delta;
            auto const size = CCDirector::sharedDirector()->getWinSize();
            nextPosition.x = std::clamp(nextPosition.x, 23.f, size.width - 23.f);
            nextPosition.y = std::clamp(nextPosition.y, 23.f, size.height - 23.f);
            this->setPosition(nextPosition);
        }
        m_lastTouch = current;
    }

    void ccTouchEnded(CCTouch*, CCEvent*) override {
        if (!m_touching) return;
        m_touching = false;
        if (!m_moved) {
            if (auto popup = NovaPopup::create()) {
                popup->show();
            }
        }
    }

    void ccTouchCancelled(CCTouch*, CCEvent*) override {
        m_touching = false;
    }
};

void addFloatingButton(CCNode* parent) {
    if (!parent || parent->getChildByID("nova-floating-button")) {
        return;
    }

    auto* button = FloatingButton::create();
    if (!button) return;
    button->setID("nova-floating-button");

    auto const size = CCDirector::sharedDirector()->getWinSize();
    button->setPosition({size.width - 38.f, size.height * 0.55f});
    parent->addChild(button, 99999);
}

} // namespace

class $modify(NovaBaseGameLayer, GJBaseGameLayer) {
    void collisionCheckObjects(PlayerObject* player, gd::vector<GameObject*>* objects, int objectCount, float dt) {
        bool const isCurrentPlayer = player && (player == this->m_player1 || player == this->m_player2);
        if (!isCurrentPlayer || !objects || !featureEnabled("noclip")) {
            return GJBaseGameLayer::collisionCheckObjects(player, objects, objectCount, dt);
        }

        // For 2.2091, filter solid blocks, hazards, slope collision types and animated hazards.
        // Keep other objects so portals, triggers, orbs and collectables still reach the original logic.
        gd::vector<GameObject*> filtered;
        filtered.reserve(objects->size());
        int const count = std::min(objectCount, static_cast<int>(objects->size()));
        for (int i = 0; i < count; ++i) {
            auto* object = objects->at(static_cast<size_t>(i));
            if (!object) continue;
            int const type = static_cast<int>(object->m_objectType);
            if (type == 0 || type == 2 || type == 0x15 || type == 0x19 || type == 0x2F) {
                continue;
            }
            filtered.push_back(object);
        }

        GJBaseGameLayer::collisionCheckObjects(player, &filtered, static_cast<int>(filtered.size()), dt);
    }
};

class $modify(NovaPlayLayer, PlayLayer) {
    void onEnter() {
        PlayLayer::onEnter();
        applyAutoSafeMode();
        addFloatingButton(this);
        syncHitboxes();
    }

    void update(float dt) {
        PlayLayer::update(dt);

        if (featureEnabled("hide-player")) {
            if (m_player1) m_player1->setVisible(false);
            if (m_player2) m_player2->setVisible(false);
        }

        syncHitboxes();
    }
};

class $modify(NovaMenuLayer, MenuLayer) {
    void onEnter() {
        MenuLayer::onEnter();
        addFloatingButton(this);
    }
};
