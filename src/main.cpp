#include "app.h"
#include "options.h"

#include <cstdio>

int main(int argc, char** argv)
{
    const ParseResult parsed = parse_options(std::span<const char* const>(argv + 1, static_cast<size_t>(argc - 1)));
    if (!parsed.error.empty()) {
        std::fprintf(stderr, "error: %s\n\n%s", parsed.error.c_str(), usage_text());
        return 2;
    }
    if (parsed.options.help) {
        std::fputs(usage_text(), stdout);
        return 0;
    }
    return app_run(parsed.options);
}
