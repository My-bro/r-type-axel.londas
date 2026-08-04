/*
** R-Type — cible WebAssembly
**
** Remplace <SFML/Audio.hpp>, sur SDL_mixer.
**
** SFML sépare Music (flux) et Sound + SoundBuffer (échantillon en mémoire) ;
** SDL_mixer fait la même distinction avec Mix_Music et Mix_Chunk, si bien que
** la correspondance est directe.
*/

#ifndef WASM_SHIM_SFML_AUDIO_HPP_
    #define WASM_SHIM_SFML_AUDIO_HPP_

#include <memory>
#include <string>

#include "System.hpp"

namespace sf {

namespace priv {
struct MusicData;
struct ChunkData;
}

class SoundSource {
    public:
        enum Status { Stopped, Paused, Playing };

        virtual ~SoundSource() = default;

        virtual void setVolume(float volume) { _volume = volume; }
        float getVolume() const { return _volume; }
        virtual void setPitch(float pitch) { _pitch = pitch; }
        float getPitch() const { return _pitch; }

        virtual void play() = 0;
        virtual void pause() = 0;
        virtual void stop() = 0;
        virtual Status getStatus() const = 0;

    protected:
        float _volume{100.f};
        float _pitch{1.f};
};

class SoundBuffer {
    public:
        SoundBuffer();
        SoundBuffer(const SoundBuffer &other);
        SoundBuffer &operator=(const SoundBuffer &other);
        ~SoundBuffer();

        bool loadFromFile(const std::string &path);
        Time getDuration() const;

        /** Réservé à l'implémentation SDL. */
        const std::shared_ptr<priv::ChunkData> &data() const { return _data; }

    private:
        std::shared_ptr<priv::ChunkData> _data;
};

class Sound : public SoundSource {
    public:
        Sound() = default;
        explicit Sound(const SoundBuffer &buffer) { setBuffer(buffer); }
        ~Sound() override = default;

        void setBuffer(const SoundBuffer &buffer) { _buffer = &buffer; }
        const SoundBuffer *getBuffer() const { return _buffer; }
        void setLoop(bool loop) { _loop = loop; }
        bool getLoop() const { return _loop; }

        void play() override;
        void pause() override;
        void stop() override;
        Status getStatus() const override;

    private:
        const SoundBuffer *_buffer{nullptr};
        bool _loop{false};
        int _channel{-1};
};

class Music : public SoundSource {
    public:
        Music();
        ~Music() override;

        Music(const Music &) = delete;
        Music &operator=(const Music &) = delete;

        bool openFromFile(const std::string &path);
        void setLoop(bool loop) { _loop = loop; }
        bool getLoop() const { return _loop; }

        void setVolume(float volume) override;
        void play() override;
        void pause() override;
        void stop() override;
        Status getStatus() const override;

    private:
        std::shared_ptr<priv::MusicData> _data;
        bool _loop{false};
};

}

#endif /* !WASM_SHIM_SFML_AUDIO_HPP_ */
