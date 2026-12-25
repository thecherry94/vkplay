// Ties the two halves together: the foundation (src/base) runs whichever
// scene (src/scenes) was asked for.
#include "base/app.h"
#include "base/options.h"
#include "scenes/scenes.h"

#include <cstdio>

static void print_settings(std::FILE* out)
{
    for (const SceneEntry& entry : scene_list()) {
        if (entry.settings) std::fprintf(out, "\nSettings of the scene '%s', for --set <name>=<value>:\n%s", entry.name, entry.settings().c_str());
    }
}

static void print_scenes(std::FILE* out)
{
    std::fputs("\nScenes:\n", out);
    for (const SceneEntry& entry : scene_list()) {
        std::fprintf(out, "  %-12s %s\n", entry.name, entry.description);
    }
}

int main(int argc, char** argv)
{
    const ParseResult parsed = parse_options(std::span<const char* const>(argv + 1, static_cast<size_t>(argc - 1)));
    if (!parsed.error.empty()) {
        std::fprintf(stderr, "error: %s\n\n%s", parsed.error.c_str(), usage_text());
        return 2;
    }
    Options options = parsed.options;
    if (options.help) {
        std::fputs(usage_text(), stdout);
        print_scenes(stdout);
        print_settings(stdout);
        return 0;
    }

    if (options.scene.empty() && !options.model.empty()) options.scene = "model";
    if (!options.model.empty() && options.scene != "model") {
        std::fprintf(stderr, "error: --model only works with --scene model\n");
        return 2;
    }
    const SceneEntry* entry = options.scene.empty() ? &scene_list().front() : scene_find(options.scene);
    if (!entry) {
        std::fprintf(stderr, "error: unknown scene '%s'\n", options.scene.c_str());
        print_scenes(stderr);
        return 2;
    }

    options.scene = entry->name;   // the default scene by its real name

    const std::unique_ptr<Scene> scene = entry->make();
    return app_run(options, *scene);
}
