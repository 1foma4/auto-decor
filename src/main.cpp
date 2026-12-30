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
    Glow   = 0,
    Effect = 1,
    Retro  = 2,
    Pixel  = 3,
    Core   = 4,
    Hell   = 5,
    Modern = 6,
    Count  = 7
};

static const char* styleName(DecorStyle s) {
    switch (s) {
        case DecorStyle::Glow:   return "GLOW";
        case DecorStyle::Effect: return "EFFECT";
        case DecorStyle::Retro:  return "RETRO";
        case DecorStyle::Pixel:  return "PIXEL";
        case DecorStyle::Core:   return "CORE";
        case DecorStyle::Hell:   return "HELL";
        case DecorStyle::Modern: return "MODERN";
        default: return "";
    }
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
    float r = col.r / 255.f;
    float g = col.g / 255.f;
    float b = col.b / 255.f;
    float mx = std::max({r, g, b});
    float mn = std::min({r, g, b});
    float d = mx - mn;

    v = mx;
    s = (mx == 0.f) ? 0.f : (d / mx);

    if (d == 0.f) {
        h = 0.f;
    } else if (mx == r) {
        h = 60.f * std::fmod(((g - b) / d), 6.f);
    } else if (mx == g) {
        h = 60.f * (((b - r) / d) + 2.f);
    } else {
        h = 60.f * (((r - g) / d) + 4.f);
    }
    if (h < 0.f) h += 360.f;
}

static ccColor3B scaleColor(ccColor3B col, float factor) {
    return {
        static_cast<GLubyte>(std::clamp(std::round(col.r * factor), 0.f, 255.f)),
        static_cast<GLubyte>(std::clamp(std::round(col.g * factor), 0.f, 255.f)),
        static_cast<GLubyte>(std::clamp(std::round(col.b * factor), 0.f, 255.f))
    };
}

class ColorPicker2D : public CCNode, public CCTouchDelegate {
protected:
    float m_hue = 295.f;
    float m_sat = 0.85f;
    float m_val = 0.59f;

    CCSize m_svSize = {140.f, 86.f};
    CCSize m_hueSize = {14.f, 86.f};
    float m_gap = 8.f;

    CCDrawNode* m_svCursor = nullptr;
    CCDrawNode* m_hueCursor = nullptr;

    enum class DragMode { None, SV, Hue };
    DragMode m_drag = DragMode::None;

    std::function<void(ccColor3B)> m_onChange;

    bool init(std::function<void(ccColor3B)> onChange) {
        if (!CCNode::init()) return false;
        m_onChange = std::move(onChange);

        float totalW = m_svSize.width + m_gap + m_hueSize.width;
        float totalH = m_svSize.height;
        this->setContentSize({totalW, totalH});

        constexpr int cols = 20;
        constexpr int rows = 14;
        float cw = m_svSize.width / cols;
        float ch = m_svSize.height / rows;

        for (int y = 0; y < rows; ++y) {
            for (int x = 0; x < cols; ++x) {
                auto cell = CCLayerColor::create({255, 255, 255, 255}, cw + 0.5f, ch + 0.5f);
                cell->setPosition({x * cw, y * ch});
                cell->setTag(1000 + y * cols + x);
                this->addChild(cell);
            }
        }

        constexpr int hueSteps = 36;
        float hh = m_hueSize.height / hueSteps;
        float hueX = m_svSize.width + m_gap;
        for (int i = 0; i < hueSteps; ++i) {
            float segH = (static_cast<float>(hueSteps - 1 - i) / (hueSteps - 1)) * 360.f;
            auto c = hsvToRgb(segH, 1.f, 1.f);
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
        constexpr int cols = 20;
        constexpr int rows = 14;
        for (int y = 0; y < rows; ++y) {
            float v = static_cast<float>(y) / (rows - 1);
            for (int x = 0; x < cols; ++x) {
                float s = static_cast<float>(x) / (cols - 1);
                if (auto cell = typeinfo_cast<CCLayerColor*>(this->getChildByTag(1000 + y * cols + x))) {
                    cell->setColor(hsvToRgb(m_hue, s, v));
                }
            }
        }
    }

    void updateCursors() {
        m_svCursor->clear();
        CCPoint p = {m_sat * m_svSize.width, m_val * m_svSize.height};
        m_svCursor->drawCircle(p, 4.5f, {0, 0, 0, 0}, 1.2f, {1.f, 1.f, 1.f, 1.f}, 16);

        m_hueCursor->clear();
        float hy = (1.f - (m_hue / 360.f)) * m_hueSize.height;
        float hx = m_svSize.width + m_gap;
        CCPoint rect[4] = {
            {hx - 1.f, hy - 2.f},
            {hx + m_hueSize.width + 1.f, hy - 2.f},
            {hx + m_hueSize.width + 1.f, hy + 2.f},
            {hx - 1.f, hy + 2.f}
        };
        m_hueCursor->drawPolygon(rect, 4, {0, 0, 0, 0}, 1.2f, {1.f, 1.f, 1.f, 1.f});
    }

    void applyTouch(CCPoint local) {
        if (m_drag == DragMode::SV) {
            m_sat = std::clamp(local.x / m_svSize.width, 0.f, 1.f);
            m_val = std::clamp(local.y / m_svSize.height, 0.f, 1.f);
            this->updateCursors();
            if (m_onChange) m_onChange(this->getColor());
        } else if (m_drag == DragMode::Hue) {
            float normY = std::clamp(local.y / m_hueSize.height, 0.f, 1.f);
            m_hue = (1.f - normY) * 360.f;
            this->rebuildSV();
            this->updateCursors();
            if (m_onChange) m_onChange(this->getColor());
        }
    }

public:
    static ColorPicker2D* create(std::function<void(ccColor3B)> onChange) {
        auto ret = new ColorPicker2D();
        if (ret->init(std::move(onChange))) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    ccColor3B getColor() const {
        return hsvToRgb(m_hue, m_sat, m_val);
    }

    void setColor(ccColor3B col) {
        rgbToHsv(col, m_hue, m_sat, m_val);
        this->rebuildSV();
        this->updateCursors();
    }

    void onEnter() override {
        CCNode::onEnter();
        CCTouchDispatcher::get()->addTargetedDelegate(this, -500, true);
    }

    void onExit() override {
        CCTouchDispatcher::get()->removeDelegate(this);
        CCNode::onExit();
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        if (!this->isVisible()) return false;
        CCPoint local = this->convertToNodeSpace(touch->getLocation());

        CCRect svRect = {0.f, 0.f, m_svSize.width, m_svSize.height};
        CCRect hueRect = {m_svSize.width + m_gap - 3.f, 0.f, m_hueSize.width + 6.f, m_hueSize.height};

        if (svRect.containsPoint(local)) {
            m_drag = DragMode::SV;
            this->applyTouch(local);
            return true;
        }
        if (hueRect.containsPoint(local)) {
            m_drag = DragMode::Hue;
            this->applyTouch(local);
            return true;
        }
        return false;
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        if (m_drag == DragMode::None) return;
        this->applyTouch(this->convertToNodeSpace(touch->getLocation()));
    }

    void ccTouchEnded(CCTouch*, CCEvent*) override {
        m_drag = DragMode::None;
    }
};
