#include "base/sound.h"

#include "base/log.h"
#include "base/platform.h"

#include <miniaudio.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <utility>
#include <vector>

namespace {

constexpr float kFullWithin = 25;               // metres: closer than that nothing gets louder
constexpr float kGlide = 0.03f, kFade = 0.05f;  // seconds until loudness and side have followed; until a loop that was stopped is silent

struct Recorded {
    std::vector<float> samples;
    float step = 1;                             // of its samples for one of the output
};
struct Voice {
    bool on = false, loops = false, ends = false;
    uint32_t turn = 0;
    const Recorded* sound = nullptr;
    double at = 0;
    SoundPlace place;
    float loud = 0, pitch = 1;
    float left = 0, right = 0, pitched = 1;     // as they are now; they glide
    bool fresh = true;
};

uint32_t number(const uint8_t* b, int bytes)
{
    uint32_t n = 0;
    for (int i = 0; i < bytes; ++i) n |= static_cast<uint32_t>(b[i]) << (8 * i);
    return n;
}
// Only what our own tool writes, and what comes close: 16 bits, any rate, any number of channels, of which the first is taken.
bool read_wav(const std::vector<uint8_t>& file, Recorded& out)
{
    if (file.size() < 44 || std::memcmp(file.data(), "RIFF", 4) != 0 || std::memcmp(file.data() + 8, "WAVE", 4) != 0) return false;
    uint32_t channels = 0, rate = 0, bits = 0;
    for (size_t at = 12; at + 8 <= file.size();) {
        const uint8_t* chunk = file.data() + at;
        const size_t size = number(chunk + 4, 4), room = file.size() - at - 8;
        if (std::memcmp(chunk, "fmt ", 4) == 0 && size >= 16 && room >= 16) {
            if (number(chunk + 8, 2) != 1) return false;
            channels = number(chunk + 10, 2), rate = number(chunk + 12, 4), bits = number(chunk + 22, 2);
        } else if (std::memcmp(chunk, "data", 4) == 0) {
            if (bits != 16 || channels == 0 || channels > 8 || rate < 4000 || rate > 192000) return false;
            const size_t frames = std::min(size, room) / (size_t{2} * channels);
            for (size_t i = 0; i < frames; ++i) out.samples.push_back(static_cast<float>(static_cast<int16_t>(number(chunk + 8 + i * 2 * channels, 2))) / 32768.0f);
            out.step = static_cast<float>(rate) / static_cast<float>(kSoundRate);
            return out.samples.size() > 1;
        }
        at += 8 + size + (size & 1);
        if (size > file.size()) return false;
    }
    return false;
}

}   // namespace

struct SoundMixer {
    std::mutex lock;                            // between the program and the thread of the device; held for microseconds
    std::map<std::string, Recorded, std::less<>> sounds;
    std::array<Voice, kMostVoices> voices;
    std::array<Recorded, 2> said;               // sounds without a name
    size_t said_last = 0;
    glm::mat4 view = glm::mat4(1);
    float loud = 1, louder = 1, held_back = 1;  // of everything: wanted, now; and how far the limiter holds back
    ma_device device = {};
    bool has_device = false;
    std::map<std::string, bool, std::less<>> missed;

    // How loud on the left and on the right.
    glm::vec2 heard(const Voice& v) const
    {
        if (v.place.own) return glm::vec2(v.loud * 0.8f);
        const glm::vec3 seen = glm::vec3(view * glm::vec4(v.place.at, 1));
        const float away = glm::length(seen), loudness = v.loud * std::pow(kFullWithin / std::max(away, kFullWithin), 0.8f);
        const float side = away > 1e-3f ? std::clamp(seen.x / away, -1.0f, 1.0f) * 0.85f : 0.0f, angle = (side + 1) * 0.25f * 3.14159265f;
        return loudness * glm::vec2(std::cos(angle), std::sin(angle));
    }

