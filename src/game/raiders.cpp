#include "game/raiders.h"

#include "game/journey.h"

#include <algorithm>

int danger_of_way(const Journey& j)
{
    const auto of = [&](size_t place) { return place < j.fixed ? j.system.places[place].danger : 0; };
    const int here = of(j.here && *j.here < j.fixed ? *j.here : j.last_station);
    return j.drive.goal && *j.drive.goal < j.fixed ? std::max(here, of(*j.drive.goal)) : here;
}

Rank rank_by(int danger, double share)
{
    constexpr double kUpTo[3][2] = {{0.75, 0.97}, {0.30, 0.80}, {0.10, 0.55}};
    const auto& up_to = kUpTo[std::clamp(danger, 0, 2)];
    return share < up_to[0] ? Rank::Novices : share < up_to[1] ? Rank::Veterans : Rank::Aces;
}

// book-begin: gang
std::vector<ShipKind> gang_of(Rank rank, int lights, uint8_t& met, uint64_t& chance)
{
    // A Bulwark is nothing for beginners, on neither side.
    std::vector<ShipKind> kinds = {ShipKind::Lancer, ShipKind::Gnat};
    if (rank != Rank::Novices) kinds.push_back(ShipKind::Bulwark);
    const auto many = [&](ShipKind kind, int of) { return std::vector<ShipKind>(static_cast<size_t>(std::max(of, 1)), kind); };

    std::vector<ShipKind> unknown;
    for (const ShipKind k : kinds) if (!(met & met_bit(k))) unknown.push_back(k);
    if (!unknown.empty() && chance_share(chance) < 0.5) {
        const ShipKind who = unknown[chance_next(chance) % unknown.size()];
        met |= met_bit(who);
        return many(who, who == ShipKind::Gnat ? 2 * lights : who == ShipKind::Lancer ? lights - 1 : 1);
    }
    std::erase_if(kinds, [&](ShipKind k) { return !(met & met_bit(k)); });
    std::vector<ShipKind> gang = many(ShipKind::Light, lights);
    if (kinds.empty() || chance_share(chance) < 0.35) return gang;
    // Two kinds at most: that is what one can tell apart in a fight.
    const ShipKind who = kinds[chance_next(chance) % kinds.size()];
    const auto instead = [&](int lights_less, int of) {
        gang.resize(static_cast<size_t>(std::max(lights - lights_less, 1)));
        gang.insert(gang.end(), static_cast<size_t>(of), who);
    };
    if (who == ShipKind::Gnat) instead(1, 4);
    else if (who == ShipKind::Bulwark) instead(2, 1);
    else instead(rank == Rank::Aces ? 2 : 1, rank == Rank::Aces ? 2 : 1);
    return gang;
}
// book-end: gang
