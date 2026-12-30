#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <vector>
#include <array>
#include <string>
#include <cmath>
#include <algorithm>
#include <cstdio>

using namespace geode::prelude;

enum class DecorStyle : int {
    Glow = 0, Effect = 1, Retro = 2, Pixel = 3,
    Core = 4, Hell = 5, Modern = 6, Count = 7
};

static const char* styleName(DecorStyle s) {
    const char* names[7] = {"GLOW", "EFFECT", "RETRO", "PIXEL", "CORE", "HELL", "MODERN"};
    int idx = static_cast<int>(s);
    return (idx >= 0 && idx < 7) ? names[idx] : "";
}

static bool isStyleImplemented(DecorStyle s) {
    return s == DecorStyle::Glow || s == DecorStyle::Hell || s == DecorStyle::Core;
}

static bool areStylesCompatible(DecorStyle a, DecorStyle b) {
    if (a == b) return true;
    static const bool compat[7][7] = {
        { true,  true,  false, false, true,  true,  false },
        { true,  true,  false, false, true,  true,  true  },
        { false, false, true,  true,  false, false, false },
        { false, false, true,  true,  true,  false, false },
        { true,  true,  false, true,  true,  true,  false },
        { true,  true,  false, false, true,  true,  false },
        { false, true,  false, false, false, false, true  }
    };
    return compat[static_cast<int>(a)][static_cast<int>(b)];
}

static ccColor3B hsvToRgb(float h, float s, float v) {
    h = std::fmod(std::max(0.f, h), 360.f);
    s = std::clamp(s, 0.f, 1.f);
    v = std::clamp(v, 0.f, 1.f);
    float c = v * s;
    float x = c * (1.f - std::fabs(std::fmod(h / 60.f, 2.f) - 1.f));
    float m = v - c;
    float r = 0, g = 0, b = 0;
    if (h < 60.f)      { r = c; g = x; b = 0; }
    else if (h < 120.f){ r = x; g = c; b = 0; }
    else if (h < 180.f){ r = 0; g = c; b = x; }
    else if (h < 240.f){ r = 0; g = x; b = c; }
    else if (h < 300.f){ r = x; g = 0; b = c; }
    else               { r = c; g = 0; b = x; }
    return {
        static_cast<GLubyte>(std::round((r + m) * 255.f)),
        static_cast<GLubyte>(std::round((g + m) * 255.f)),
        static_cast<GLubyte>(std::round((b + m) * 255.f))
    };
}

static void rgbToHsv(ccColor3B col, float& h, float& s, float& v) {
    float r = col.r / 255.f, g = col.g / 255.f, b = col.b / 255.f;
    float mx = std::max({r, g, b}), mn = std::min({r, g, b}), d = mx - mn;
    v = mx;
    s = (mx == 0.f) ? 0.f : (d / mx);
    if (d == 0.f) h = 0.f;
    else if (mx == r) h = 60.f * std::fmod(((g - b) / d), 6.f);
    else if (mx == g) h = 60.f * (((b - r) / d) + 2.f);
    else h = 60.f * (((r - g) / d) + 4.f);
    if (h < 0.f) h += 360.f;
}

static ccColor3B scaleColor(ccColor3B col, float f) {
    return {
        static_cast<GLubyte>(std::clamp(std::round(col.r * f), 0.f, 255.f)),
        static_cast<GLubyte>(std::clamp(std::round(col.g * f), 0.f, 255.f)),
        static_cast<GLubyte>(std::clamp(std::round(col.b * f), 0.f, 255.f))
    };
}

class ColorPicker2D : public CCNode, public CCTouchDelegate {
protected:
    float m_hue = 295.f, m_sat = 0.85f, m_val = 0.59f;
    CCSize m_svSize = {140.f, 86.f}, m_hueSize = {14.f, 86.f};
    float m_gap = 8.f;
    CCDrawNode* m_svCursor = nullptr;
    CCDrawNode* m_hueCursor = nullptr;
    enum class DragMode { None, SV, Hue } m_drag = DragMode::None;
    std::function<void(ccColor3B)> m_onChange;

