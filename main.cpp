// Fluttershy UI Enhancer — the companion mod for the Fluttershy texture pack.
// The texture pack owns the artwork; this mod owns the colours Geometry Dash
// paints at runtime. Every hook below is on a class in the game's own Geode
// bindings table (AppData/Local/GeometryDash/geode/bindings.json). Nothing here
// walks a level: GameObject is skipped before any comparison, so a level's own
// colours and colour triggers are untouched.

#include <Geode/Geode.hpp>
#include <Geode/modify/GJGarageLayer.hpp>
#include <Geode/modify/LeaderboardsLayer.hpp>
#include <Geode/modify/LevelBrowserLayer.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/LevelSearchLayer.hpp>
#include <Geode/modify/LevelSelectLayer.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/ProfilePage.hpp>
#include <Geode/modify/PlayLayer.hpp>

// The colour maths uses std::max / std::min on initializer lists and std::abs
// on ints; MSVC does not guarantee either through cocos2d's own includes.
#include <algorithm>
#include <cmath>
#include <cstdlib>

using namespace geode::prelude;

namespace fsui {

inline ccColor3B pink()   { return {243, 181, 222}; }   // #F3B5DE
inline ccColor3B yellow() { return {250, 242, 128}; }   // #FAF280
inline ccColor4B veil()   { return {250, 220, 240, 120}; } // translucent pastel

// plain cocos tags, so this mod needs no node-ids dependency
int const kBackdropTag = 7301;
int const kVeilTag     = 7302;

// ------------------------------------------------------------------ settings

inline bool on(char const* id) {
    auto mod = Mod::get();
    // a scene can be built before Geode has finished loading this mod
    if (!mod) return false;
    return mod->getSettingValue<bool>("enabled") &&
           mod->getSettingValue<bool>(id);
}

// ------------------------------------------------------------------- colours

inline bool closeTo(ccColor3B const& c, ccColor3B const& t, int tol) {
    return std::abs(int(c.r) - int(t.r)) <= tol &&
           std::abs(int(c.g) - int(t.g)) <= tol &&
           std::abs(int(c.b) - int(t.b)) <= tol;
}

// Candidate browns: values the engine has been seen to use for cell and panel
// fills. Exact values, not a hue rule, so brown-ish artwork survives.
inline bool isMenuBrown(ccColor3B const& c) {
    static ccColor3B const list[] = {
        {161,  88,  44},   // level cell, warm
        {191, 114,  62},   // level cell, selected
        {127,  95,  63},   // level cell, list build
        {140, 105,  70},   // level cell, list build, selected
        {151, 112,  74},   // list / leaderboard panel
        {120,  90,  60},   // darker panel
        {163, 120,  80},   // leaderboard header
        {100,  75,  50},   // achievement row
    };
    for (auto const& w : list) if (closeTo(c, w, 8)) return true;
    return false;
}

// A CCLayerColor can only be a painted rectangle, so a brown *shape* is safe to
// retint there even if the engine picks a slightly different value.
inline bool isBrownRect(ccColor3B const& c) {
    int const mx = std::max({c.r, c.g, c.b});
    int const mn = std::min({c.r, c.g, c.b});
    return mx >= 85 && mx <= 180 && c.r >= c.g && c.g >= c.b &&
           (mx - mn) >= 20 && c.b <= 100;
}

// Near-pure green / cyan: the engine's progress fills and its plain utility
// buttons are literal primaries, and nothing drawn for this pack is.
inline bool isGreen(ccColor3B const& c) {
    return c.g >= 150 &&
           int(c.g) - int(c.r) >= 70 &&
           int(c.g) - int(c.b) >= 70;
}
inline bool isCyan(ccColor3B const& c) {
    return c.g >= 150 && c.b >= 150 &&
           int(c.g) - int(c.r) >= 70 &&
           int(c.b) - int(c.r) >= 70;
}
inline bool isDim(ccColor3B const& c) {
    return (int(c.r) + int(c.g) + int(c.b)) / 3 <= 130;
}

// --------------------------------------------------------------------- walks

struct Walk {
    int nodes = 0;
    int tinted = 0;
    bool rows = false;
    bool bars = false;
    int cap = 4000;
};
inline int tintOne(CCNode* node, Walk& w) {
    if (auto lc = typeinfo_cast<CCLayerColor*>(node)) {
        ccColor3B const cur = lc->getColor();
        if (w.rows && (isMenuBrown(cur) || isBrownRect(cur))) {
            lc->setColor(pink());
            return 1;
        }
        if (w.bars && isCyan(cur))  { lc->setColor(yellow()); return 1; }
        if (w.bars && isGreen(cur)) { lc->setColor(pink());   return 1; }
        return 0;
    }
    if (auto sp = typeinfo_cast<CCSprite*>(node)) {
        ccColor3B const cur = sp->getColor();
        if (w.rows && isMenuBrown(cur)) { sp->setColor(pink()); return 1; }
        if (w.bars && isCyan(cur))      { sp->setColor(yellow()); return 1; }
        if (w.bars && isGreen(cur))     { sp->setColor(pink());   return 1; }
    }
    return 0;
}

inline void walk(CCNode* root, Walk& w, int depth) {
    if (!root || w.nodes >= w.cap) return;
    for (auto child : CCArrayExt<CCNode*>(root->getChildren())) {
        if (!child || w.nodes >= w.cap) return;
        ++w.nodes;
        // a level's own objects are never interface chrome
        if (typeinfo_cast<GameObject*>(child)) continue;
        w.tinted += tintOne(child, w);
        if (depth > 0) walk(child, w, depth - 1);
    }
}

inline int tint(CCNode* root, bool rows, bool bars, int depth = 6) {
    Walk w;
    w.rows = rows;
    w.bars = bars;
    walk(root, w, depth);
    return w.tinted;
}

// Hide the engine's own full-screen flat backdrops and put a pastel gradient
// behind the content. Only CCLayerColor nodes covering the scene are touched,
// so art (CCSprite) and panels are left alone.
inline int hideBackdrops(CCNode* host) {
    if (!host) return 0;
    auto const size = host->getContentSize();
    if (size.width <= 0.f || size.height <= 0.f) return 0;
    int hidden = 0;
    for (auto child : CCArrayExt<CCNode*>(host->getChildren())) {
        if (!child) continue;
        auto lc = typeinfo_cast<CCLayerColor*>(child);
        if (!lc) continue;
        if (lc->getTag() == kBackdropTag) continue;
        if (child->getContentSize().width * child->getScaleX() < size.width * 0.90f) continue;
        if (child->getContentSize().height * child->getScaleY() < size.height * 0.55f) continue;
        if (!isDim(lc->getColor())) continue;
        lc->setVisible(false);
        ++hidden;
    }
    return hidden;
}

inline CCNode* addBackdrop(CCNode* host) {
    if (!host) return nullptr;
    if (auto old = host->getChildByTag(kBackdropTag)) return old;
    auto const win = CCDirector::sharedDirector()->getWinSize();
    // the two-colour layer is what makes it read as a soft gradient; if this
    // SDK does not carry it, a flat pink layer is the fallback, not a failure
    CCNode* bg = CCLayerGradient::create(ccc4(250, 220, 238, 255), ccc4(255, 248, 214, 255));
    if (!bg) bg = CCLayerColor::create(ccc4(250, 220, 238, 255), win.width, win.height);
    if (!bg) return nullptr;
    bg->setContentSize(win);
    bg->setAnchorPoint({0.f, 0.f});
    bg->setPosition({0.f, 0.f});
    bg->setTag(kBackdropTag);
    host->addChild(bg, -1000);
    return bg;
}

// A multiply can only darken, so art has to be veiled from above: a translucent
// pastel layer drawn directly over the scene's backdrop sprite.
inline CCNode* veilOver(CCNode* host, ccColor4B colour, float minW, float minH) {
    if (!host) return nullptr;
    auto const win = CCDirector::sharedDirector()->getWinSize();
    bool found = false;
    int z = 0;
    for (auto child : CCArrayExt<CCNode*>(host->getChildren())) {
        auto sp = typeinfo_cast<CCSprite*>(child);
        if (!sp || typeinfo_cast<GameObject*>(sp)) continue;
        auto const c = sp->getContentSize();
        if (c.width * sp->getScaleX() < win.width * minW) continue;
        if (c.height * sp->getScaleY() < win.height * minH) continue;
        z = std::max(z, sp->getZOrder());
        found = true;
    }
    if (!found) return nullptr;
    if (z >= 2) {
        log::info("backdrop sprite sits above the content (z {}), veil skipped", z);
        return nullptr;
    }
    if (auto old = host->getChildByTag(kVeilTag)) return old;
    auto mask = CCLayerColor::create(colour, win.width, win.height);
    if (!mask) return nullptr;
    mask->setAnchorPoint({0.f, 0.f});
    mask->setPosition({0.f, 0.f});
    mask->setTag(kVeilTag);
    host->addChild(mask, z + 1);
    return mask;
}

inline void pastelBackdrop(CCNode* host) {
    int const hidden = hideBackdrops(host);
    if (hidden > 0) {
        addBackdrop(host);
        log::info("backdrop: {} flat layer(s) hidden, gradient drawn", hidden);
        return;
    }
    if (veilOver(host, veil(), 0.80f, 0.70f)) {
        log::info("backdrop: no flat layer found, translucent veil drawn instead");
        return;
    }
    addBackdrop(host);
    log::info("backdrop: nothing recognised, gradient drawn behind the scene");
}

// The official level-select art is one screen-filling sprite; veil it so it
// reads pastel while keeping its drawing.
inline CCNode* washLevelSelect(CCNode* host) {
    return veilOver(host, veil(), 0.80f, 0.70f);
}

inline void sweepRows(CCNode* host)  { tint(host, true, false); }
inline void sweepGreen(CCNode* host) { tint(host, false, true); }

} // namespace fsui
// --------------------------------------------------------------- the garage