    // book-begin: mix
    void mix(float* out, uint32_t frames)
    {
        const std::scoped_lock hold(lock);
        std::fill_n(out, size_t{2} * frames, 0.0f);
        const float follow = 1 - std::exp(-1.0f / (kGlide * static_cast<float>(kSoundRate))), fade = std::exp(-1.0f / (0.3f * kFade * static_cast<float>(kSoundRate)));
        for (Voice& v : voices) {
            if (!v.on) continue;
            const glm::vec2 want = v.ends ? glm::vec2(0) : heard(v);
            if (std::exchange(v.fresh, false)) v.left = v.loops ? 0 : want.x, v.right = v.loops ? 0 : want.y, v.pitched = v.pitch;
            const std::vector<float>& s = v.sound->samples;
            const auto length = static_cast<double>(s.size());
            for (uint32_t i = 0; i < frames && v.on; ++i) {
                const auto low = static_cast<size_t>(v.at);
                const float part = static_cast<float>(v.at - static_cast<double>(low)), a = s[low], b = s[low + 1 < s.size() ? low + 1 : v.loops ? 0 : low], sample = a + (b - a) * part;
                if (v.ends) v.left *= fade, v.right *= fade;
                else v.left += (want.x - v.left) * follow, v.right += (want.y - v.right) * follow;
                v.pitched += (v.pitch - v.pitched) * follow;
                out[2 * i] += sample * v.left, out[2 * i + 1] += sample * v.right;
                v.at += static_cast<double>(v.sound->step * v.pitched);
                if (v.at >= length) {
                    if (v.loops) v.at = std::fmod(v.at, length);
                    else v.on = false;
                }
            }
            if (v.ends && v.left + v.right < 1e-4f) v.on = false;
        }
        // Many at once would be more than a loudspeaker can: the whole is held back at once and let go slowly.
        for (uint32_t i = 0; i < frames; ++i) {
            louder += (loud - louder) * follow;
            float& l = out[2 * i];
            float& r = out[2 * i + 1];
            l *= louder, r *= louder;
            const float most = std::max(std::abs(l), std::abs(r));
            held_back = std::min(held_back + 1.5f / static_cast<float>(kSoundRate), most * held_back > 0.95f ? 0.95f / most : 1.0f);
            l *= held_back, r *= held_back;
        }
    }
    // book-end: mix

    Voice* voice(Handle h) { return h && h.number < voices.size() && voices[h.number].turn == h.turn && voices[h.number].on ? &voices[h.number] : nullptr; }

    Handle begin(std::string_view name, SoundPlace place, float loudness, float pitch, bool loops)
    {
        const std::scoped_lock hold(lock);
        const auto sound = sounds.find(name);
        if (sound == sounds.end()) {
            if (missed.try_emplace(std::string(name), true).second) log_warn("there is no sound '{}'", name);
            return {};
        }
        return begin(sound->second, place, loudness, pitch, loops);
    }
    Handle say(std::vector<float>&& samples, float step, SoundPlace place, float loudness)
    {
        const std::scoped_lock hold(lock);
        Recorded& to = said[said_last = 1 - said_last];
        for (Voice& v : voices) if (v.sound == &to) v.on = false;
        to.samples.swap(samples), to.step = step;           // what was there is let go by whoever has called, not while the loudspeaker waits
        return begin(to, place, loudness, 1, false);
    }

private:
    Handle begin(const Recorded& sound, SoundPlace place, float loudness, float pitch, bool loops)
    {
        Voice next = {.on = true, .loops = loops, .sound = &sound, .place = place, .loud = loudness, .pitch = std::clamp(pitch, 0.1f, 4.0f)};
        // A free one, or that of the faintest sound that ends by itself, if it is fainter than this one.
        Voice* to = nullptr;
        float least = glm::length(heard(next));
        for (Voice& v : voices) {
            if (!v.on) {
                to = &v;
                break;
            }
            if (const float now = v.left + v.right; !v.loops && now < least) to = &v, least = now;
        }
        if (!to) return {};
        next.turn = to->turn + 1;
        *to = next;
        return {static_cast<uint32_t>(to - voices.data()), next.turn};
    }
};

