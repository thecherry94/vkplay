#include "base/pipeline_batch.h"

#include "base/log.h"
#include "base/share_work.h"

#include <algorithm>
#include <chrono>
#include <exception>
#include <utility>

PipelineBatch::PipelineBatch(Gpu& gpu) : gpu_(gpu)
{
    gpu_.pipelines = this;
}

PipelineBatch::~PipelineBatch()
{
    finish();
}

// book-begin: batch
void PipelineBatch::add(std::function<bool()> make, bool large)
{
    const std::lock_guard lock(mutex_);
    if (large) waiting_.push_front(std::move(make));
    else waiting_.push_back(std::move(make));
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
        const std::function<bool()> make = std::move(waiting_.front());
        waiting_.pop_front();
        lock.unlock();
        bool good = false;
        try {
            good = make();
        } catch (const std::exception& e) {     // an exception leaving a thread would end the program
            log_error("a pipeline cannot be made: {}", e.what());
        }
        lock.lock();
        good_ = good_ && good;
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