    bool init(std::function<void(ccColor3B)> onChange) {
        if (!CCNode::init()) return false;
        m_onChange = std::move(onChange);
        this->setContentSize({m_svSize.width + m_gap + m_hueSize.width, m_svSize.height});
        constexpr int cols = 20, rows = 14, hueSteps = 36;
        float cw = m_svSize.width / cols, ch = m_svSize.height / rows;
        for (int y = 0; y < rows; ++y) {
            for (int x = 0; x < cols; ++x) {
                auto cell = CCLayerColor::create({255, 255, 255, 255}, cw + 0.5f, ch + 0.5f);
                cell->setPosition({x * cw, y * ch});
                cell->setTag(1000 + y * cols + x);
                this->addChild(cell);
            }
        }
        float hh = m_hueSize.height / hueSteps, hueX = m_svSize.width + m_gap;
        for (int i = 0; i < hueSteps; ++i) {
            auto c = hsvToRgb((static_cast<float>(hueSteps - 1 - i) / (hueSteps - 1)) * 360.f, 1.f, 1.f);
            auto seg = CCLayerColor::create({c.r, c.g, c.b, 255}, m_hueSize.width, hh + 0.5f);
            seg->setPosition({hueX, i * hh});
            this->addChild(seg);
        }
        m_svCursor = CCDrawNode::create();
        this->addChild(m_svCursor, 10);
        m_hueCursor = CCDrawNode::create();
        this->addChild(m_hueCursor, 10);
        this->rebuildSV();
        this->updateCursors();
        return true;
    }

    void rebuildSV() {
        constexpr int cols = 20, rows = 14;
        for (int y = 0; y < rows; ++y) {
            float v = static_cast<float>(y) / (rows - 1);
            for (int x = 0; x < cols; ++x) {
                float s = static_cast<float>(x) / (cols - 1);
                if (auto cell = typeinfo_cast<CCLayerColor*>(this->getChildByTag(1000 + y * cols + x)))
                    cell->setColor(hsvToRgb(m_hue, s, v));
            }
        }
    }

    void updateCursors() {
        m_svCursor->clear();
        m_svCursor->drawCircle({m_sat * m_svSize.width, m_val * m_svSize.height}, 4.5f, {0,0,0,0}, 1.2f, {1,1,1,1}, 16);
        m_hueCursor->clear();
        float hy = (1.f - (m_hue / 360.f)) * m_hueSize.height, hx = m_svSize.width + m_gap;
        CCPoint rect[4] = {{hx - 1.f, hy - 2.f}, {hx + m_hueSize.width + 1.f, hy - 2.f}, {hx + m_hueSize.width + 1.f, hy + 2.f}, {hx - 1.f, hy + 2.f}};
        m_hueCursor->drawPolygon(rect, 4, {0,0,0,0}, 1.2f, {1,1,1,1});
    }

    void applyTouch(CCPoint local) {
        if (m_drag == DragMode::SV) {
            m_sat = std::clamp(local.x / m_svSize.width, 0.f, 1.f);
            m_val = std::clamp(local.y / m_svSize.height, 0.f, 1.f);
        } else if (m_drag == DragMode::Hue) {
            m_hue = (1.f - std::clamp(local.y / m_hueSize.height, 0.f, 1.f)) * 360.f;
            this->rebuildSV();
        }
        this->updateCursors();
        if (m_onChange) m_onChange(this->getColor());
    }

public:
    static ColorPicker2D* create(std::function<void(ccColor3B)> onChange) {
        auto ret = new ColorPicker2D();
        if (ret->init(std::move(onChange))) { ret->autorelease(); return ret; }
        delete ret;
        return nullptr;
    }
    ccColor3B getColor() const { return hsvToRgb(m_hue, m_sat, m_val); }
    void setColor(ccColor3B col) { rgbToHsv(col, m_hue, m_sat, m_val); this->rebuildSV(); this->updateCursors(); }
    void onEnter() override { CCNode::onEnter(); CCTouchDispatcher::get()->addTargetedDelegate(this, -500, true); }
    void onExit() override { CCTouchDispatcher::get()->removeDelegate(this); CCNode::onExit(); }
    bool ccTouchBegan(CCTouch* t, CCEvent*) override {
        if (!this->isVisible()) return false;
        CCPoint l = this->convertToNodeSpace(t->getLocation());
        if (CCRect{0.f, 0.f, m_svSize.width, m_svSize.height}.containsPoint(l)) { m_drag = DragMode::SV; this->applyTouch(l); return true; }
        if (CCRect{m_svSize.width + m_gap - 3.f, 0.f, m_hueSize.width + 6.f, m_hueSize.height}.containsPoint(l)) { m_drag = DragMode::Hue; this->applyTouch(l); return true; }
        return false;
    }
    void ccTouchMoved(CCTouch* t, CCEvent*) override { if (m_drag != DragMode::None) this->applyTouch(this->convertToNodeSpace(t->getLocation())); }
    void ccTouchEnded(CCTouch*, CCEvent*) override { m_drag = DragMode::None; }
};

