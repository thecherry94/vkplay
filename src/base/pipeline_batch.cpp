#include "base/pipeline_batch.h"

#include "base/compute.h"
#include "base/layouts.h"
#include "base/log.h"
#include "base/share_work.h"

#include <algorithm>
#include <chrono>
#include <exception>
#include <utility>

// book-begin: first-alone
// NVIDIA's driver (620.70.06) makes itself ready while it translates the first shader of a program. If several threads
// are the first together, one start in 10 to 50 ends with a shader that is not what we wrote: its rays ask for nothing at all, so
// nothing is ever in their way. And the driver keeps what it makes on disk. So the first is a tiny one, and alone; and always a
// new one, for one that the driver finds on disk wakes nothing. That leaves 6 KB there at each start.
static void make_first_pipeline(Gpu& gpu)
{
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline first = VK_NULL_HANDLE;
    if (!pipeline_layout_create(gpu, {}, VK_SHADER_STAGE_COMPUTE_BIT, sizeof(VkDeviceAddress), layout)) return;
    const auto always_new = static_cast<uint32_t>(std::chrono::system_clock::now().time_since_epoch() / std::chrono::microseconds(1)) | 1u;
    if (compute_pipeline_create(gpu, "first.spv", "cs_first", layout, first, always_new)) vkDestroyPipeline(gpu.device, first, nullptr);
    vkDestroyPipelineLayout(gpu.device, layout, nullptr);
}

PipelineBatch::PipelineBatch(Gpu& gpu) : gpu_(gpu)
{
    make_first_pipeline(gpu);
    gpu_.pipelines = this;
}
// book-end: first-alone

PipelineBatch::~PipelineBatch()
{
    finish();
}

// book-begin: batch
void PipelineBatch::add(std::function<bool()> make, bool variant)
{
    const std::lock_guard lock(mutex_);
    waiting_.insert(variant ? waiting_.begin() : waiting_.end(), {std::move(make), variant});
    ++unfinished_;
    if (threads_.size() < std::min<size_t>(unfinished_, work_threads())) threads_.emplace_back([this] { work(); });
    more_.notify_one();
}

void PipelineBatch::work()
{
    std::unique_lock lock(mutex_);
    while (true) {
        more_.wait(lock, [&] { return closed_ || !waiting_.empty(); });
        if (waiting_.empty()) return;
        const Job job = std::move(waiting_.front());
        waiting_.pop_front();
        lock.unlock();
        bool good = false;
        try {
            good = job.make();
        } catch (const std::exception& e) {     // an exception leaving a thread would end the program
            log_error("a pipeline cannot be made: {}", e.what());
        }
        lock.lock();
        good_ = good_ && (good || job.variant);
        if (--unfinished_ == 0) done_.notify_all();
    }
}

bool PipelineBatch::finish(const std::function<void(size_t left)>& meanwhile)
{
    {
        std::unique_lock lock(mutex_);
        while (!done_.wait_for(lock, std::chrono::milliseconds(100), [&] { return unfinished_ == 0; })) {
            const size_t left = unfinished_;
            lock.unlock();
            if (meanwhile) meanwhile(left);
            lock.lock();
        }
        closed_ = true;
        more_.notify_all();
    }
    threads_.clear();       // waits for them
    if (gpu_.pipelines == this) gpu_.pipelines = nullptr;
    return good_;
}
// book-end: batch
