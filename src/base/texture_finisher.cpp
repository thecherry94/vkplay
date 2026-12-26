#include "base/texture_finisher.h"

#include "base/log.h"
#include "base/platform.h"
#include "base/share_work.h"
#include "base/texture_bake.h"
#include "base/texture_cache.h"

#include <algorithm>
#include <exception>
#include <utility>

void TextureFinisher::start(std::vector<Texture> textures, std::filesystem::path cache, std::function<void(const Texture&)> done)
{
    textures_ = std::move(textures);
    cache_ = std::move(cache);
    done_ = std::move(done);
    const size_t count = std::min<size_t>(work_threads() / 2, textures_.size());
    for (size_t i = 0; i < count; ++i) threads_.emplace_back([this] { work(); });
}

TextureFinisher::~TextureFinisher()
{
    stop_ = true;
    threads_.clear();
    if (finished_ < textures_.size()) log_info("{} of {} textures are compressed now, the others the next time", finished_.load(), textures_.size());
}

// book-begin: finisher
void TextureFinisher::work()
{
    thread_steps_back();
    for (size_t i = next_++; i < textures_.size() && !stop_; i = next_++) {
        Texture& texture = textures_[i];
        try {
            const TextureImage image = texture_compress(texture.plain, texture.format, 1, &stop_);
            if (stop_) return;
            texture_cache_store(cache_, texture.key, image);
            if (done_) done_(texture);
        } catch (const std::exception& e) {     // an exception leaving a thread would end the program
            log_warn("a texture cannot be compressed: {}", e.what());
        }
        texture.plain = {};                     // room for others
        if (++finished_ == textures_.size()) log_info("all {} new textures are compressed; from now on the scene opens faster", textures_.size());
    }
}
// book-end: finisher