struct AutoDecorSettings {
    ccColor3B baseColor = {150, 21, 137};
    float glowBrightness = 0.75f;
    int workMode = 0, density = 1;
    DecorStyle primaryStyle = DecorStyle::Glow;
    int secondaryStyle = static_cast<int>(DecorStyle::Hell);
    bool autoGroups = true, structureFill = true, airDecor = false;
};
static AutoDecorSettings g_settings;

class AutoDecorPopup : public geode::Popup {
protected:
    EditorUI* m_editorUI = nullptr;
    ColorPicker2D* m_picker = nullptr;
    CCLayerColor* m_newColorBox = nullptr;
    CCLabelBMFont* m_hexLabel = nullptr;
    CCLabelBMFont* m_glowPctLabel = nullptr;
    CCLabelBMFont* m_headerBadgeLabel = nullptr;
    CCLabelBMFont* m_modeBtnLabel = nullptr;
    CCLabelBMFont* m_densityBtnLabel = nullptr;
    Slider* m_glowSlider = nullptr;
    std::array<ButtonSprite*, 7> m_styleSprs{};
    std::array<CCLabelBMFont*, 7> m_styleTags{};
    CCMenuItemToggler* m_autoGroupToggle = nullptr;
    CCMenuItemToggler* m_fillToggle = nullptr;
    CCMenuItemToggler* m_airToggle = nullptr;

    bool init(EditorUI* editorUI) {
        if (!Popup::init(450.f, 290.f)) return false;
        m_editorUI = editorUI;
        this->setTitle("AUTO DECOR v0.2.3");

        m_headerBadgeLabel = CCLabelBMFont::create("", "goldFont.fnt");
        m_headerBadgeLabel->setScale(0.45f);
        m_mainLayer->addChildAtPosition(m_headerBadgeLabel, Anchor::TopRight, {-95.f, -18.f});

        m_picker = ColorPicker2D::create([this](ccColor3B c) { g_settings.baseColor = c; this->refreshColorUI(); });
        m_picker->setColor(g_settings.baseColor);
        m_mainLayer->addChildAtPosition(m_picker, Anchor::TopLeft, {22.f, -124.f});

        auto prevLbl = CCLabelBMFont::create("Old / New", "bigFont.fnt");
        prevLbl->setScale(0.32f);
        m_mainLayer->addChildAtPosition(prevLbl, Anchor::TopLeft, {218.f, -44.f});

        auto oldBox = CCLayerColor::create({70, 75, 95, 255}, 32.f, 18.f);
        oldBox->setPosition({194.f, 224.f});
        m_mainLayer->addChild(oldBox);

        m_newColorBox = CCLayerColor::create({150, 21, 137, 255}, 32.f, 18.f);
        m_newColorBox->setPosition({228.f, 224.f});
        m_mainLayer->addChild(m_newColorBox);

        auto hexTitle = CCLabelBMFont::create("HEX Code", "bigFont.fnt");
        hexTitle->setScale(0.32f);
        m_mainLayer->addChildAtPosition(hexTitle, Anchor::TopLeft, {302.f, -44.f});

        m_hexLabel = CCLabelBMFont::create("#961589", "chatFont.fnt");
        m_hexLabel->setScale(0.85f);
        m_mainLayer->addChildAtPosition(m_hexLabel, Anchor::TopLeft, {302.f, -60.f});

        auto lvlTitle = CCLabelBMFont::create("Level Colors:", "bigFont.fnt");
        lvlTitle->setScale(0.3f);
        m_mainLayer->addChildAtPosition(lvlTitle, Anchor::TopLeft, {224.f, -79.f});

        const char* pNames[6] = {"BG", "G1", "OBJ", "3DL", "COL1", "COL2"};
        int pChans[6] = {1000, 1001, 1004, 1003, 1, 2};
        for (int i = 0; i < 6; ++i) {
            auto spr = ButtonSprite::create(pNames[i], "bigFont.fnt", "GJ_button_04.png", 0.55f);
            spr->setScale(0.42f);
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(AutoDecorPopup::onPresetColor));
            btn->setTag(pChans[i]);
            m_buttonMenu->addChildAtPosition(btn, Anchor::TopLeft, {206.f + i * 40.f, -98.f});
        }

