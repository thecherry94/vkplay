// Room in a table or buffer of the card that was taken when the scene was loaded, for things that arrive while it runs: numbers, handed out in ranges. No GPU involved.
#pragma once

#include <cstdint>
#include <deque>
#include <map>
#include <optional>

// book-begin: room
// What is given back rests until no frame can be reading it any more, as places do (comings_plan.h). Not for two threads at once.
class Room {
public:
    Room() = default;
    Room(uint32_t first, uint32_t count);               // the numbers from `first` on
    std::optional<uint32_t> take(uint32_t count, uint64_t frame);       // the first of so many in a row: the lowest there are. Nothing: no gap is that large
    bool give_back(uint32_t first, uint64_t frame);     // all that began there. False: nothing did
    bool put_back(uint32_t first);                      // the same for what nobody has used yet: it is free at once
    bool rests() const { return !resting_.empty(); }    // whether something that was given back is not free yet, as far as the last `take` knows
    uint32_t left() const;                              // in all, without what rests
    uint32_t largest() const;                           // so many in a row

private:
    void set_free(uint32_t first, uint32_t count);
    std::map<uint32_t, uint32_t> free_, taken_;         // first -> how many; free neighbours are always one
    struct Left {
        uint32_t first, count;
        uint64_t frame;
    };
    std::deque<Left> resting_;
};
// book-end: room
