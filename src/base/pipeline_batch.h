// Pipelines made side by side. The first time a driver sees a shader it translates it for its
// card, on the processor: 0.01 to 2.6 s each, and nothing in Vulkan says that they have to wait
// for each other. The second time it has them on disk, and all of ours take 50 ms.
#pragma once

#include "base/gpu.h"

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

// The first of all it makes by itself, alone: see first-alone in pipeline_batch.cpp.
// While one of these exists, compute_pipeline_create and graphics_pipeline_create only note down
// what is wanted and say yes. Others do it, while the caller goes on. So until `finish`:
//   - the VkPipeline handed to them must stay where it is, and is not there yet;
//   - its layout must not go away. The destructor waits, so whoever destroys layouts
//     destroys the batch first.
class PipelineBatch {
public:
    explicit PipelineBatch(Gpu& gpu);
    ~PipelineBatch();
    PipelineBatch(const PipelineBatch&) = delete;
    PipelineBatch& operator=(const PipelineBatch&) = delete;

    // `variant`: of a shader that is there in a plain form as well. These are the largest, so they go before all others
    // that still wait; and if one cannot be made, whoever draws takes the plain one.
    void add(std::function<bool()> make, bool variant);
    // Waits for all. From then on pipelines are made at once again. False: at least one that is no
    // variant could not be made, and the log says which. `meanwhile` hears ten times a second how many are left.
    bool finish(const std::function<void(size_t left)>& meanwhile = {});

private:
    void work();

    Gpu& gpu_;
    std::mutex mutex_;
    std::condition_variable more_, done_;
    struct Job {
        std::function<bool()> make;
        bool variant;
    };
    std::deque<Job> waiting_;
    size_t unfinished_ = 0;
    bool good_ = true, closed_ = false;
    std::vector<std::jthread> threads_;         // last, so that they end before what they use
};