        auto glowTitle = CCLabelBMFont::create("Glow Brightness", "bigFont.fnt");
        glowTitle->setScale(0.34f);
        m_mainLayer->addChildAtPosition(glowTitle, Anchor::TopLeft, {72.f, -136.f});

        m_glowPctLabel = CCLabelBMFont::create("75%", "goldFont.fnt");
        m_glowPctLabel->setScale(0.45f);
        m_mainLayer->addChildAtPosition(m_glowPctLabel, Anchor::TopLeft, {180.f, -136.f});

        m_glowSlider = Slider::create(this, menu_selector(AutoDecorPopup::onGlowSlider), 0.65f);
        m_glowSlider->setValue(g_settings.glowBrightness);
        m_mainLayer->addChildAtPosition(m_glowSlider, Anchor::TopLeft, {95.f, -153.f});

        auto modeTitle = CCLabelBMFont::create("Work Mode", "bigFont.fnt");
        modeTitle->setScale(0.34f);
        m_mainLayer->addChildAtPosition(modeTitle, Anchor::TopLeft, {260.f, -136.f});

        auto modeBg = ButtonSprite::create("FULL AUTO DECOR", "bigFont.fnt", "GJ_button_05.png", 0.7f);
        modeBg->setScale(0.52f);
        m_modeBtnLabel = modeBg->m_label;
        m_buttonMenu->addChildAtPosition(CCMenuItemSpriteExtra::create(modeBg, this, menu_selector(AutoDecorPopup::onToggleMode)), Anchor::TopLeft, {320.f, -154.f});

        auto styleHeader = CCLabelBMFont::create("Decor Styles (max 2 compatible)", "bigFont.fnt");
        styleHeader->setScale(0.34f);
        m_mainLayer->addChildAtPosition(styleHeader, Anchor::TopLeft, {118.f, -174.f});

