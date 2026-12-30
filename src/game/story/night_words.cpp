#include "game/story/night_words.h"

#include <algorithm>
#include <functional>
#include <iterator>
#include <string>

namespace {

enum When : int { Always, GotOut, NotOut, OneGone, HitOnce, HitTwice, HitOften, Adrift };
constexpr const char *kShe = "Meridian", *kLead = "Harrier One", *kOsprey = "Osprey 14";
// Beat, its second from which on it may be said, who, what, and under which condition.
constexpr NightLine kLines[] = {
    {0, 2, kShe, "Harrier Two, good morning. Take my right side and stay there.", Always},
    {0, 10, kLead, "Slow night. Keep off her lamps and nobody shouts at you.", Always},
    {0, 18, kShe, "All stations, Meridian. Crossing the dawn line. Nothing on the boards.", Always},
    {0, 27, kLead, "Look down. That is why I never asked for a desk.", Always},
    {1, 0.5, kShe, "Two contacts ahead, no beacon. Harriers, see to them.", Always},
    {1, 6, kLead, "Weapons out, key F. The near one is yours.", Always},
    {1, 14, kLead, "Big gun is on your right button. It shoots where your nose is.", Always},
    {2, 0.5, kShe, "Something is breaking out of fast flight. Close. Very large.", Always},
    {2, 7, kShe, "Unknown ship, this is the Meridian. Name yourself.", Always},
    {2, 13, kOsprey, "No beacon. No windows. What is that?", Always},
    {3, 0.5, kShe, "Unknown ship, last call. Osprey, go between us.", Always},
    {3, 6, kOsprey, "Its bow is lighting up. All of it is li--", Always},
    {4, 1, kLead, "It cut her in half. It just cut her in half.", Always},
    {4, 6, kShe, "All guns on it. Fighters, keep those raiders off me.", Always},
    {4, 22, kLead, "They came with it. Watch your back, Two.", Always},
    {5, 0.5, kShe, "There is a shield before that beam. Harrier Two, break the two generators.", Always},
    {5, 9, kLead, "The bright ones on its prongs. Come in from the side.", Always},
    {5, 0, kLead, "One generator gone. The shield is flickering.", OneGone},
    {6, 0.5, kShe, "Its shield is down. Put everything into that beam.", Always},
    {6, 12, kLead, "Between the prongs, Two. In, shoot, out.", Always},
    {-1, 0, kShe, "Our shield is gone. Damage control to all decks.", HitOnce},
    {-1, 0, kShe, "We are hit. Decks four to nine are open.", HitTwice},
    {-1, 0, kShe, "Fires aft. She will not take many more of these.", HitOften},
    {7, 1, kLead, "It is dark. Its beam is dark. You did that.", GotOut},
    {7, 7, kShe, "Reactor is going. All hands to the boats. You bought them the time, Two.", GotOut},
    {7, 28, kShe, "Last boat is away. Thank you, Harrier Two.", GotOut},
    {7, 52, kLead, "She is going. Get clear.", GotOut},
    {7, 2, kLead, "Meridian? Meridian, answer.", NotOut},
    {7, 10, kLead, "No boats. Nobody got to the boats.", NotOut},
    {7, 30, kLead, "Nine hundred people.", NotOut},
    {8, 1, kLead, "Go home, Two. Straight for Kestrel, and do not look back.", Always},
    {8, 11, kLead, "Three behind us, and they are fast.", Always},
    {8, 0, kLead, "Two, your engines are out. Two? I cannot turn ba--", Adrift},
};
constexpr const char* kWarnings[] = {"It is charging. Get off its line.", "Another one coming. Clear its bow.", "It is glowing again. Everybody move."};

uint32_t voice_of(const char* who) { return static_cast<uint32_t>(std::hash<std::string>{}(who)) | 1u; }

}   // namespace

size_t night_lines() { return std::size(kLines); }
const NightLine& night_line(size_t which) { return kLines[which]; }

std::optional<Said> night_says(NightRadio& r, const Night& n, const World& world, double seconds)
{
    r.busy = std::max(0.0, r.busy - seconds);
    const auto says = [&](const char* who, const char* words) {
        const std::string text = words;
        r.busy = chatter_lasts(text) + 0.6;
        return Said{.who = who, .words = text, .voice = voice_of(who), .cut = text.ends_with("--"), .civil = true};
    };
    if (!n.on || n.beat == Night::Beat::Black) return {};
    const bool charges = n.beam.state == GreatBeam::State::Warns;
    if (charges && r.warned <= n.beam.burnt && n.beat >= Night::Beat::Giants && world_find(world, n.meridian)) {
        r.warned = n.beam.burnt + 1;
        return says(n.beam.burnt % 2 ? kLead : kShe, kWarnings[static_cast<size_t>(n.beam.burnt) % std::size(kWarnings)]);
    }
    if (r.busy > 0) return {};
    const Ship* she = world_find(world, n.meridian);
    const bool lives = she && she->hull > 0 && she->dying <= 0;
    // What has come too late because of others is left out, unless it says what is to be done.
    for (size_t i = 0; i < std::size(kLines); ++i) {
        const NightLine& l = kLines[i];
        if (r.said.contains(static_cast<int>(i)) || (l.beat >= 0 && l.beat != static_cast<int>(n.beat))) continue;
        if (l.who == kShe && !lives) continue;
        if (l.who == kOsprey && !world_find(world, n.osprey)) continue;
        const int gone = (n.wound & 1) + (n.wound >> 1 & 1);
        const bool now = l.when == Always ? true : l.when == GotOut ? n.saved : l.when == NotOut ? !n.saved : l.when == OneGone ? gone == 1 : l.when == Adrift ? n.adrift > 0 : n.beat < Night::Beat::Giants || n.beat > Night::Beat::Mouth || charges ? false : l.when == HitOnce ? she->shield <= 0 : l.when == HitTwice ? she->hull < 0.8f : she->hull < 0.55f;
        if (!now || n.since < l.at) continue;
        if (l.beat >= 0 && l.at > 2 && n.since > l.at + 14) { r.said.insert(static_cast<int>(i)); continue; }
        r.said.insert(static_cast<int>(i));
        return says(l.who, l.words);
    }
    return {};
}