class $modify(FSGarageLayer, GJGarageLayer) {
    bool init() {
        if (!GJGarageLayer::init()) return false;
        if (fsui::on("garage-background")) fsui::pastelBackdrop(this);
        if (fsui::on("list-rows"))
            this->schedule(schedule_selector(FSGarageLayer::sweep), 0.30f);
        return true;
    }

    void sweep(float) {
        fsui::sweepRows(this);
    }
};

// -------------------------------------------------- online and search menus

class $modify(FSLevelBrowserLayer, LevelBrowserLayer) {
    bool init(GJSearchObject* search) {
        if (!LevelBrowserLayer::init(search)) return false;
        if (fsui::on("backgrounds")) fsui::pastelBackdrop(this);
        if (fsui::on("list-rows"))
            this->schedule(schedule_selector(FSLevelBrowserLayer::sweep), 0.30f);
        return true;
    }

    void sweep(float) {
        fsui::sweepRows(this);
    }
};

class $modify(FSLevelSearchLayer, LevelSearchLayer) {
    bool init() {
        if (!LevelSearchLayer::init()) return false;
        if (fsui::on("backgrounds")) fsui::pastelBackdrop(this);
        if (fsui::on("list-rows"))
            this->schedule(schedule_selector(FSLevelSearchLayer::sweep), 0.30f);
        return true;
    }