        for (int i = 0; i < 7; ++i) {
            auto spr = ButtonSprite::create(styleName(static_cast<DecorStyle>(i)), "bigFont.fnt", "GJ_button_04.png", 0.65f);
            spr->setScale(0.48f);
            m_styleSprs[i] = spr;
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(AutoDecorPopup::onSelectStyle));
            btn->setTag(i);
            float bx = 68.f + (i % 4) * 104.f, by = -194.f - (i / 4) * 24.f;
            m_buttonMenu->addChildAtPosition(btn, Anchor::TopLeft, {bx, by});
            auto tagLbl = CCLabelBMFont::create("", "goldFont.fnt");
            tagLbl->setScale(0.32f);
            m_mainLayer->addChildAtPosition(tagLbl, Anchor::TopLeft, {bx + 34.f, by + 7.f});
            m_styleTags[i] = tagLbl;
        }

        auto densTitle = CCLabelBMFont::create("Density:", "bigFont.fnt");
        densTitle->setScale(0.34f);
        m_mainLayer->addChildAtPosition(densTitle, Anchor::BottomLeft, {52.f, 44.f});

        auto densSpr = ButtonSprite::create("Medium", "bigFont.fnt", "GJ_button_04.png", 0.6f);
        densSpr->setScale(0.5f);
        m_densityBtnLabel = densSpr->m_label;
        m_buttonMenu->addChildAtPosition(CCMenuItemSpriteExtra::create(densSpr, this, menu_selector(AutoDecorPopup::onToggleDensity)), Anchor::BottomLeft, {125.f, 44.f});

        auto addToggle = [&](const char* txt, bool initVal, float y, CCMenuItemToggler*& out) {
            auto l = CCLabelBMFont::create(txt, "bigFont.fnt");
            l->setScale(0.32f);
            m_mainLayer->addChildAtPosition(l, Anchor::BottomRight, {-130.f, y});
            out = CCMenuItemToggler::createWithStandardSprites(this, nullptr, 0.52f);
            out->toggle(initVal);
            m_buttonMenu->addChildAtPosition(out, Anchor::BottomRight, {-48.f, y});
        };
        addToggle("Auto-Groups", g_settings.autoGroups, 64.f, m_autoGroupToggle);
        addToggle("Structure Fill", g_settings.structureFill, 46.f, m_fillToggle);
        addToggle("Air Decor", g_settings.airDecor, 28.f, m_airToggle);

        auto resetSpr = ButtonSprite::create("Reset", "bigFont.fnt", "GJ_button_06.png", 0.6f);
        resetSpr->setScale(0.55f);
        m_buttonMenu->addChildAtPosition(CCMenuItemSpriteExtra::create(resetSpr, this, menu_selector(AutoDecorPopup::onReset)), Anchor::BottomLeft, {58.f, 18.f});

        auto applySpr = ButtonSprite::create("Apply Decor", "bigFont.fnt", "GJ_button_01.png", 0.7f);
        applySpr->setScale(0.62f);
        m_buttonMenu->addChildAtPosition(CCMenuItemSpriteExtra::create(applySpr, this, menu_selector(AutoDecorPopup::onApplyDecor)), Anchor::Bottom, {0.f, 18.f});

        this->refreshColorUI();
        this->refreshModeAndDensityUI();
        this->refreshStylesUI();
        return true;
    }

    void refreshColorUI() {
        auto c = g_settings.baseColor;
        if (m_newColorBox) m_newColorBox->setColor(c);
        char buf[16];
        std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", c.r, c.g, c.b);
        if (m_hexLabel) m_hexLabel->setString(buf);
    }

    void refreshModeAndDensityUI() {
        char pbuf[16];
        std::snprintf(pbuf, sizeof(pbuf), "%d%%", static_cast<int>(std::round(g_settings.glowBrightness * 100.f)));
        if (m_glowPctLabel) m_glowPctLabel->setString(pbuf);
        if (m_modeBtnLabel) m_modeBtnLabel->setString(g_settings.workMode == 0 ? "FULL AUTO DECOR" : "GLOW ONLY");
        const char* names[3] = {"Low", "Medium", "High"};
        if (m_densityBtnLabel) m_densityBtnLabel->setString(names[std::clamp(g_settings.density, 0, 2)]);
    }

    void refreshStylesUI() {
        int pIdx = static_cast<int>(g_settings.primaryStyle), sIdx = g_settings.secondaryStyle;
        std::string badge = std::string("#1 ") + styleName(g_settings.primaryStyle);
        if (sIdx >= 0) badge += std::string(" + #2 ") + styleName(static_cast<DecorStyle>(sIdx));
        if (m_headerBadgeLabel) m_headerBadgeLabel->setString(badge.c_str());

        for (int i = 0; i < 7; ++i) {
            auto st = static_cast<DecorStyle>(i);
            bool compat = areStylesCompatible(g_settings.primaryStyle, st), impl = isStyleImplemented(st);
            if (i == pIdx) { m_styleSprs[i]->updateBGImage("GJ_button_01.png"); m_styleSprs[i]->setOpacity(255); m_styleTags[i]->setString("#1"); }
            else if (i == sIdx) { m_styleSprs[i]->updateBGImage("GJ_button_02.png"); m_styleSprs[i]->setOpacity(255); m_styleTags[i]->setString("#2"); }
            else if (!compat) { m_styleSprs[i]->updateBGImage("GJ_button_04.png"); m_styleSprs[i]->setOpacity(95); m_styleTags[i]->setString("X"); }
            else if (!impl) { m_styleSprs[i]->updateBGImage("GJ_button_04.png"); m_styleSprs[i]->setOpacity(150); m_styleTags[i]->setString("v0.3"); }
            else { m_styleSprs[i]->updateBGImage("GJ_button_04.png"); m_styleSprs[i]->setOpacity(225); m_styleTags[i]->setString(""); }
        }
    }

    void onPresetColor(CCObject* s) {
        if (auto lel = LevelEditorLayer::get()) {
            if (auto act = lel->m_levelSettings->m_effectManager->getColorAction(s->getTag())) {
                g_settings.baseColor = act->m_fromColor;
                m_picker->setColor(g_settings.baseColor);
                this->refreshColorUI();
                return;
            }
        }
        Notification::create("Channel empty in level", NotificationIcon::Info)->show();
    }

    void onGlowSlider(CCObject*) { g_settings.glowBrightness = std::clamp(m_glowSlider->getValue(), 0.05f, 1.f); this->refreshModeAndDensityUI(); }
    void onToggleMode(CCObject*) { g_settings.workMode = 1 - g_settings.workMode; this->refreshModeAndDensityUI(); }
    void onToggleDensity(CCObject*) { g_settings.density = (g_settings.density + 1) % 3; this->refreshModeAndDensityUI(); }

    void onSelectStyle(CCObject* s) {
        int idx = s->getTag();
        auto clicked = static_cast<DecorStyle>(idx);
        if (!isStyleImplemented(clicked)) { Notification::create("Coming in v0.3! Active now: GLOW, HELL, CORE", NotificationIcon::Info)->show(); return; }
        if (clicked == g_settings.primaryStyle) {
            if (g_settings.secondaryStyle >= 0) { g_settings.primaryStyle = static_cast<DecorStyle>(g_settings.secondaryStyle); g_settings.secondaryStyle = -1; }
        } else if (g_settings.secondaryStyle == idx) {
            g_settings.secondaryStyle = -1;
        } else if (!areStylesCompatible(g_settings.primaryStyle, clicked)) {
            g_settings.primaryStyle = clicked; g_settings.secondaryStyle = -1;
        } else {
            g_settings.secondaryStyle = idx;
        }
        this->refreshStylesUI();
    }

    void onReset(CCObject*) {
        g_settings = AutoDecorSettings{};
        m_picker->setColor(g_settings.baseColor); m_glowSlider->setValue(g_settings.glowBrightness);
        m_autoGroupToggle->toggle(g_settings.autoGroups); m_fillToggle->toggle(g_settings.structureFill); m_airToggle->toggle(g_settings.airDecor);
        this->refreshColorUI(); this->refreshModeAndDensityUI(); this->refreshStylesUI();
    }

    int findFreeColorChannelBlock(GJEffectManager* eff) {
        for (int ch = 10; ch <= 985; ++ch) {
            bool ok = true;
            for (int k = 0; k < 4; ++k) {
                auto a = eff->getColorAction(ch + k);
                if (a && !(a->m_fromColor == ccColor3B{255,255,255} && a->m_fromOpacity == 1.f && !a->m_blending)) { ok = false; break; }
            }
            if (ok) return ch;
        }
        return 10;
    }

    int findFreeGroupID(LevelEditorLayer* lel) {
        std::array<bool, 1000> used{};
        if (lel->m_objects) {
            for (auto* o : CCArrayExt<GameObject*>(lel->m_objects)) {
                if (!o || !o->m_groups) continue;
                for (int i = 0; i < o->m_groupCount; ++i) {
                    short g = (*o->m_groups)[i];
                    if (g > 0 && g < 1000) used[g] = true;
                }
            }
        }
        for (int g = 1; g < 999; ++g) if (!used[g]) return g;
        return 0;
    }

    void onApplyDecor(CCObject*) {
        g_settings.autoGroups = m_autoGroupToggle->isToggled();
        g_settings.structureFill = m_fillToggle->isToggled();
        g_settings.airDecor = m_airToggle->isToggled();
        if (!m_editorUI) return;
        auto selected = m_editorUI->getSelectedObjects();
        if (!selected || selected->count() == 0) { Notification::create("Select at least 1 object!", NotificationIcon::Warning)->show(); return; }
        if (selected->count() > 400) { Notification::create("FPS Guard: select max 400 objects!", NotificationIcon::Warning)->show(); return; }

        auto lel = LevelEditorLayer::get();
        if (!lel) return;
        auto eff = lel->m_levelSettings->m_effectManager;
        int chBase = this->findFreeColorChannelBlock(eff), chGlow = chBase + 1, chDark = chBase + 2, chVoid = chBase + 3;

        if (auto a = eff->getColorAction(chBase)) { a->m_fromColor = g_settings.baseColor; a->m_fromOpacity = 1.f; a->m_blending = false; }
        if (auto a = eff->getColorAction(chGlow)) { a->m_fromColor = g_settings.baseColor; a->m_fromOpacity = g_settings.glowBrightness; a->m_blending = true; }
        if (auto a = eff->getColorAction(chDark)) { a->m_fromColor = scaleColor(g_settings.baseColor, 0.16f); a->m_fromOpacity = 1.f; a->m_blending = false; }
        if (auto a = eff->getColorAction(chVoid)) { a->m_fromColor = {10, 10, 12}; a->m_fromOpacity = 1.f; a->m_blending = false; }

        int groupID = g_settings.autoGroups ? this->findFreeGroupID(lel) : 0;
        auto created = CCArray::create();

        auto spawn = [&](int id, CCPoint pos, float rot, float sc, int z, int ch) {
            if (auto p = lel->createObject(id, pos, true)) {
                p->setRotation(rot);
                p->setScale(sc);
                p->m_zOrder = z;
                if (p->m_baseColor) p->m_baseColor->m_colorID = ch;
                if (p->m_detailColor) p->m_detailColor->m_colorID = ch;
                if (groupID > 0) p->addToGroup(groupID);
                created->addObject(p);
            }
        };

        auto hasStyle = [&](DecorStyle st) { return g_settings.primaryStyle == st || g_settings.secondaryStyle == static_cast<int>(st); };
        bool glowOnly = (g_settings.workMode == 1);

        for (auto* obj : CCArrayExt<GameObject*>(selected)) {
            if (!obj) continue;
            CCPoint p = obj->getPosition();
            int z = obj->m_zOrder;
            float rot = obj->getRotation();
            auto type = obj->m_objectType;

            bool isSpike = (type == GameObjectType::Hazard || type == GameObjectType::AnimatedHazard);
            bool isBlock = (type == GameObjectType::Solid || type == GameObjectType::Slope);

            if (!isSpike && !isBlock) continue;

            // --- SPIKES: Tint spike outline itself + fit clean triangular inner glow inside spike silhouette ---
            if (isSpike) {
                // Color the spike's own outline/detail directly to match the chosen style!
                if (obj->m_baseColor) obj->m_baseColor->m_colorID = chBase;
                if (obj->m_detailColor) obj->m_detailColor->m_colorID = hasStyle(DecorStyle::Hell) ? chVoid : chDark;

                // Place a scaled inner decorative triangle (ID 1715) strictly inside the spike triangle, never wider than the base
                float rad = CC_DEGREES_TO_RADIANS(rot);
                CCPoint innerPos = {p.x - std::sin(rad) * 3.f, p.y - std::cos(rad) * 3.f};
                spawn(1715, innerPos, rot, 0.58f, z + 1, chGlow);

                if (!glowOnly && g_settings.density >= 1) {
                    CCPoint coreDotPos = {p.x - std::sin(rad) * 5.f, p.y - std::cos(rad) * 5.f};
                    spawn(1764, coreDotPos, rot, 0.24f, z + 2, chBase);
                }
                continue;
            }

            // --- BLOCKS & SLOPES ---
            if (glowOnly) {
                spawn(503, {p.x, p.y + 8.f}, rot, 0.85f, z + 2, chGlow);
                spawn(503, {p.x, p.y - 8.f}, rot + 180.f, 0.70f, z + 2, chGlow);
                continue;
            }

            if (hasStyle(DecorStyle::Glow)) {
                if (g_settings.structureFill) spawn(211, p, rot, 0.96f, z - 2, chDark);
                spawn(503, {p.x, p.y + 8.f}, rot, 0.88f, z + 1, chGlow);
                spawn(503, {p.x, p.y - 8.f}, rot + 180.f, 0.68f, z + 1, chGlow);
                spawn(1753, {p.x, p.y + 11.f}, rot, 0.75f, z + 2, chBase);
                spawn(1753, {p.x, p.y - 11.f}, rot, 0.75f, z + 2, chBase);
                if (g_settings.density >= 1) {
                    spawn(1764, {p.x - 9.f, p.y + 9.f}, rot, 0.32f, z + 3, chBase);
                    spawn(1764, {p.x + 9.f, p.y - 9.f}, rot, 0.32f, z + 3, chBase);
                }
                if (g_settings.density >= 2) {
                    spawn(1715, p, rot, 0.35f, z + 3, chBase);
                }
            }

            if (hasStyle(DecorStyle::Hell)) {
                if (g_settings.structureFill) spawn(211, p, rot, 0.96f, z - 2, chVoid);
                spawn(503, {p.x, p.y - 7.f}, rot + 180.f, 0.85f, z + 1, chGlow);
                spawn(1753, {p.x, p.y + 11.f}, rot, 0.78f, z + 2, chBase);
                spawn(1753, {p.x, p.y - 11.f}, rot, 0.78f, z + 2, chBase);
                if (g_settings.density >= 1) {
                    spawn(1764, {p.x - 9.f, p.y + 9.f}, rot, 0.36f, z + 3, chBase);
                    spawn(1764, {p.x + 9.f, p.y + 9.f}, rot, 0.36f, z + 3, chBase);
                    spawn(1764, {p.x - 9.f, p.y - 9.f}, rot, 0.36f, z + 3, chBase);
                    spawn(1764, {p.x + 9.f, p.y - 9.f}, rot, 0.36f, z + 3, chBase);
                }
                if (g_settings.density >= 2) {
                    spawn(1715, {p.x, p.y - 2.f}, rot, 0.42f, z + 3, chBase);
                }
            }

            if (hasStyle(DecorStyle::Core)) {
                if (g_settings.structureFill) spawn(211, p, rot, 0.96f, z - 2, chDark);
                spawn(1753, {p.x, p.y + 10.f}, rot, 0.82f, z + 1, chVoid);
                spawn(1753, {p.x, p.y - 10.f}, rot, 0.82f, z + 1, chVoid);
                spawn(1753, {p.x - 10.f, p.y}, rot + 90.f, 0.82f, z + 1, chVoid);
                spawn(1753, {p.x + 10.f, p.y}, rot + 90.f, 0.82f, z + 1, chVoid);
                spawn(1705, p, rot + 22.5f, 0.42f, z + 2, chVoid);
                spawn(1764, p, rot, 0.45f, z + 3, chBase);
                spawn(503, p, rot, 0.55f, z + 3, chGlow);
                if (g_settings.density >= 1) {
                    spawn(1764, {p.x - 9.f, p.y + 9.f}, rot, 0.28f, z + 4, chBase);
                    spawn(1764, {p.x + 9.f, p.y - 9.f}, rot, 0.28f, z + 4, chBase);
                }
            }

            if (g_settings.airDecor) {
                spawn(1764, {p.x - 10.f, p.y + 20.f}, 0.f, 0.28f, z + 4, chBase);
                if (g_settings.density >= 2) {
                    spawn(1715, {p.x + 10.f, p.y + 22.f}, 0.f, 0.28f, z + 4, chBase);
                }
            }
        }

        if (created->count() > 0) {
            lel->m_undoObjects->addObject(UndoObject::createWithArray(created, UndoCommand::New));
            m_editorUI->updateButtons();
        }
        char msg[64];
        std::snprintf(msg, sizeof(msg), "Decorated! +%u objs (Ctrl+Z to Undo)", created->count());
        Notification::create(msg, NotificationIcon::Success)->show();
        this->onClose(nullptr);
    }

public:
    static AutoDecorPopup* create(EditorUI* editorUI) {
        auto ret = new AutoDecorPopup();
        if (ret->init(editorUI)) { ret->autorelease(); return ret; }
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
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(AutoDecorEditorUI::onAutoDecorBtn));
            btn->setID("auto-decor-button"_spr);
            rightMenu->addChild(btn);
            rightMenu->updateLayout();
        }
        return true;
    }
    void onAutoDecorBtn(CCObject*) {
        auto selected = this->getSelectedObjects();
        if (!selected || selected->count() == 0) { Notification::create("Select at least 1 object!", NotificationIcon::Warning)->show(); return; }
        AutoDecorPopup::create(this)->show();
    }
};
