// Words for what a pilot is offered: why somebody needs it, and what it means for him. Nothing in them is made up that the simulation knows better.
#pragma once

#include "game/life/purse.h"

struct About {
    std::string kind, title, by, text;  // kind: "DELIVERY"; by: who offers it; text: some sentences
    std::vector<std::pair<std::string, std::string>> facts;       // at most six: what, and how much
    char icon = 'h';                    // Pen::icon
};
About job_about(const Journey& journey, const Job& job, bool his);
About ware_about(const Journey& journey, uint32_t post, Ware ware);
const char* post_is(Post::Kind kind);   // "fuel depot"
std::string minutes(double seconds);    // "16 min", "2 h 5 min"
std::string thousands(double number);   // "6,500"
