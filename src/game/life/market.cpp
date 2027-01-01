#include "game/life/market.h"

#include "game/journey.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr double kBit = 1e-9;

// A station as far as a price needs it, whose stores can be changed in thought.
struct Stores {
    Post post;
    double standing;
    Stores(const Journey& j, uint32_t which) : standing(j.contact.standing[j.traffic.life->posts[which].owner])
    {
        const Post& p = j.traffic.life->posts[which];
        post.has = p.has, post.most = p.most, post.makes = p.makes;
    }
};
// He takes tonne by tonne as long as `goes` says so; returns what all of them cost or bring.
double all_of(Stores s, Ware ware, double tonnes, bool buys)
{
    const auto w = static_cast<size_t>(ware);
    double credits = 0;
    for (double n = 1; n <= tonnes + kBit; ++n) {
        const double price = buys ? price_he_pays(s.post, ware, s.standing) : price_he_gets(s.post, ware, s.standing);
        if (price <= 0 || (buys ? s.post.has[w] < 1 : s.post.has[w] + 1 > s.post.most[w])) break;
        credits += price, s.post.has[w] += buys ? -1 : 1;
    }
    return credits;
}
std::vector<Elsewhere> others(const Journey& j, uint32_t here, Ware ware, Deal deal)
{
    const std::vector<Post>& posts = j.traffic.life->posts;
    const auto w = static_cast<size_t>(ware);
    std::vector<Elsewhere> out;
    for (uint32_t i = 0; i < posts.size(); ++i) {
        const Post& p = posts[i];
        if (i == here || p.keeps_away <= 0 || deal_at(p, ware) != deal) continue;      // the rocks and the lanes: nobody lands there
        const double standing = j.contact.standing[p.owner];
        out.push_back({i, glm::distance(p.at, posts[here].at), deal == Deal::Sell ? price_he_gets(p, ware, standing) : price_he_pays(p, ware, standing), std::floor((deal == Deal::Sell ? p.most[w] - p.has[w] : p.has[w]) + kBit)});
    }
    std::ranges::stable_sort(out, [&](const Elsewhere& a, const Elsewhere& b) { return deal == Deal::Sell ? a.price > b.price : a.price < b.price; });
    return out;
}

}   // namespace

Deal deal_at(const Post& p, Ware ware)
{
    const double makes = p.makes[static_cast<size_t>(ware)];
    return makes > 0 ? Deal::Buy : makes < 0 ? Deal::Sell : Deal::None;
}

// book-begin: market
std::vector<Elsewhere> who_wants(const Journey& j, uint32_t here, Ware ware) { return others(j, here, ware, Deal::Sell); }
std::vector<Elsewhere> who_makes(const Journey& j, uint32_t here, Ware ware) { return others(j, here, ware, Deal::Buy); }
double they_ask(const Journey& j, uint32_t post, Ware ware, double tonnes) { return all_of(Stores(j, post), ware, tonnes, true); }
double they_pay(const Journey& j, uint32_t post, Ware ware, double tonnes) { return all_of(Stores(j, post), ware, tonnes, false); }

Most most_that_goes(const Journey& j, uint32_t post, Ware ware)
{
    const Post& p = j.traffic.life->posts[post];
    const auto w = static_cast<size_t>(ware);
    const Deal deal = deal_at(p, ware);
    if (deal == Deal::None) return {};
    if (deal == Deal::Sell) {
        const int aboard = static_cast<int>(j.purse.hold[w] + kBit), takes = static_cast<int>(std::max(0.0, p.most[w] - p.has[w]) + kBit);
        if (aboard == 0) return {0, Most::Why::NoneAboard};
        return takes < aboard ? Most{takes, Most::Why::StoresFull} : Most{aboard, Most::Why::AllOfIt};
    }
    const int room = static_cast<int>(hold_room(j.purse) - hold_used(j.purse) + kBit), there = static_cast<int>(p.has[w] + kBit);
    Stores s(j, post);
    double left = j.purse.credits;
    for (int n = 0;; ++n) {
        if (n >= room) return {n, Most::Why::HoldFull};
        if (n >= there) return {n, Most::Why::SoldOut};
        const double price = price_he_pays(s.post, ware, s.standing);
        if (left < price) return {n, Most::Why::Money};
        left -= price, s.post.has[w] -= 1;
    }
}
int usual_tonnes(const Journey& j, uint32_t post, Ware ware)
{
    const Most most = most_that_goes(j, post, ware);
    if (most.tonnes == 0 || deal_at(j.traffic.life->posts[post], ware) == Deal::Sell) return most.tonnes;
    int best = most.tonnes;
    double wins = 0;
    for (const Elsewhere& e : who_wants(j, post, ware)) {
        const int n = std::min(most.tonnes, static_cast<int>(e.goes - j.purse.hold[static_cast<size_t>(ware)] + kBit));       // what he has already goes there as well
        if (n < 1) continue;
        if (const double gain = they_pay(j, e.post, ware, n) - they_ask(j, post, ware, n); gain > wins) wins = gain, best = n;
    }
    return best;
}
// book-end: market
