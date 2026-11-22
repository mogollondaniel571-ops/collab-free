// Collab Free - herramientas para probar niveles: hitboxes y noclip.
//
// Hitboxes: se usan las de Geometry Dash ("show hitboxes") para que se vean juntas
// las de los objetos y la del jugador (cubo, nave, bola, ufo, wave, robot, spider,
// swing y duales). Además, el jugador deja un rastro de sus últimas hitboxes para
// calcular saltos frame perfect.
//
// Noclip: no mueres al chocar. Solo funciona en tus propios niveles (los del editor),
// para que no sirva para hacer trampa en niveles online.

#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/binding/PlayerObject.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/CCMenuItemToggler.hpp>
#include <deque>

using namespace geode::prelude;

namespace {

bool setting(char const* key) {
    return Mod::get()->getSettingValue<bool>(key);
}

bool hitboxesOn() { return setting("show-hitboxes"); }
bool trailOn() { return setting("hitbox-trail"); }
bool noclipOn() { return setting("noclip"); }

// cuántos frames se guardan en el rastro
constexpr size_t TRAIL_MAX = 45;

struct TrailFrame {
    CCRect p1;
    CCRect p2;
    bool dual = false;
};

void drawRectOutline(CCDrawNode* node, CCRect const& r, ccColor4F color) {
    CCPoint pts[4] = {
        {r.getMinX(), r.getMinY()},
        {r.getMaxX(), r.getMinY()},
        {r.getMaxX(), r.getMaxY()},
        {r.getMinX(), r.getMaxY()},
    };
    node->drawPolygon(pts, 4, {0, 0, 0, 0}, 0.35f, color);
}

bool playerActive(PlayerObject* p) {
    return p && p->isVisible() && !p->m_isDead;
}

// Dibuja las hitboxes del juego (objetos + jugador) y el rastro del jugador.
void drawHitboxes(GJBaseGameLayer* gl, std::deque<TrailFrame>& trail, bool& turnedOn) {
    if (!gl) return;
    if (!hitboxesOn()) {
        if (turnedOn) {
            // se apagan solo si las prendimos nosotros
            turnedOn = false;
            gl->m_isDebugDrawEnabled = false;
            if (gl->m_debugDrawNode) gl->m_debugDrawNode->clear();
            trail.clear();
        }
        return;
    }
    turnedOn = true;
    gl->m_isDebugDrawEnabled = true;
    gl->updateDebugDraw(); // GD dibuja las de los objetos y la del jugador
    auto node = gl->m_debugDrawNode;
    if (!node) return;
    node->setVisible(true);

    if (!trailOn()) {
        trail.clear();
        return;
    }
    TrailFrame f;
    if (playerActive(gl->m_player1)) f.p1 = gl->m_player1->getObjectRect();
    f.dual = playerActive(gl->m_player2);
    if (f.dual) f.p2 = gl->m_player2->getObjectRect();
    // no se agrega si el jugador no se movió (así el rastro muestra el camino, no un manchón)
    bool same = !trail.empty() && trail.back().p1.origin.equals(f.p1.origin)
        && (!f.dual || trail.back().p2.origin.equals(f.p2.origin));
    if (!same && f.p1.size.width > 0) trail.push_back(f);
    while (trail.size() > TRAIL_MAX) trail.pop_front();

    size_t n = trail.size();
    for (size_t i = 0; i + 1 < n; i++) { // el último ya lo dibuja GD
        float a = 0.15f + 0.55f * (float)i / (float)n;
        drawRectOutline(node, trail[i].p1, {1.f, 0.25f, 0.25f, a});
        if (trail[i].dual) drawRectOutline(node, trail[i].p2, {0.3f, 0.6f, 1.f, a});
    }
}

} // namespace

// ------------------------------------------------------------------ jugando el nivel

class $modify(CollabPracticePlayLayer, PlayLayer) {
    struct Fields {
        std::deque<TrailFrame> trail;
        bool hitboxesTurnedOn = false;
        CCLabelBMFont* noclipLabel = nullptr;
    };

    bool canNoclip() {
        // solo en tus niveles del editor: en niveles online sería trampa
        return m_level && m_level->m_levelType == GJLevelType::Editor;
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        drawHitboxes(this, m_fields->trail, m_fields->hitboxesTurnedOn);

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

    void resetLevel() {
        PlayLayer::resetLevel();
        m_fields->trail.clear();
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        // el "pincho anti trampa" del inicio del nivel siempre mata (lo pide el juego)
        if (noclipOn() && this->canNoclip() && object != m_anticheatSpike) return;
        PlayLayer::destroyPlayer(player, object);
    }
};

// ------------------------------------------------------------------ probando en el editor

// En el editor, al probar el nivel no mueres (GD marca dónde chocaste), así que solo
// hacen falta las hitboxes.
class $modify(CollabPracticeEditor, LevelEditorLayer) {
    struct Fields {
        std::deque<TrailFrame> trail;
        bool hitboxesTurnedOn = false;
        bool wasPlaying = false;
    };

    void postUpdate(float dt) {
        LevelEditorLayer::postUpdate(dt);
        bool playing = m_playbackMode == PlaybackMode::Playing;
        if (playing && !m_fields->wasPlaying) m_fields->trail.clear();
        m_fields->wasPlaying = playing;
        if (playing) drawHitboxes(this, m_fields->trail, m_fields->hitboxesTurnedOn);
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
        add("show-hitboxes", "Hitboxes", menu_selector(CollabPracticePause::onHitboxes));
        add("hitbox-trail", "Rastro", menu_selector(CollabPracticePause::onTrail));
        add("noclip", "Noclip (tus niveles)", menu_selector(CollabPracticePause::onNoclip));
    }

    void flip(char const* key) {
        Mod::get()->setSettingValue<bool>(key, !setting(key));
    }
    void onHitboxes(CCObject*) { this->flip("show-hitboxes"); }
    void onTrail(CCObject*) { this->flip("hitbox-trail"); }
    void onNoclip(CCObject*) { this->flip("noclip"); }
};
