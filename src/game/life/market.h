// What a ware costs and brings, here and at every other station near: what the page Trade shows (desk.h). Nothing in it is an estimate, but prices go on moving until he is there.
#pragma once

#include "game/life/purse.h"

enum class Deal : uint8_t { None, Buy, Sell };         // what he can do with a ware at a station: nothing, buy it from them, sell it to them
Deal deal_at(const Post& post, Ware ware);

struct Elsewhere {                      // a station that wants a ware, or makes it
    uint32_t post = 0;
    double metres = 0;                  // from where he is
    double price = 0;                   // credits for the next tonne, for him: what they pay, or what they ask
    double goes = 0;                    // tonnes that they still take, or have
};
std::vector<Elsewhere> who_wants(const Journey& journey, uint32_t here, Ware ware);          // whoever pays best comes first
std::vector<Elsewhere> who_makes(const Journey& journey, uint32_t here, Ware ware);          // whoever asks least comes first

// Credits for so many tonnes, each a little dearer or cheaper than the one before, exactly as buys() and sells() do it. Only as many count as they have, or take.
double they_ask(const Journey& journey, uint32_t post, Ware ware, double tonnes);
double they_pay(const Journey& journey, uint32_t post, Ware ware, double tonnes);

// As many tonnes as he could buy or sell there now, and what stops him then.
struct Most {
    int tonnes = 0;
    enum class Why : uint8_t { NotTraded, HoldFull, Money, SoldOut, NoneAboard, AllOfIt, StoresFull } why = Why::NotTraded;
};
Most most_that_goes(const Journey& journey, uint32_t post, Ware ware);
// What is offered to him first: everything he has for them; or as many as bring him the most somewhere else, which is less than goes into his hold where little room is left for it. 0: nothing goes.
int usual_tonnes(const Journey& journey, uint32_t post, Ware ware);
