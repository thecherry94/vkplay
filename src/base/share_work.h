// Work that falls into independent pieces, spread over the processor's cores.
#pragma once

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <exception>
#include <mutex>
#include <thread>
#include <vector>

// A sensible number of threads for work that keeps them all busy.
inline uint32_t work_threads()
{
    return std::clamp(std::thread::hardware_concurrency(), 2u, 16u);
}

// Splits `count` pieces of work among `threads` threads (this one included)
// and returns when all are done. What `work` throws first is thrown again
// here: an exception that left a thread would end the program.
template <typename Work>
void share_work(uint32_t count, uint32_t threads, const Work& work)
{
    std::atomic<uint32_t> next = 0;
    std::atomic_flag failed;
    std::exception_ptr error;
    const auto take = [&] {
        try {
            for (uint32_t i = next++; i < count; i = next++) work(i);
        } catch (...) {
            if (!failed.test_and_set()) error = std::current_exception();
            next = count;                // the others stop after their piece
        }
    };
    {
        std::vector<std::jthread> others;
        for (uint32_t i = 1; i < std::min(threads, count); ++i) others.emplace_back(take);
        take();
    }
    if (error) std::rethrow_exception(error);
}

// book-begin: memory-for-work
// Memory that threads share for work that needs much of it for a short while: whoever finds too little left waits until another one is done. What needs more than all of it
// gets its turn when nobody else has any. Nobody may ask for more while holding some, or two could wait for each other.
class MemoryForWork {
public:
    explicit MemoryForWork(uint64_t bytes) : most(bytes) {}
    class Share {
    public:
        Share(MemoryForWork& whole, uint64_t bytes) : from(whole), size(bytes)
        {
            std::unique_lock lock(from.mutex);
            from.freed.wait(lock, [&] { return from.taken == 0 || from.taken + size <= from.most; });
            from.taken += size;
        }
        ~Share()
        {
            { const std::lock_guard lock(from.mutex); from.taken -= size; }
            from.freed.notify_all();
        }
        Share(const Share&) = delete;
        Share& operator=(const Share&) = delete;
    private:
        MemoryForWork& from;
        uint64_t size;
    };
private:
    const uint64_t most;
    uint64_t taken = 0;
    std::mutex mutex;
    std::condition_variable freed;
};
// book-end: memory-for-work
