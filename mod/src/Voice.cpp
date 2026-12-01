// Collab Free - chat de voz.
//
// Micrófono: se graba con FMOD (el motor de audio que ya usa Geometry Dash), a 16 kHz,
// y se manda en pedacitos de 100 ms comprimidos a 8 bits (µ-law) por el servidor.
// Solo se manda cuando hablas (así se gasta muy poco internet).
// Reproducción: cada persona tiene su propio sonido en streaming con un pequeño colchón
// de audio para que no se corte si el internet se atrasa un poquito.

#include "Voice.hpp"
#include "Net.hpp"

#include <Geode/binding/FMODAudioEngine.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>

#ifdef GEODE_IS_WINDOWS
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#endif

using namespace geode::prelude;

namespace collab {

namespace {

constexpr unsigned RATE = 16000;            // muestras por segundo
constexpr unsigned CHUNK = 1600;            // 100 ms
constexpr unsigned REC_SAMPLES = RATE * 2;  // el micrófono graba en un círculo de 2 s
constexpr size_t PLAY_PRIME = 2400;         // 150 ms de colchón antes de empezar a sonar
constexpr size_t PLAY_MAX = 9600;           // 600 ms: si se acumula más, se descarta lo viejo
constexpr int MAX_INFLIGHT = 3;

// ---- compresión µ-law (la de las llamadas telefónicas)
uint8_t toUlaw(int pcm) {
    const int BIAS = 0x84, CLIP = 32635;
    int sign = (pcm >> 8) & 0x80;
    if (sign) pcm = -pcm;
    if (pcm > CLIP) pcm = CLIP;
    pcm += BIAS;
    int exponent = 7;
    for (int mask = 0x4000; (pcm & mask) == 0 && exponent > 0; mask >>= 1) exponent--;
    int mantissa = (pcm >> (exponent + 3)) & 0x0F;
    return (uint8_t)~(sign | (exponent << 4) | mantissa);
}

int16_t fromUlaw(uint8_t u) {
    u = (uint8_t)~u;
    int sign = u & 0x80;
    int exponent = (u >> 4) & 0x07;
    int mantissa = u & 0x0F;
    int sample = ((mantissa << 3) + 0x84) << exponent;
    sample -= 0x84;
    return (int16_t)(sign ? -sample : sample);
}

// ---- base64
std::string b64encode(std::vector<uint8_t> const& in) {
    static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((in.size() + 2) / 3 * 4);
    size_t i = 0;
    for (; i + 2 < in.size(); i += 3) {
        uint32_t v = (in[i] << 16) | (in[i + 1] << 8) | in[i + 2];
        out += T[(v >> 18) & 63]; out += T[(v >> 12) & 63]; out += T[(v >> 6) & 63]; out += T[v & 63];
    }
    if (i + 1 == in.size()) {
        uint32_t v = in[i] << 16;
        out += T[(v >> 18) & 63]; out += T[(v >> 12) & 63]; out += "==";
    } else if (i + 2 == in.size()) {
        uint32_t v = (in[i] << 16) | (in[i + 1] << 8);
        out += T[(v >> 18) & 63]; out += T[(v >> 12) & 63]; out += T[(v >> 6) & 63]; out += '=';
    }
    return out;
}

std::vector<uint8_t> b64decode(std::string const& in) {
    std::vector<uint8_t> out;
    int val = 0, bits = -8;
    for (unsigned char c : in) {
        int d;
        if (c >= 'A' && c <= 'Z') d = c - 'A';
        else if (c >= 'a' && c <= 'z') d = c - 'a' + 26;
        else if (c >= '0' && c <= '9') d = c - '0' + 52;
        else if (c == '+') d = 62;
        else if (c == '/') d = 63;
        else break; // '=' o cualquier otra cosa: se acabó
        val = (val << 6) | d;
        bits += 6;
        if (bits >= 0) {
            out.push_back((uint8_t)((val >> bits) & 0xFF));
            bits -= 8;
        }
    }
    return out;
}

FMOD::System* fmodSystem() {
    auto engine = FMODAudioEngine::get();
    return engine ? engine->m_system : nullptr;
}

} // namespace

// ------------------------------------------------------------------ una persona hablando

struct Speaker {
    std::mutex lock;
    std::deque<int16_t> buf;
    bool primed = false;
    float lastRx = -100.f;
    FMOD::Sound* sound = nullptr;
    FMOD::Channel* channel = nullptr;
};

// FMOD pide audio desde su propio hilo: se le da lo que haya (o silencio)
static FMOD_RESULT F_CALLBACK speakerRead(FMOD_SOUND* snd, void* data, unsigned int datalen) {
    auto out = static_cast<int16_t*>(data);
    unsigned n = datalen / 2;
    void* ud = nullptr;
    reinterpret_cast<FMOD::Sound*>(snd)->getUserData(&ud);
    auto sp = static_cast<Speaker*>(ud);
    if (!sp) { std::memset(data, 0, datalen); return FMOD_OK; }

    std::lock_guard<std::mutex> g(sp->lock);
    if (!sp->primed && sp->buf.size() >= PLAY_PRIME) sp->primed = true;
    unsigned i = 0;
    if (sp->primed) {
        while (i < n && !sp->buf.empty()) {
            out[i++] = sp->buf.front();
            sp->buf.pop_front();
        }
        if (sp->buf.empty()) sp->primed = false; // se acabó: vuelve a juntar colchón
    }
    for (; i < n; i++) out[i] = 0;
    return FMOD_OK;
}

// ------------------------------------------------------------------ general

Voice& Voice::get() {
    static Voice v;
    return v;
}

float Voice::volume() const {
    auto v = Mod::get()->getSettingValue<double>("voice-volume");
    return (float)std::clamp(v, 0.0, 2.0);
}

bool Voice::isSpeaking(std::string const& clientId) const {
    auto it = m_speakers.find(clientId);
    if (it == m_speakers.end()) return false;
    return m_clock - it->second->lastRx < 0.45f;
}

void Voice::setMuted(bool muted, bool announce) {
    m_muted = muted;
    if (muted) m_selfSpeaking = false;
    if (announce) {
        Notification::create(muted ? "Micrófono silenciado" : "Micrófono activado",
            muted ? NotificationIcon::Warning : NotificationIcon::Success, 0.8f)->show();
    }
}

void Voice::pollMuteKey() {
#ifdef GEODE_IS_WINDOWS
    // Shift derecho (0xA1) silencia o activa el micrófono. Solo cuenta si el juego está al frente.
    bool down = GetActiveWindow() != nullptr && (GetAsyncKeyState(VK_RSHIFT) & 0x8000) != 0;
    if (down && !m_keyWasDown) this->toggleMute();
    m_keyWasDown = down;
#endif
}

// ------------------------------------------------------------------ micrófono

bool Voice::startMic() {
    auto sys = fmodSystem();
    if (!sys) return false;

    int drivers = 0, connected = 0;
    if (sys->getRecordNumDrivers(&drivers, &connected) != FMOD_OK || connected <= 0) return false;

    FMOD_CREATESOUNDEXINFO info;
    std::memset(&info, 0, sizeof(info));
    info.cbsize = sizeof(info);
    info.numchannels = 1;
    info.defaultfrequency = RATE;
    info.format = FMOD_SOUND_FORMAT_PCM16;
    info.length = REC_SAMPLES * sizeof(int16_t);

    FMOD::Sound* snd = nullptr;
    if (sys->createSound(nullptr, FMOD_OPENUSER | FMOD_LOOP_NORMAL, &info, &snd) != FMOD_OK || !snd) return false;
    if (sys->recordStart(0, snd, true) != FMOD_OK) {
        snd->release();
        return false;
    }
    m_recSound = snd;
    m_readPos = 0;
    m_pending.clear();
    m_recording = true;
    return true;
}

void Voice::stopMic() {
    if (m_recording) {
        if (auto sys = fmodSystem()) sys->recordStop(0);
    }
    if (m_recSound) {
        static_cast<FMOD::Sound*>(m_recSound)->release();
        m_recSound = nullptr;
    }
    m_recording = false;
    m_selfSpeaking = false;
    m_hangover = 0;
    m_pending.clear();
}

void Voice::captureTick(float dt) {
    auto sys = fmodSystem();
    if (!sys) return;

    if (!m_recording) {
        m_micRetry -= dt;
        if (m_micRetry > 0.f) return;
        m_micRetry = 5.f;
        if (!this->startMic()) {
            if (!m_micFailedOnce) {
                m_micFailedOnce = true;
                Notification::create("No encuentro un micrófono (solo podrás escuchar)", NotificationIcon::Warning, 2.5f)->show();
            }
            return;
        }
        m_micFailedOnce = false;
        Notification::create("Chat de voz listo. Shift derecho silencia el micrófono", NotificationIcon::Success, 2.5f)->show();
    }

    auto snd = static_cast<FMOD::Sound*>(m_recSound);
    unsigned pos = 0;
    if (sys->getRecordPosition(0, &pos) != FMOD_OK) {
        // el micrófono se desconectó
        this->stopMic();
        return;
    }
    pos %= REC_SAMPLES;

    // lee todo lo nuevo que grabó el micrófono
    while (true) {
        unsigned avail = (pos + REC_SAMPLES - m_readPos) % REC_SAMPLES;
        if (avail < CHUNK) break;
        void *p1 = nullptr, *p2 = nullptr;
        unsigned l1 = 0, l2 = 0;
        if (snd->lock(m_readPos * sizeof(int16_t), CHUNK * sizeof(int16_t), &p1, &p2, &l1, &l2) != FMOD_OK) break;
        std::vector<int16_t> pcm(CHUNK);
        if (p1 && l1) std::memcpy(pcm.data(), p1, l1);
        if (p2 && l2) std::memcpy(reinterpret_cast<uint8_t*>(pcm.data()) + l1, p2, l2);
        snd->unlock(p1, p2, l1, l2);
        m_readPos = (m_readPos + CHUNK) % REC_SAMPLES;
        this->sendChunk(pcm);
    }
}

void Voice::sendChunk(std::vector<int16_t> const& pcm) {
    // qué tan fuerte suena este pedacito
    double sum = 0;
    for (auto s : pcm) sum += (double)s * s;
    float rms = (float)std::sqrt(sum / pcm.size());

    bool talking = false;
    if (!m_muted) {
        // el ruido de fondo se aprende solo cuando no hablas
        if (!m_selfSpeaking) m_noise = std::clamp(m_noise * 0.95f + rms * 0.05f, 80.f, 2500.f);
        float threshold = (std::max)(500.f, m_noise * 3.f);
        if (rms > threshold) m_hangover = 4; // sigue mandando 400 ms después de callarte
        else if (m_hangover > 0) m_hangover--;
        talking = m_hangover > 0;
    } else {
        m_hangover = 0;
    }
    m_selfSpeaking = talking;
    if (!talking) return;
    if (m_inflight >= MAX_INFLIGHT) return; // internet lento: se salta este pedacito

    std::vector<uint8_t> bytes(pcm.size());
    for (size_t i = 0; i < pcm.size(); i++) bytes[i] = toUlaw(pcm[i]);

    auto body = matjson::Value::object();
    body["d"] = b64encode(bytes);
    body["n"] = ++m_seq;
    m_inflight++;
    Net::get().call("/room/voice", std::move(body), [this](JsonResult) {
        if (m_inflight > 0) m_inflight--;
    }, 10);
}

// ------------------------------------------------------------------ escuchar

void Voice::onVoiceEvent(std::string const& from, std::string const& base64) {
    if (from.empty() || from == Net::get().clientId()) return;
    if (!Mod::get()->getSettingValue<bool>("voice-enabled")) return;

    auto bytes = b64decode(base64);
    if (bytes.empty() || bytes.size() > 8000) return;

    auto sys = fmodSystem();
    if (!sys) return;

    auto& slot = m_speakers[from];
    if (!slot) {
        slot = std::make_shared<Speaker>();
        FMOD_CREATESOUNDEXINFO info;
        std::memset(&info, 0, sizeof(info));
        info.cbsize = sizeof(info);
        info.numchannels = 1;
        info.defaultfrequency = RATE;
        info.format = FMOD_SOUND_FORMAT_PCM16;
        info.length = RATE * sizeof(int16_t); // 1 s que se repite: FMOD pide audio sin parar
        info.pcmreadcallback = speakerRead;
        info.userdata = slot.get();
        FMOD::Sound* snd = nullptr;
        if (sys->createSound(nullptr, FMOD_OPENUSER | FMOD_CREATESTREAM | FMOD_LOOP_NORMAL, &info, &snd) != FMOD_OK || !snd) {
            m_speakers.erase(from);
            return;
        }
        slot->sound = snd;
        FMOD::Channel* ch = nullptr;
        if (sys->playSound(snd, nullptr, false, &ch) == FMOD_OK) slot->channel = ch;
    }

    auto& sp = *slot;
    {
        std::lock_guard<std::mutex> g(sp.lock);
        for (auto b : bytes) sp.buf.push_back(fromUlaw(b));
        while (sp.buf.size() > PLAY_MAX) sp.buf.pop_front();
    }
    sp.lastRx = m_clock;
}

void Voice::cleanup(float dt) {
    m_clock += dt;
    float vol = this->volume();
    for (auto it = m_speakers.begin(); it != m_speakers.end();) {
        auto& sp = it->second;
        if (sp->channel) {
            sp->channel->setVolume(vol);
            bool playing = false;
            sp->channel->isPlaying(&playing);
            if (!playing) { // FMOD la paró (por ejemplo, al cambiar de escena): se vuelve a crear al hablar
                m_graveyard.push_back({m_clock, sp});
                it = m_speakers.erase(it);
                continue;
            }
        }
        // 20 s sin hablar: se libera
        if (m_clock - sp->lastRx > 20.f) {
            if (sp->channel) sp->channel->stop();
            m_graveyard.push_back({m_clock, sp});
            it = m_speakers.erase(it);
            continue;
        }
        ++it;
    }
    // los sonidos se sueltan unos segundos después, para que el hilo de audio no los pise
    for (auto it = m_graveyard.begin(); it != m_graveyard.end();) {
        if (m_clock - it->first > 3.f) {
            if (it->second->sound) it->second->sound->release();
            it->second->sound = nullptr;
            it = m_graveyard.erase(it);
        } else ++it;
    }
}

// ------------------------------------------------------------------ cada frame

void Voice::tick(float dt) {
    this->cleanup(dt);
    if (!Mod::get()->getSettingValue<bool>("voice-enabled")) {
        if (m_recording) this->stopMic();
        return;
    }
    this->pollMuteKey();
    this->captureTick(dt);
}

void Voice::stop(float dt) {
    if (m_recording) this->stopMic();
    for (auto& [id, sp] : m_speakers) {
        if (sp->channel) sp->channel->stop();
        m_graveyard.push_back({m_clock, sp});
    }
    m_speakers.clear();
    m_micRetry = 0.f;
    m_micFailedOnce = false;
    m_inflight = 0;
    this->cleanup(dt);
}

} // namespace collab
