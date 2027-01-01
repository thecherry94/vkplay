# Something to do

{{figure: figures/10-market.png}}

## Why

One could land. Then one could leave again. A station that has stores, needs and neighbours, and in which a pilot can do nothing, is the most disappointing place in the whole system.

## The idea

**The economy was there already.** For four chapters freighters have carried plates and ice between nine stations, and every tonne of it is counted. So a market is not a new system. It is a door in an old one: what the player buys is missing in that store, and what he sells lies there afterwards and is used up by whoever works there.

**A price says how full a store is.** Nothing else. Whoever makes a ware sells it for between 55 and 100 percent of its worth, the cheaper the more of it he has. Whoever needs one pays between 110 and 170 percent, the more the less he has. Between these two lies the living of a trader.

{{code: src/game/life/purse.cpp#prices}}

**A job is a need with a name.** "8 t of food to Rook: they are running short there" is not a text with numbers put in. The station looks which of its wares is shortest somewhere else, and asks somebody to carry it. When it has been delivered nobody asks for it any more, since it is no longer true.

{{code: src/game/life/purse.cpp#jobs}}

**And people know things.** Three guests sit in the cantina. The one who hauls for the guild says which trip pays best tonight, and has looked it up. The one who loads and unloads names a ship that should be looked into, and that ship really hides something: fly out, find it, [scan it](20-they-know-who-you-are.md). The third one has a job without papers.

{{code: src/game/life/desk.cpp#guests}}

## The details

**Tonne by tonne.** Each tonne bought makes the next one dearer, so ten of them cost more than ten times the first. That is why nobody can empty a store at the price on the board, and why there is no second rule against it.

**What it is worth elsewhere.** A price alone decides nothing: 238 credits for a tonne of parts is much or little depending on what somebody else pays for it. Without an answer a player has to keep a notebook. The game knows all stations, so the page of the market says it: who wants this ware, how far away he is, what he pays, and what so many tonnes would bring at the best of them. All sums are made by buying and selling in thought, tonne by tonne, with the same prices as in earnest. Whoever has nothing that a station needs reads the other way round where it is made, and what a full hold of it would bring here.

{{code: src/game/life/desk.cpp#deal}}

**How much.** The button buys as many tonnes as bring the most, and says how many that are. Usually that is a full hold. But a habitat with room for 22 more tonnes of parts pays for 22, and the first version of the page offered 37 and wrote a loss of 2,232 credits below it, in red. Fewer or more are one key away. What stops him stands beside it in words, since a full hold, an empty purse and an empty store call for three different things.

{{code: src/game/life/market.cpp#market}}

**What is not his.** A load that he carries for others takes room in his hold, but is not on his page of the market. Nor can he take a job twice, or one that his hold has no room for.

**A patrol that looks into his hold** does to him what he can do to everybody else. With something in it that no paper names he has to stay 750 metres away from the Watch. Closer than that he is asked to hold his course, and after five seconds they know.

**What money is for.** The yard builds in a larger hold, more missiles and better coils for the shield, each twice. Prices are such that the first of them costs three or four good trips.

**The screen has no picture in it.** `desk.*` knows pages, rows and what each button does, and [the display](23-cockpit-glass.md) draws whatever rows there are. So a test can go shopping, and a new page is a list of rows.

**Tomorrow it is still his.** Money that is gone when the window closes is no money. So a pilot is written down: whenever he has bought, landed, left or promised something, once a minute, and at the end. It is a text of a thousand bytes that one can read. Ships under way are not in it, since there are others when he comes back, but what lies in the stores is, or a shortage that he has caused would be healed by going to bed.

{{code: src/game/save.cpp#save}}

Such a file is written beside the old one first and then put into its place, and the old one stays. A computer that stops in the middle of it leaves one of the two whole. What is read is not believed: every number has limits, the end has to be there, and no more may lie in a hold than fits into it. A damaged file is put aside and never written over.

## In our code

`src/game/life/purse.*` (money, hold, prices, jobs), `market.*` (what a ware brings elsewhere, and how much of it goes), `desk.*` (the screen), `about.*` (the descriptions), `src/scenes/space/hud_station.cpp` (how all of it is drawn).

## Checking it

`game_save` writes a pilot and reads him again, cuts the file off at every seventh byte, and changes three bytes of it by chance 20,000 times: about 4,000 of those can still be read, and all of these are within their limits. Two runs of the whole game, one after the other, are asked whether the second one begins in the berth where the first one stopped.

`game_trade` buys plates at the smelter until his hold or his purse says no, counts what is missing there, and sells them at the port with a gain. It compares what the page promises with what is paid: five tonnes of parts are bought and sold at the station that the page calls the best one, and both sums are those that stood there. It opens the page for each ware at each station, with an empty hold and with a full one. It takes a delivery, finds that it cannot be sold, and is paid where it belongs. It counts raiders for a bounty, but not the one that somebody else has shot. It listens in the cantina and looks whether that ship really hides something, takes the job without papers, and lets a warship come close. At the three moments of a simulated hour that we looked at there were 24 trips worth flying, the best of them for 40 to 70 credits a tonne.

## What went wrong

**Trade that could not pay.** In the first version one rule made all prices: scarce is dear. But our economy is a hungry one. What the smelter makes is on its way within minutes, so its store is nearly always empty, and plates were as dear there as where they were needed. Of all trips between nine stations seven paid, the best 60 credits a tonne and most of them nothing worth the way. A program found that out, not a player: it asked for the best trip at three moments, which took a second. Since then makers and users have a price of their own each.

## Further reading

- David Braben and Ian Bell, *Elite* (1984): a market of seventeen rows, from which all of this comes.