bool sound_open(Sounds& sounds, const std::filesystem::path& folder, bool device)
{
    auto mixer = std::make_shared<SoundMixer>();
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(folder, ec)) {
        if (entry.path().extension() != ".wav") continue;
        std::vector<uint8_t> bytes;
        Recorded r;
        if (read_file(entry.path(), bytes) && read_wav(bytes, r)) mixer->sounds.emplace(path_text(entry.path().stem()), std::move(r));
        else log_warn("cannot read the sound '{}'", path_text(entry.path()));
    }
    if (mixer->sounds.empty()) {
        log_warn("no sounds in '{}'", path_text(folder));
        return false;
    }
    if (device) {
        ma_device_config config = ma_device_config_init(ma_device_type_playback);
        config.playback.format = ma_format_f32;
        config.playback.channels = 2;
        config.sampleRate = static_cast<ma_uint32>(kSoundRate);
        config.periodSizeInMilliseconds = 10;
        config.pUserData = mixer.get();
        config.dataCallback = [](ma_device* d, void* out, const void*, ma_uint32 frames) { static_cast<SoundMixer*>(d->pUserData)->mix(static_cast<float*>(out), frames); };
        mixer->has_device = ma_device_init(nullptr, &config, &mixer->device) == MA_SUCCESS;
        if (mixer->has_device && ma_device_start(&mixer->device) != MA_SUCCESS) {
            ma_device_uninit(&mixer->device);
            mixer->has_device = false;
        }
        if (mixer->has_device) log_info("sound: '{}' by {}", mixer->device.playback.name, ma_get_backend_name(mixer->device.pContext->backend));
        else log_warn("no loudspeakers can be opened: it stays silent");
    }
    sounds.mixer = std::move(mixer);
    return true;
}

void sound_close(Sounds& sounds)
{
    if (sounds.mixer && sounds.mixer->has_device) ma_device_uninit(&sounds.mixer->device);      // waits for its thread
    sounds.mixer.reset();
}

void sound_play(Sounds& s, std::string_view name, SoundPlace place, float loud, float pitch) { if (s.mixer) s.mixer->begin(name, place, loud, pitch, false); }
Handle sound_loop(Sounds& s, std::string_view name, SoundPlace place, float loud, float pitch) { return s.mixer ? s.mixer->begin(name, place, loud, pitch, true) : Handle{}; }

Handle sound_say(Sounds& s, std::vector<float> samples, int rate, SoundPlace place, float loud)
{
    return s.mixer && samples.size() > 1 && rate > 0 ? s.mixer->say(std::move(samples), static_cast<float>(rate) / static_cast<float>(kSoundRate), place, loud) : Handle{};
}

bool sound_change(Sounds& s, Handle loop, SoundPlace place, float loud, float pitch)
{
    if (!s.mixer) return false;
    const std::scoped_lock hold(s.mixer->lock);
    Voice* v = s.mixer->voice(loop);
    if (!v) return false;
    v->place = place, v->loud = loud, v->pitch = std::clamp(pitch, 0.1f, 4.0f);
    return true;
}

bool sound_stop(Sounds& s, Handle loop)
{
    if (!s.mixer) return false;
    const std::scoped_lock hold(s.mixer->lock);
    Voice* v = s.mixer->voice(loop);
    if (!v || v->ends) return false;
    v->ends = true;
    return true;
}

void sound_shift(Sounds& s, glm::vec3 by)
{
    if (!s.mixer) return;
    const std::scoped_lock hold(s.mixer->lock);
    for (Voice& v : s.mixer->voices) v.place.at += by;
}

void sound_ears(Sounds& s, const glm::mat4& view, float loud)
{
    if (!s.mixer) return;
    const std::scoped_lock hold(s.mixer->lock);
    s.mixer->view = view, s.mixer->loud = loud;
}

void sound_mix(Sounds& s, float* out, uint32_t frames)
{
    if (s.mixer) s.mixer->mix(out, frames);
    else std::fill_n(out, size_t{2} * frames, 0.0f);
}

uint32_t sound_voices(const Sounds& s)
{
    if (!s.mixer) return 0;
    const std::scoped_lock hold(s.mixer->lock);
    return static_cast<uint32_t>(std::ranges::count(s.mixer->voices, true, &Voice::on));
}
