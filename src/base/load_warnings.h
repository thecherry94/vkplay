// Warnings about a file, collected so that a file with ten thousand odd
// parts gives one line per kind and not ten thousand.
#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// Text from a file as it may appear in a message: cut to a sensible length,
// without line breaks and other control characters.
std::string printable(const char* text);

class LoadWarnings {
public:
    // `what` is wrong with one more thing, called `subject` ("" if it has
    // no name).
    void add(std::string_view what, const char* subject);

    // Logs one line per kind, in the order they first came up: the count and
    // the first three different names. Then forgets them.
    void log(std::string_view file);

private:
    struct Kind {
        std::string what;
        size_t count = 0;
        std::vector<std::string> names;
    };
    std::vector<Kind> kinds;
};
