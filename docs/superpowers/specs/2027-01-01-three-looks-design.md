# Displays in three looks

Philipp, 2027-01-01, about nine pictures (`docs/superpowers/research/ui-2027-01-01/drafts`): "All three are good. Build all of them and make it easily switchable. Later with escape key we will add a main menu with a detailed settings and configuration window."

**What it is for:** displays as good as those pictures, in flight, at stations and in the workshop, in the looks *Ice*, *Ember* and *Signal*, changed at once with a key. A fourth look later shall be a table and a few drawing functions, no second user interface.

Fixed rules stay above style: for humans, one purpose per screen, plain words, about six choices, one button, Esc back in the same corner (2026-12-30). Of 1440 lines, body text has at least 28, labels at least 22; contrast at least 4.5.

## How it is built

- **Facts stay as they are** (`HudFacts`): the scene says what is so, and knows nothing of looks. New in it: where holograms come from, the budgets of a ship (shown once fitting exists), what a station pays elsewhere.
- **`look.h`**: `enum class LookKind { Ice, Ember, Signal }`, a table `Look` for each: colours by meaning (ground, line, label, text, value, title, chosen, button, friend, danger, goal), letters by role (title, name, value, sentence, label, group, huge), and how a row, a button, a limit and a comparison are drawn.
  `look()` is the one in use. Nobody writes a colour into a screen.
- **`pen.*`**: the kit. What a screen is put together from: head, group, row, table columns, limit (bar, dial or ticks), comparison, button, key, hint, emblem, picture of a thing, ring of a shield, radar, dark patch in the open, backdrop.
- **Screens** (`hud_flight`, `hud_cockpit`, `hud_radio`, `hud_station`, `hud_workshop`): one arrangement for all looks where the drafts agree, and a place of its own where they do not (the seat: dials in Ember, arcs in Signal, holograms in the air in Ice). What lies under the pointer is asked of the same functions that draw (`desk_at`, `shop_at`, `card_at`), or a click misses.
- **Light** (`base/ui_light.*`): the UI goes into a layer of its own, which is laid over the picture with a glow; and the picture without the UI, out of focus, can be drawn behind a screen. Not asked for: the UI is drawn as ever, bit for bit.
- **Holograms** (`holo.*`): ships live, as lines where normal or depth change, from the meshes that are on the card; weapons, wares and stations as pictures made beforehand.
- **Letters**: Saira (Ice) and Archivo (Ember, Signal) in fixed cuts, wide ones for titles, fetched by CMake at a fixed version like Rajdhani before. All figures equally wide.
- **Switching**: key M goes to the next look, `--set style=0..2`; what he chose last is kept in `saves/settings.txt`, apart from the pilot, since it will be the file of the later settings window.

## Interfaces

```cpp
// base/ui_light.h
struct UiLight { float glow = 0; bool backdrop = false; };      // glow: how strongly what shines spills, 0 to 1; backdrop: ui_backdrop is going to be drawn in this frame
void ui_light_want(const UiLight& light);                       // in a frame, before ui_render; without it none of both
ImTextureID ui_backdrop();                                      // the picture as it is without the UI, out of focus; uv 0 to 1 over all of it

// scenes/space/holo.h
struct HoloPicture { ImTextureID id = {}; glm::vec2 from = {0, 0}, to = {1, 1}; explicit operator bool() const; };   // white; how much of the line, and a little of the faces, in alpha. Square
enum class HoloThing : uint8_t { Ship, Weapon, Ware, Place };
struct HoloSource {                                             // what the displays ask; the scene has one, tests and a frame without the card have another
    virtual ~HoloSource() = default;
    virtual HoloPicture ship(ShipKind kind, int which, const glm::mat3& turned) = 0;       // which: 0 his own, 1 the target; turned: the ship's own axes as the eye sees them (x right, y up, z towards it)
    virtual HoloPicture picture(HoloThing thing, std::string_view name) = 0;             // "lance", "plates", "Wren"; none: empty
};
```
`HudFacts::holo` is such a `HoloSource*`, or nullptr.

## Work

1. Kit and looks, letters, key and setting. 2. Light. 3. Holograms. Then at the same time, each in files of its own: 4. flight and seat, 5. station (cards, trade, jobs, all other pages, radio, talk), 6. workshop (weapons, other parts, triggers, ships, training). 7. Everything together: tests, a real window, limits.

Each screen is judged beside its draft, at 2560 x 1440 and at 1280 x 720, in all three looks, with long words and with nothing in a list.

## Price

The HUD took 0.06 ms before. Light 0.15 ms and holograms 0.1 ms at 2560 x 1440 are allowed; the limit of `space` stays at 4.2 ms.

## Not now

The main menu and the settings window (next after this; the file and the switch are made for them). The budgets show only once fitting exists.
