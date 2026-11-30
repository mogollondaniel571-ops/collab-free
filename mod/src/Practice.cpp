// Collab Free - herramienta para probar niveles: noclip.
//
// Noclip: no mueres al chocar. Solo funciona en tus propios niveles (los del editor),
// para que no sirva para hacer trampa en niveles online.

#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/binding/PlayerObject.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/CCMenuItemToggler.hpp>

using namespace geode::prelude;

namespace {

bool setting(char const* key) {
    return Mod::get()->getSettingValue<bool>(key);
}

bool noclipOn() { return setting("noclip"); }

} // namespace

// ------------------------------------------------------------------ jugando el nivel

class $modify(CollabPracticePlayLayer, PlayLayer) {
    struct Fields {
        CCLabelBMFont* noclipLabel = nullptr;
    };

    bool canNoclip() {
        // solo en tus niveles del editor: en niveles online sería trampa
        return m_level && m_level->m_levelType == GJLevelType::Editor;
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        bool showLabel = noclipOn() && this->canNoclip();
        if (showLabel && !m_fields->noclipLabel) {
            auto label = CCLabelBMFont::create("Noclip", "bigFont.fnt");
            label->setScale(0.35f);
            label->setOpacity(150);
            label->setAnchorPoint({0.f, 0.f});
            label->setPosition({5.f, 5.f});
            label->setID("collab-noclip-label"_spr);
            this->addChild(label, 1000);
            m_fields->noclipLabel = label;
        }
        if (m_fields->noclipLabel) m_fields->noclipLabel->setVisible(showLabel);
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        // el "pincho anti trampa" del inicio del nivel siempre mata (lo pide el juego)
        if (noclipOn() && this->canNoclip() && object != m_anticheatSpike) return;
        PlayLayer::destroyPlayer(player, object);
    }
};

// ------------------------------------------------------------------ botones en la pausa

class $modify(CollabPracticePause, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        auto win = CCDirector::get()->getWinSize();

        auto menu = CCMenu::create();
        menu->setID("collab-practice-menu"_spr);
        menu->setPosition({0, 0});
        this->addChild(menu, 10);

        float x = 22.f;
        float y = win.height / 2 + 40.f;
        auto add = [&](char const* key, char const* text, SEL_MenuHandler sel) {
            auto toggle = CCMenuItemToggler::createWithStandardSprites(this, sel, 0.6f);
            toggle->toggle(setting(key));
            toggle->setPosition({x, y});
            menu->addChild(toggle);
            auto label = CCLabelBMFont::create(text, "bigFont.fnt");
            label->setScale(0.32f);
            label->setAnchorPoint({0.f, 0.5f});
            label->setPosition({x + 16.f, y});
            this->addChild(label, 10);
            y -= 30.f;
        };
        add("noclip", "Noclip (tus niveles)", menu_selector(CollabPracticePause::onNoclip));
    }

    void flip(char const* key) {
        Mod::get()->setSettingValue<bool>(key, !setting(key));
    }
    void onNoclip(CCObject*) { this->flip("noclip"); }
};
