#pragma once

// Chat de voz de la sala: captura el micrófono con el audio del propio juego (FMOD),
// manda el sonido por el servidor y reproduce lo que dicen los demás.

#include <Geode/Geode.hpp>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include <deque>

namespace collab {

struct Speaker; // lo que se oye de una persona

class Voice {
public:
    static Voice& get();

    /// Se llama cada frame mientras estás en una sala.
    void tick(float dt);
    /// Al salir de la sala: apaga el micrófono y los sonidos.
    void stop(float dt = 0.f);
    /// Llegó un pedacito de audio de otra persona.
    void onVoiceEvent(std::string const& from, std::string const& base64);

    bool muted() const { return m_muted; }
    void setMuted(bool muted, bool announce = true);
    void toggleMute() { this->setMuted(!m_muted); }
    /// ¿El micrófono está funcionando?
    bool micOk() const { return m_recording; }
    /// ¿Tú estás hablando ahora mismo?
    bool selfSpeaking() const { return m_selfSpeaking; }
    /// ¿Esa persona está hablando ahora mismo?
    bool isSpeaking(std::string const& clientId) const;

    /// Volumen general de lo que oyes (0..1).
    float volume() const;

private:
    bool startMic();
    void stopMic();
    void captureTick(float dt);
    void sendChunk(std::vector<int16_t> const& pcm);
    void pollMuteKey();
    void cleanup(float dt);

    // micrófono
    void* m_recSound = nullptr; // FMOD::Sound*
    bool m_recording = false;
    unsigned m_readPos = 0;
    float m_micRetry = 0.f;
    bool m_micFailedOnce = false;

    // envío
    bool m_muted = false;
    bool m_selfSpeaking = false;
    float m_noise = 300.f;
    int m_hangover = 0;
    int m_inflight = 0;
    int m_seq = 0;
    std::vector<int16_t> m_pending; // para armar pedazos de tamaño fijo

    // recepción
    std::unordered_map<std::string, std::shared_ptr<Speaker>> m_speakers;
    std::vector<std::pair<float, std::shared_ptr<Speaker>>> m_graveyard;
    float m_clock = 0.f;

    bool m_keyWasDown = false;
};

} // namespace collab