    void sweep(float) {
        fsui::sweepRows(this);
    }
};

class $modify(FSLevelInfoLayer, LevelInfoLayer) {
    bool init(GJGameLevel* level) {
        if (!LevelInfoLayer::init(level)) return false;
        if (fsui::on("backgrounds")) fsui::pastelBackdrop(this);
        if (fsui::on("green-ui"))
            this->schedule(schedule_selector(FSLevelInfoLayer::sweep), 0.30f, 10, 0.0f);
        return true;
    }

    void sweep(float) {
        fsui::sweepGreen(this);
    }
};

class $modify(FSLevelSelectLayer, LevelSelectLayer) {
    bool init(int page) {
        if (!LevelSelectLayer::init(page)) return false;
        if (fsui::on("level-select-wash")) {
            bool const veiled = fsui::washLevelSelect(this) != nullptr;
            log::info("level-select veil: {}", veiled);
        }
        return true;
    }
};

class $modify(FSLeaderboardsLayer, LeaderboardsLayer) {
    bool init(LeaderboardType type, LeaderboardStat stat) {
        if (!LeaderboardsLayer::init(type, stat)) return false;
        if (fsui::on("backgrounds")) fsui::pastelBackdrop(this);
        if (fsui::on("list-rows"))
            this->schedule(schedule_selector(FSLeaderboardsLayer::sweep), 0.30f);
        return true;
    }

    void sweep(float) {
        fsui::sweepRows(this);
    }
};

// ------------------------------------------------------- main menu and profile

class $modify(FSMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        if (fsui::on("green-ui"))
            this->schedule(schedule_selector(FSMenuLayer::sweep), 0.30f, 10, 0.0f);
        return true;
    }

    void sweep(float) {
        fsui::sweepGreen(this);
    }
};

class $modify(FSProfilePage, ProfilePage) {
    bool init(GJUserScore* score) {
        if (!ProfilePage::init(score)) return false;
        if (fsui::on("backgrounds")) fsui::pastelBackdrop(this);
        if (fsui::on("list-rows"))
            this->schedule(schedule_selector(FSProfilePage::sweep), 0.30f);
        return true;
    }

    void sweep(float) {
        fsui::sweepRows(this);
    }
};

// ------------------------------------------------------------ inside a level

class $modify(FSPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontSave) {
        if (!PlayLayer::init(level, useReplay, dontSave)) return false;
        if (fsui::on("green-ui")) {
            // the fills are built with the layer, but a level can also be
            // entered in practice mode; sweep a few times, then stop
            this->schedule(schedule_selector(FSPlayLayer::sweep), 0.25f, 20, 0.0f);
        }
        return true;
    }

    void sweep(float) {
        // depth 3 only: PlayLayer holds the whole level under one child, and
        // the progress fills sit just above it, not at the very top of the tree
        fsui::tint(this, false, true, 3);
    }
};

$on_mod(Loaded) {
    log::info("Fluttershy UI Enhancer: pink #{:02X}{:02X}{:02X}, yellow #{:02X}{:02X}{:02X}",
        static_cast<int>(fsui::pink().r), static_cast<int>(fsui::pink().g), static_cast<int>(fsui::pink().b),
        static_cast<int>(fsui::yellow().r), static_cast<int>(fsui::yellow().g), static_cast<int>(fsui::yellow().b));
}