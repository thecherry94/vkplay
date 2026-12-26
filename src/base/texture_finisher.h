// Compresses textures while the scene they belong to is already being looked at. At the first
// start with a model, nobody waits for that: the textures are shown as they are, which looks at least as
// good and takes four times the memory, and the next start finds them compressed in the cache.
#pragma once

#include "base/texture_image.h"

#include <atomic>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>
#include <vector>

class TextureFinisher {
public:
    struct Texture {
        TextureImage plain;
        TextureFormat format = TextureFormat::Bc7;
        std::string key;                // its name in the cache
        uint32_t number = 0;            // in the model
    };

    // Half of the processor's threads, and only what others leave of them. Call it once.
    // `done` hears from any thread when one is in the cache: whoever streams textures exchanges it at once (texture_stream.h).
    void start(std::vector<Texture> textures, std::filesystem::path cache, std::function<void(const Texture&)> done = {});
    // Until all are done; for tests.
    void wait() { threads_.clear(); }
    // Whoever closes the program does not wait either. What is not finished is left for the next time.
    ~TextureFinisher();

    size_t finished() const { return finished_; }

private:
    void work();

    std::vector<Texture> textures_;
    std::filesystem::path cache_;
    std::function<void(const Texture&)> done_;
    std::atomic<size_t> next_ = 0, finished_ = 0;
    std::atomic<bool> stop_ = false;
    std::vector<std::jthread> threads_;         // last, so that they end before what they use
};
