// A pilot between two evenings: a small text file with what he owns, what he has promised, what everybody thinks of him, and what lies in the stores of the stations. Ships that were under way are not
// in it: there are others when he comes back.
//
//     pilot 1
//     credits 4120.5
//     at 0 Kestrel                    the place; and the station in whose berth he lies, if he does
//     store Dipper ore 1243
//     job haul Kestrel Linnet parts 10 1306 840 0 0 | who | what | why      ... tonnes, pay, seconds left, how many, how many done
#pragma once

#include "game/life/purse.h"
#include "game/life/standing.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

struct Journey;

struct Saved {
    double credits = 0;
    int holds = 0, racks = 0, coils = 0, tanks = 0, jets = 0;
    Arms arms;                          // of the fighter that he flies: guns, mounts and buttons, whose sizes come from its kind;
    size_t fighter = 0;                 // which is that one of kOwn,
    std::array<Parked, kOwnShips> parked;       // and the others that are his
    bool sparrow = true;                // one of them is the Sparrow. Until 2027 everybody had one and nobody wrote it down: so a file says it only of whoever has none
    double paid_back = 0;               // credits for weapons from before guns had sizes; not written: once he is written down anew, he has them
    bool his = false, flies = false;    // the corvette: it is his, he is in it;
    double owes = 0, fuel_other = kCorvetteTank;      // what he still has to pay for it, and what is in the tank of the ship that he is not in
    Powers power = {kPowerEven, kPowerEven, kPowerEven};        // of his ship
    double fuel = 1e9;                  // tonnes; more than fits: his tank is full, as it is for whoever comes from a time before there was any
    int met = 0;                        // Purse::met
    int night = 0;                      // Purse::night
    double corvette = 0;                // seconds until there is a price on another corvette
    Goods hold = {};
    Standing standing;
    size_t place = 0;
    std::string berth;                  // empty: he was out there
    struct Store { std::string post; Ware ware; double tonnes; };
    std::vector<Store> stores;
    struct Promise { Job job; std::string from, to; double left; };       // job.from, job.to and job.until are found out when the stations are there
    std::vector<Promise> jobs;
};

// As he is now. Whoever is lost has a new ship already, with nothing in it.
Saved save_of(const Journey& journey);
std::string save_text(const Saved& saved);
// Says what is wrong with it; empty: nothing. Nothing in it is believed.
std::string save_read(std::string_view text, Saved& out);
// He goes on. What has to do with stations waits until these are there (Journey::waits).
void save_continues(const Saved& saved, Journey& journey);
void save_stations(const Saved& saved, Journey& journey);

// Written beside it first and then put into its place, so that there is a whole one at any moment; the one before it stays as <name>.before. Says what went wrong.
std::string save_write(const std::filesystem::path& file, const Saved& saved);
// The file, or else the one before it. A damaged one is put aside as <name>.damaged. False: there is none, and he begins anew. `says`: what is worth a line in the log.
bool save_load(const std::filesystem::path& file, Saved& out, std::string& says);
