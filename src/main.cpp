#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>

using namespace geode::prelude;

class AutoDecorPopup : public geode::Popup {
protected:
    bool init() {
        if (!Popup::init(360.f, 240.f)) return false;

        this->setTitle("AUTO DECOR v0.1");

        auto infoLabel = CCLabelBMFont::create(
            "Selected objects ready.\nSettings UI coming in v0.2!",
            "chatFont.fnt"
        );
        infoLabel->setAlignment(kCCTextAlignmentCenter);
        m_mainLayer->addChildAtPosition(infoLabel, Anchor::Center, {0.f, 10.f});

        auto okSpr = ButtonSprite::create("OK");
        auto okBtn = CCMenuItemSpriteExtra::create(
            okSpr, this, menu_selector(AutoDecorPopup::onClose)
        );
        m_buttonMenu->addChildAtPosition(okBtn, Anchor::Bottom, {0.f, 25.f});

        return true;
    }

public:
    static AutoDecorPopup* create() {
        auto ret = new AutoDecorPopup();
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

class $modify(AutoDecorEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        if (auto rightMenu = this->getChildByIDRecursive("editor-buttons-menu")) {
            auto spr = ButtonSprite::create("AD", "bigFont.fnt", "GJ_button_04.png", 0.6f);
            spr->setScale(0.75f);

            auto btn = CCMenuItemSpriteExtra::create(
                spr, this, menu_selector(AutoDecorEditorUI::onAutoDecorBtn)
            );
            btn->setID("auto-decor-button"_spr);

            rightMenu->addChild(btn);
            rightMenu->updateLayout();
        }

        return true;
    }

    void onAutoDecorBtn(CCObject*) {
        auto selected = this->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            Notification::create("Select at least 1 object!", NotificationIcon::Warning)->show();
            return;
        }
        AutoDecorPopup::create()->show();
    }
};

