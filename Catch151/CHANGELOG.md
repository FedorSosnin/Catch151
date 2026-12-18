# Changelog

All notable changes to the firmware. Versions match the number shown at the
**About** page (the last page of **Settings** in the hold menu) and `web/knomi/manifest.json`.

Updating from the [web installer](https://fedorsosnin.github.io/Catch151/)
**without** ticking "Erase device" keeps your Pokémon.

## [2.4.10] - 2026-12-17

- **Playing together is restful** (every device). While the yard behind the balloons is open, your Pokémon rests as if it were asleep: its energy goes up 6 a minute, food, joy and hygiene drop as slowly as in sleep and never below sleep's floors, and it makes no mess and no care mistakes. It stays awake, and the screen doesn't dim or slow down the way it does for sleep. Close the yard and the minutes go on as usual.
- **The yard's board says so** (every device). The green board under PLAYING TOGETHER now reads "PIKACHU FEELS ENERGIZED!" (with your Pokémon's name, or FEELING ENERGIZED! when a long one wouldn't fit), taking turns with ATK DEF SPD +2. It used to show the Party Boost's ENERGY DRAIN −25% there, which isn't what happens while yours rests in the yard; the boost still saves that energy everywhere else.

## [2.4.9] - 2026-12-15

- **An evolution waited for starts at its evolve level** (every device). Since the Lv 100 Club keeps every form at its level, a Pokémon raised all the way to 100 and only then evolved became a Lv 100 evolution for nothing, and that one could evolve again at once: a whole line at 100. Now the new form starts at the level it could first have evolved at (its evolve level, and a level later for each care mistake, as the Evolve button has it): a Gastly raised to 100 and then evolved becomes a Haunter at 25. The form it was still waits in your Pokédex at the level it got to, and a Pokémon that evolves as soon as it can goes on from the same level as before. Forms that already evolved are left as they are.

## [2.4.8] - 2026-12-15

- **A wild Pokémon runs off from a fight nobody can win** (every device). Some wild battles could never end: a Gastly that only knows Lick and Night Shade against a Kangaskhan, say. Ghost moves do nothing to a Normal Pokémon and Normal moves do nothing to a Ghost, and once RUN had failed it stayed shut for the rest of the fight. Now, once a round has shown "No effect!" both ways, the wild one says "ran away!" and runs off the screen. It counts as a draw: nothing won, nothing lost.
- **Hearts in the yard** (every device). When a ball game in the yard behind the balloons ends, everyone stops and turns to you, and one after the other each hops while two hearts pop up over its head, as if to say thanks.
- **PikaSurf: ride out to the edges** (every device). Your Pokémon can surf about a sprite's width further to the left and right, right out to the edge of the screen. A rock in an outer lane now has another beside it out at the edge, so the edge is open when its lane is and no place to hide when it isn't.
- **The Repel brings rare Pokémon out** (every device). While a Repel runs, a rare Pokémon is now twice as likely as each of the others, in Wild Encounters and in a zone's Search alike. Before, it mostly raised their levels: for a level 37 Gengar, rare ones were about 1 in 10 Wild Encounters with or without one, and now they're about 4 in 10. Weaker Pokémon still stay away, and its page says what it does now.
- **Numbers fit their badges** (every device). How many Repels, balls or candies you hold sat in a small red circle, and 10 or more spilled out of it. Two digits now get a rounded badge wide enough to hold them.

## [2.4.7] - 2026-12-14

- **Dungeon Crawler never sends a Pokémon you can't beat** (every device). The floors picked their wild Pokémon without checking that yours could hurt them, and some it couldn't touch at all: a Porygon that only knows Tackle and a Gastly, which a Normal move does nothing to. Gastly's own moves do nothing to a Normal Pokémon either, so it stood beside yours for good and the run was stuck. Now a floor only has Pokémon at least one of your moves can hurt. That also spares a low-level Pikachu a Diglett it could only lose to. A quick swipe up still leaves a run, as in every game.

## [2.4.6] - 2026-12-14

- **Dungeon Crawler: hold to walk** (every device). Tapping a side for every step was easy to miss on the Knomi's small screen when moving quickly. A tap still takes one step, and now holding a side keeps walking that way; slide your finger round your Pokémon to turn without letting go. On a new floor it waits a moment before walking on. A tap on your Pokémon still opens the bag, and a swipe up still leaves.
- **Dungeon Crawler: smaller finds on the floor** (every device). The berries, Candy and Repel lying on the floor were drawn bigger than a tile, and bigger than your Pokémon. They have smaller pictures of their own now, with the same size pixels as your Pokémon. The bag and the panel that says what you picked up are as before.
- **Shiny Pokémon fit the Pokédex again** (every device). A shiny you've caught moves in its square, and since 2.4.0's sharper look the smaller ones, such as Psyduck, Golduck, Cloyster and Kingler, were drawn twice as big as everything else, over the squares around them. Now every shiny is the same size as the rest, sparkles and all, in the Pokédex and in each zone's.

## [2.4.5] - 2026-12-12

- **A small fix behind the scenes.** Nothing changes in the game on the Knomi, the Mac, Windows or the web.

## [2.4.4] - 2026-12-11

- **A battle your Pokémon faints in ends at home** (every device). After a Search in a zone or a Wild Encounter on Knomi Island, a lost battle took you back to the zone's Pokédex or the island, where there was nothing more to do: a Pokémon that faints has to sleep or eat a candy before it can fight again. Now it takes you straight home. Running away and winning still take you back to where you were.
- **Big Pokémon no longer sink when they hop** (every device). A tall friend at home, such as Poliwrath, stood lower all through its hops, then rose again when it stopped. Big ones stand where they stand whatever they're doing now, at home, in the yard and in battles.
- **Knomi Tower's challenge medals are little medals** (every device). Once the Legend is beaten, its three challenges were three large plain circles beside the tower. They're small pixel medals now, each with its own ribbon, grey until you win it and gold after, and the challenges page shows the same medals. The README's picture of the tower, taken before 2.4.0's fix, showed each floor's mark as a big block up the stairs; it's taken again.
- **The old addresses are retired.** pokewebgochi.3dprintsos.com, which handed web pets over to catch151.3dprintsos.com, and the frozen 2.2.0 copy that Knomis older than 2.2.0 updated from, are gone. A Knomi still on 2.1 or older can be updated with the [web installer](https://fedorsosnin.github.io/Catch151/) (without ticking "Erase device", to keep its Pokémon).

## [2.4.3] - 2026-12-11

- **BerryMatch: your Pokémon peeks over the board** (every device). Since the sharper look in 2.4.0, your Pokémon ran round the board's corners at half the size of everything else, so its pixels were half the size too and it looked shrunk. Now it's drawn at the same size as the rest of the world, standing behind the board and peeking over one of its top corners. It comes up from behind the board, watches, hops when you make a ball, earn moves or keep a chain going, ducks back down, and comes up again at the other top corner. A short Pokémon stands whole in the corner.

## [2.4.2] - 2026-12-11

- **The friend at home never stands over yours, nor yours over the balloons** (every device). Beside a wide Pokémon of yours, such as Moltres with its wings spread, the friend beside it stood over a wing. Now the friend, yours and the Party Boost balloons stand in a row with a gap between each. Beside a wide one the friend stands further left, and yours steps right a little to make room; if two wide ones still don't fit side by side, the friend stands at half size. Beside the widest of all, the three legendary birds and Gyarados, there's no room, so the friend waits in the yard behind the balloons for its turn. Yours keeps clear of the balloons too: beside a wide one they move a little right, and the birds and Gyarados stand a little left.

## [2.4.1] - 2026-12-09

- **Friends take turns beside yours at home** (every device). With more than one buddy or the daily visitor around, the one standing beside yours changes every 3 minutes: it walks off to the left and the next walks in, in the yard's order, the buddies first and then the visitor. Before, it was always the first buddy, so a few devices together all showed the same one. Everyone is still in the yard behind the balloons, and a tap on the one at home opens its page as before.

## [2.4.0] - 2026-12-09

- **A sharper look: every picture on one pixel grid** (every device). Until now things were drawn with pixels of different sizes: the text at 2, the scenery at 3 or 4, and each Pokémon at 2 to 5 depending on its species, so small things looked sharp, big ones blocky, and nothing quite matched; on the Knomi, the 3x and 5x pixels fell between its own and blurred. Now the world, every Pokémon, scene and picture, is drawn with the same big pixels, and the text, bars, boxes and buttons on a grid of half that size, on every screen and in every game. Most Pokémon change size a little: the small ones grow (Pikachu among them), and the biggest stay big but stand lower, so Gyarados, Onix and the legendary birds fit on the home and in battles, their lower part behind the icons. The need bars' letters stand upright. On a computer, the bars and the few other things that were drawn smooth are pixels like the rest.
- **One friend beside yours at home, and everyone in the yard** (every device). With buddies or the daily visitor around, one of them now stands with yours at full size, on its left (the visitor walks in and out from the left), instead of a row of smaller ones. The Party Boost balloons sit on the hill to the right of yours, with a red number when more than one friend is here. Tap them for the yard, seen from above, in the place yours lives: everyone strolls about and plays with that place's ball, a soccer ball in the Forest and the Cave, a beach ball on the Beach, a basketball at the Mansion and a volleyball in the Field. One runs to the ball and passes it, the one it's meant for steps into space, and everyone gets a turn. The Party Boost hangs on a board under the **PLAYING TOGETHER** sign. Tap anyone in the yard for their stats, and from a buddy's, swipe on to Battle, Trade and Play. The daily visitor now stays when four buddies are around too; before, the fourth sent it away.
- **Berry Defend's leaderboard shows the wave each best reached** (every device). On its page in the Games menu, each of the best three has a little wave mark and the wave between its gamer tag and score, and the [leaderboard](https://fedorsosnin.github.io/Catch151/leaderboard/) says which Pokémon and which wave, such as "Pikachu, wave 31". The leaderboard also never kept the Pokémon each Berry Defend best was made with; it does now, and fills it in when a device on 2.4.0 sends its best again. A best from before 2.4.0 gets its wave when it's beaten.
- **The Games menu** has a small gap between its rows of cartridges, and the Game Boy's D-pad and buttons are gone, leaving its screen.
- **Holiday hats stay on through a big hop** (every device). When Pikachu, and most others, hopped, the Santa hat stopped short and covered its eyes. It stays on its head now.

## [2.3.4] - 2026-12-06

- **Tilting settles your Pokémon where you want it in Berry Drop, Volley Ball and PikaSurf** (the Knomi and phones on the web). Berry Defend's help for tilting is in these games too: held level or tilted gently, your Pokémon settles onto the spot worth being in within about half a second. In Berry Drop that's under the berry, in Volley Ball under where the ball's coming down, and in PikaSurf the middle of the open lane. Tilting harder, or a few degrees away, you steer as before, so leaning the device swings it to and fro less. A finger and the arrow keys aren't changed.
- **A new mini game: Berry Defend** (every device). Wild Pokémon rush out of the tall grass in waves for the pile of berries behind your Pokémon, and it holds the ridge in front of them. It walks along the bottom with its back to you (tilt, hold a finger to one side, or use the arrow keys; a gentle tilt settles it under the nearest one, as a finger would) and attacks by itself, twice a second: a dotted line in its type's colour up to a crosshair on the first one in its way, anywhere on the field. Each wave brings more, a little faster, evolved ones that take two hits and now and then a big one like Snorlax or Onix. Each one that crosses the ridge takes one of your three hearts. Knock-outs fill a bar over the lake with its move's name on it; full, its name drops in from the top with a fanfare and flies down into that move's button, as in a battle (specials stack, up to three, to save for a pinch; with one kept and a wild one near the ridge, it jumps): tap it (or press the Knomi's button, or Space) for your Pokémon's strongest move across the whole field. Super-effective hits do double. It's the tenth cartridge, beside Pic Snap on the Games menu's third page, with its own leaderboard, which shows the Pokémon each best was made with, and its own song on a computer and the web, a galloping march that speeds up each wave.

## [2.3.3] - 2026-12-03

- **The holidays: a Santa hat on every Pokémon, and snow** (every device). From 1 December to 6 January, every Pokémon on the home screen wears a Santa hat: yours, your buddies' and the daily visitor. Each hat is sized to its Pokémon's head and stays on as it moves, hops, walks and sleeps. Snowflakes drift slowly down over the home, behind the bars and icons. It goes by the game's own clock, so it starts and stops by itself. Don't want it? Turn off **Holiday FX** on the **Settings** page. On a Mac or PC it's also in the right-click menu, and on the web it's the **Holiday FX** button under the game. It's on by default, and it turns off the holiday song too.
- **A holiday song for the home** (Mac, Windows and the web). In the same weeks, the home plays a new carol instead of its own tune. By day it's Jingle Bells, over sleigh bells and a clip-clop trot. In the evening and at night it's a quieter carol of the game's own, on a flute. Both are on the [soundtrack page](https://fedorsosnin.github.io/Catch151/music/). The Knomi has no speaker.
- **A new medal: Evo Line** (every device). Raise all three forms of one evolution line to level 100, such as Squirtle, Wartortle and Blastoise. Regular or shiny forms both count, and so does the one with you. Its trophy stands on the cups' shelf in the trophy room as three gold steps, and its card shows how many of the three you have so far. Evolving keeps the old form at its level, so a Pokémon that evolves at 100 starts its new form at 100 too.
- **Trade Pokémon you've raised, with their level** (every device). A Pokémon you raised that waits in your Pokédex can now be traded too. Its level, training, stars and nickname go with it, and it waits in the other player's Pokédex at its level. The one with you still can't be traded. Both devices need this version: with an older one, only Pokémon you've caught but never raised trade, as before. If the other player has already raised that form, their trade says **You raised one already** and can't go ahead, so nobody loses one.
- **Who's That?'s leaderboard page shows its best three** (every device). Since 2.3.2 Who's That? has its own board, but its page in the Games menu stayed empty on the devices: the scores came from the server and were thrown away. They show now, as on the [leaderboard](https://fedorsosnin.github.io/Catch151/leaderboard/).

## [2.3.2] - 2026-12-02

- **Who's That? scores points for speed** (every device). A right answer is worth 100 points at once, down to 0 at the ten seconds, and a wrong one 0, so a game of ten is worth up to 1,000. Each answer shows its points beside the round, and the end shows how many you got right over your points, with your record. Who's That? now has its own place on the leaderboard: its page in the Games menu shows the best three, and the [leaderboard](https://fedorsosnin.github.io/Catch151/leaderboard/) its top 10.
- **Save codes no longer wait forever without a connection** (every device). With no answer from the server, **NEW CODE** stayed on its waiting screen, with no way out; and with no network at all, loading a game or **NEW CODE** waited for good too. Now each says **No connection. Try again later.** with an **OK** after a while, and the code you have keeps working. (NEW CODE still asks again a minute later, in case the server made the new one.)
- **More room for your save** (the Knomi). A Knomi that once ran BTT's original firmware and Catch 151's first versions still kept the original firmware's settings and a copy of the save from before the game's rename, unused. Together they took up most of the Knomi's small save storage: the Wi-Fi couldn't store its calibration there, and a save that grew could have failed. Once your save is safely under its new name, both are deleted by themselves. Nothing of your game is touched. If you ever go back to BTT's original firmware, set it up again as new.

## [2.3.1] - 2026-12-02

- **The Knomi connects again** (the Knomi). On 2.3.0 a Knomi couldn't open any secure connection to the internet: the **Save Code** page stayed blank and said there was no connection, buddies and scores didn't come through the internet relay, and **Check for update** failed. Wi-Fi itself, the clock and buddies on your own network still worked. The memory those connections need was split into pieces too small for them; they now use the Knomi's much larger second memory. **A Knomi on 2.3.0 can't fetch this update by itself**: install it once with the [web installer](https://fedorsosnin.github.io/Catch151/) and a USB cable, without ticking "Erase device". Your Pokémon are kept, and from then on the save code and updates over Wi-Fi work. Knomis on 2.2.25 or older update straight to 2.3.1 over Wi-Fi.
- **Dungeon Crawler has less on the screen** (every device). The floor and your HP stay at the top, and nothing else covers the dungeon. The bag's button is gone: tap your Pokémon to open the bag, and how many finds you carry sits on its shoulder. What's running shows on the map instead of in pills: a **Repel** is a ring on the floor under you that empties as its steps run out, a **Razz Berry**'s strong hits are red pips over your head, and a **Candy**'s speed is lines behind you. Each hit's damage rises beside whoever took it, in place of the line naming the move.
- **Dungeon Crawler no longer closes by itself** (every device). Holding a finger down to walk and then sliding it up to walk the other way read as the swipe up that leaves a game. Now only a swipe that didn't walk leaves.

## [2.3.0] - 2026-11-30

- **Save codes** (every device). Every game now has a code of three words, on the new **Save Code** page in **Settings**. Type it on another Knomi, Mac, PC or browser with **LOAD A GAME** (on that page, or under the four starters) and your game opens there, with every Pokémon waiting in your Pokédex. The device that had it goes back to the four starters, and the game gets a new code. It's also your cloud save: the game keeps itself saved online by itself, so if a device is lost or erased, its code brings the game back on another. **NEW CODE** gives you a fresh one whenever you want. Keep your code to yourself: anyone who has it can load your game. Nothing about you is stored, no name, email or address, and a game that no device has is deleted after a year untouched. The Knomi needs Wi-Fi for it.
- **A start-up** (every device). Each time the game starts, its logo drops in from the top, lands with a ping and a little bounce, a gleam runs across it and a star twinkles on the 1, then a circle opens onto the game. About two and a half seconds; tap to skip it. The Knomi has no speaker, so it starts without the ping, and so does the web game, because a browser keeps the sound off until your first tap.
- **Dungeon Crawler finds** (every device). What you find on a floor now goes in a bag that holds three: tap the bag (lower right) or your Pokémon, or press the Knomi's button (Space on a computer), then tap one to use it when you want, which costs no turn. An **Oran Berry** heals, a **Razz Berry** makes your next three hits twice as strong, a **Pinap Berry** shows a gold arrow to the stairs, a **Repel** keeps wild Pokémon from following or hitting you for 30 steps, and a **Candy** takes you two tiles a tap until the stairs. Picking one up says what it does.
- **Typed text only gets smaller when it has to** (every device). On every keyboard (your Pokémon's nickname, a save code, the Knomi's Wi-Fi password) the typed line used to drop from big letters to tiny ones as soon as it didn't fit. Now it stays big while it fits, then gets a little smaller with each letter it needs room for.

## [2.2.25] - 2026-11-29

- **Swapping no longer refills the needs** (every device). Food, energy and hygiene now belong to you, not to the Pokémon: whoever you **Swap** to, **Raise** or pick after a **Send** takes them over as they are, along with any mess on the floor. Until now a swap brought the one that waited back full, so swapping out and straight back in topped up every bar. Joy still refills: one that comes back is happy to be back, and a new one starts at 80 as before.

## [2.2.24] - 2026-11-29

- **The Lv 100 Club: every Pokémon you raise is kept** (every device). Each one stays in your Pokédex at its level, one per form (a shiny is a form of its own), with its training, its stars and its nickname. While it waits it rests: it doesn't age and its needs don't drop, so it comes back full.
- **Send, in the first 3 days:** hold your Pokémon for 3 seconds and **Send** puts it in your Pokédex, caught into a Poké Ball, and you choose the next one. The ones that wait come first, with their level tags; choosing one brings it back at its level.
- **Swap and Raise:** once the Pokémon with you is 3 days old (Lv 73), a two-page message explains the Pokédex's two new buttons, which stay from then on. **Swap** brings back one you raised, at its level; **Raise** starts a new one at Lv 1 from a first form you've caught but never raised. The one with you is caught into a Poké Ball, and the new one comes out of another, thrown in from the side.
- **The Pokédex shows what you've raised:** a level tag on each one (grey **LV23**, gold **100**), a sparkle when you have it shiny, and its stars along the bottom. A Pokémon at 100 gets a gold board on its page, and the **Lv 100 Club**, on the pages after the 17, has everyone you've raised to 100, each with a card of its training and **Swap**.
- **Evolving keeps the old form** in your Pokédex at the level it evolved at. If the next form already waits there, the **Evolve** button doesn't come up by itself, and the hold's **Evolve** warns first that the one waiting will be replaced.
- **No goodbyes:** a Pokémon no longer says goodbye, and you can't let one go; the hold's goodbye and release are gone. A Pokémon that runs away still leaves, and isn't kept: its form stays in your Pokédex with no level.
- **Only the stars a form has are drawn:** a 1★ form shows one star, not one lit and two dim, everywhere stars appear.
- **Tap your Pokémon's name at home to rename it:** the keyboard opens with its name already typed in, so you can see what you're changing. Delete it and type a new one, or press **OK** to keep the species name (it then still changes when it evolves).
- **A new streak flame:** the streak's icon on the card and on the streak banner is now a pixel flame in the game's own style.
- **Updating keeps everything:** the Knomi keeps the ones that wait apart from the save, at the end of the space for the Pokémon pictures, where an update doesn't reach; **Start Over** clears them with the save. On the web, **Export save** carries them too.

## [2.2.23] - 2026-11-28

- **The button no longer starts a game behind the gamer tag's keyboard** (the Knomi): with the keyboard up over a game's card (the first game you choose, or its **EDIT**), pressing the button sent the card away unseen, and closing the keyboard dropped you straight into the game with no **Ready, GO!**. The button now does nothing while the keyboard is up. Since 2.2.19.
- **Space no longer wipes your given gamer tag** (Mac, Windows and the web): pressing Space over the first ask, as you would for **Ready, GO!**, replaced the tag you were given with a space, and **OK** then said **PICK ANOTHER**. A tag can't start with a space, so it now does nothing.
- **No trail on the Games menu:** holding a finger (or the mouse) on the Games menu until its preview showed, then moving it, left copies of the preview behind each time the Game Boy's power light flickered. The light now holds still while a preview is up. Since 2.2.19.
- **The Games menu closes as soon as your Pokémon falls asleep**, instead of up to a minute later (taps on it did nothing in between). Since 2.2.19.
- **The leaderboard pages ask for the latest scores every minute** while one is open, as they were meant to; they only asked every other minute.
- **Pic Snap has all its room after a game closed under its card** (the Knomi): a game ended by a ceremony or the button's reset while its how-to card was up kept the card's picture in memory until the next game's card, so a Pic Snap right after could have less room for its photos.
- **Updates only take Pokémon pictures that are at least as new as the firmware** (the Knomi): if Catch 151's site didn't answer, the Knomi asked the old site, and once the pictures change, it would have swapped in the old site's. It also refuses an update meant for another board. Nothing has gone wrong yet: today both sites have the same pictures.
- **Your leaderboard entries are yours alone** (every device): each Knomi, Mac, Windows and browser copy now has a key of its own, sent with its scores. Once the leaderboard has seen a device's key, nobody else can post scores or change the gamer tag under that device. A Knomi's key comes from its chip, so it stays the same even if you erase it and start over. Copies that haven't updated yet post as before until they do.
- **Knomi updates are signed:** a Knomi installs an update only if it's signed with Catch 151's release key, as the Mac and Windows apps already did, and only the exact firmware and Pokémon pictures that were signed. Before, it trusted the secure connection to the site alone.
- **A new version that doesn't start properly is undone** (the Knomi): a Knomi was meant to go back to the version it had when a new one didn't start, but each new version was counted as working the moment it began, before any of the game ran, so one that went wrong as it started would have kept going wrong. A new version now has to run for 30 seconds before it's kept. And when the Knomi does go back, it no longer installs that version again by itself every hour: it waits for a newer one, and **Update** in **Settings** can still try it by hand.
- **Windows checks an update is the version it says** before installing it, as the Mac does: a signed app put up under the wrong release (an older one) would have gone in, then been found and put in again every hour.
- **Pic Snap's first Pokémon is there at once** (the Knomi): the how-to card made its picture out of the room Pic Snap keeps for its Pokémon, so the first place's Pokémon couldn't load until the card had gone. The card's picture is now made before Pic Snap sets its room aside.
- **Pic Snap's focus, with memory short** (the Knomi): when there's only room for some of the lens's pictures, one focus step showed the picture before it. Each step now shows the picture made nearest it.
- **The browser keeps your save** (the web game): the page now asks the browser to store your Pokémon for good, so it isn't cleared when the browser wants room. Browsers that say no change nothing, so keep using **Export** for a copy. Loading a save with **Import** also stops the game first, so it can't write the old Pokémon back over the new one before the page reloads.

## [2.2.22] - 2026-11-27

- **Pic Snap shows each place's own Pokémon:** tapping the print to move on could bring the last place's Pokémon along into the next one (Pikachu in the sky, Gastly on the beach and out on the water). Since 2.2.18.

## [2.2.21] - 2026-11-27

- **Your gamer tag, asked once, before your first game:** the first time you choose a game, its keyboard comes up over the game's card: type a name, or keep the one made up for you with **OK**, then play. It no longer comes up after games (or not at all after **PLAY AGAIN!**, which let a new player go on without ever being asked). Change it any time with **EDIT**, on the Games menu's label or at the top of a game's card. If you've updated without ever picking one, it asks you once too, the next time you choose a game.

## [2.2.20] - 2026-11-26

- **Big Pokémon always load:** loading a Pokémon's pictures took twice their size in memory for a moment, so with little to spare a big one (Onix, Gyarados) could fail to show, most of all in Pic Snap, which could then leave a place empty. Now it takes their size once, and Pic Snap keeps room for the biggest. (The Knomi; the Mac, Windows and the web never ran short.)
- **No keyboard zoom in the browser** (the web game, 2026-11-27): on a phone or a tablet too, a tap types the letter under it, as a click does. The Knomi keeps the zoom.

## [2.2.19] - 2026-11-26

- **Every player has a gamer tag, so no score shows up nameless:** each player now starts with a gamer tag made up for them, two letters and two digits like **KT47**, and their scores go to the leaderboard with it. The label on the Games menu now has a green **EDIT** tab instead of a small pencil, so it reads as something to tap. While the tag is still the one they were given, it shows grey, and the gamer tag's keyboard comes up after each scored game to ask for their own: the first letter typed starts a new tag, and **OK** keeps the given one as theirs. Before, the keyboard came up once, and closing it left every score after that on the board as `----`. Players who never picked a tag get one made up for them too, so their scores show with it. The keyboard now says **SHOWN ON THE LEADERBOARD** instead of pointing to GitHub. Entries already on the board without a tag no longer show; each one comes back with a tag once its player updates.
- **A game's page shows its top three alike:** the first, second and third are three rows the same size, the first with its crown and its score in bold, and the day it was set (Reel Fishing: the fish) under its tag. That leaves room for a big **TAP TO PLAY** button across the screen, easier to hit on the Knomi.
- **Your gamer tag on every game's card:** a scored game's how-to card now says **PLAYING AS KT47** with a green **EDIT** tab at its top, over how to play. Tap it to change your tag right there; closing the keyboard brings you back to the card.
- **Pinball starts at once on the Knomi:** about every other game, the first frame froze for over half a second while the table was painted. Now the how-to card drops in straight away and the table is painted behind it while you read.
- **The Games menu responds sooner on the Knomi:** it's only drawn again when something on it changes, so taps on it are picked up sooner. Its power light still flickers.
- **Pic Snap gets ready sooner on the Knomi:** while its how-to card is up and nothing on the screen moves, the Knomi no longer redraws the same screen every frame, and spends that time getting the first place ready instead. If you press **Ready, GO!** before the place is ready, a bar fills across the screen until it is, so it never looks stuck.

## [2.2.18] - 2026-11-25

- **Pinball ends properly again:** since 2.2.15, losing your last ball left the table empty with no balls and nothing happening, and sending the ball round the orbit at the top could end the game in the middle of play. A name Pic Snap added had taken over Pinball's "game over" signal. Now the orbit just scores, and the last ball down the drain brings up your score and record as before. (On every device: the Knomi, the Mac, Windows and the web.)
- **BerryMatch no longer closes when you swipe a piece:** a swipe up from the lower half of the board was read as the swipe that leaves a game, so the game shut with no reward, as if it had crashed. Now swiping a piece moves it the way you swipe, as in other match-3 games, and tapping one piece then the one beside it still works. To leave, swipe up from under the board or a bottom corner, or make one long swipe up.
- **Pic Snap has a song of its own:** on the Mac, Windows and the web, Pic Snap no longer borrows Travel's tune. **Pic Snap** is fast, as you hurry to get the shot before the Pokémon goes: a quick run up into each phrase, a driving beat, a galloping bass, and the shutter in the tune, its notes going off in bursts of three, click-click-click, with the drums clicking along and a clap where each phrase ends. In the middle a brass tune climbs over chords whirring like a lens racing to focus. It's on the [soundtrack page](https://fedorsosnin.github.io/Catch151/music/) too, 33 songs now. (The Knomi has no speaker, so it stays quiet.)
- **Pic Snap opens without stopping and gets each place ready sooner:** on the Knomi, opening it used to stop the screen for about 4 seconds before the how-to card came up, and the next place took about 10 seconds to get ready after a photo. The blur that softens what's out of focus did most of that work: it now goes through each picture once instead of about ten times, with far less work a pixel, and the dither remembers the colours it has already worked out. A place is now ready in about 4 seconds, the first one under the card, and aiming is smoother (a frame every 63 to 70 ms, from up to 112). The pictures are exactly the same as before.
- **Pic Snap's print is quicker:** after each photo, the print screen is drawn once and kept, instead of being redrawn every frame, so the next place gets ready sooner.
- **Every game's how-to card is quicker on the Knomi:** once the card has landed, the Knomi works it out once and puts it back each frame, darkening only the game round it, instead of drawing the whole card and darkening the whole screen every frame. It looks exactly the same. On the Mac, Windows and the web, where its button lifts under the mouse, it's drawn as before.
- **Pic Snap's card goes away with a swipe, as every game's does:** while you hold a finger on the screen, Pic Snap stops getting the next place ready, so the frames stay quick enough to see the swipe. Before, a quick swipe could start and end between two frames and count as a tap.
- **Pic Snap and BerryMatch hold the screen still:** on the Knomi, the screen no longer turns if you tilt it mid-game, as in the other games.

## [2.2.17] - 2026-11-23

- **Pic Snap counts down to the next photo:** after each photo, under its print, a gold line counts the seconds to the next one (**NEXT SHOT IN 3**, 2, 1), then says **GET READY!** while the next place comes up, so you're ready when the Pokémon shows. "It got away!" counts down the same way. A tap still skips the wait, and after the tenth photo the roll comes as before.

## [2.2.16] - 2026-11-23

- **Tap anywhere to play:** on a game's own page in the Games menu, a tap anywhere on the Game Boy screen starts that game, not only the small **Tap to play** line at the bottom, which was hard to hit on the Knomi. A swipe across the screen still goes on to the next game's page, and the side buttons and the X work as before.

## [2.2.15] - 2026-11-23

- **A game's end shows the speed it trained:** under the happiness, a mini game's result now says **SPD TRAINING +4**: how much your Pokémon's speed training went up, as the card's Training page counts it (the better the game, the more). Nothing shows once speed training is full at 100, or after a game too short to train. Reel Fishing's end has no room for it, but it trains all the same.
- **The hold menu takes your taps:** while the ring is open, nothing on the home screen under it reacts, so a tap on Sound right over the map icon no longer opens Travel as well.
- **The Game Boy's power light shows:** in the Games menu, its red light sits just above the left page arrow, where nothing covers it.
- **A Sound page:** on the Mac, Windows, the web and the Waveshare board with a speaker (not the Knomi, which has none), the hold menu has a fifth item, **Sound**, with a speaker. The ring goes Stats on top, Medals up right, Settings down right, Sound down left and the Pokédex up left, each icon in the middle of its part of the ring with its word centred under it. It has one slider for the music and one for the effects and the Pokémon's cries, each from 0 (off) to 3, and a big **Mute** button that turns both off at once; **Unmute** brings back what was on, at the same levels. Settings is down to the time, the time zone and the language.
- **A smaller clock in Settings:** the time on the Settings page, the time zone picker and the set-the-time page is a size smaller, with room round it, so it no longer touches the panel's edge or the button under it.
- **Settings' taps land where they look:** on the Knomi, a tap on the lower half of the Sound switch or the top of the Language button opened the time zone picker instead (an old button's place was still being checked first). Each now does what it shows.
- **New mini game: Pic Snap:** the ninth cartridge, on the Games menu's third page. A camera on Knomi Island: ten places, two in each zone (the Forest's tall grass and pines, the Beach's shore and waves, the Cave's crystals and a ledge, the Mansion's graveyard and lit window, the Field's sky and its flowers at sunset), and a wild Pokémon of that zone shows up in each, out of the grass, the sea or the dark, from behind a log or a rock, or down from the sky. It stays a few seconds, breathing, looking about, hopping and taking a few steps. The camera drifts on its own and its lens hunts for focus, sweeping from the things close by through the Pokémon to the things far off; out of focus is drawn in the place's own colours, dithered like the game's skies. Tap anywhere (or click, or press Space) to snap: up to 50 points for focus and 50 for the Pokémon in the middle, 1,000 a roll of ten. Each photo comes up as a print with its points, the roll as small prints at the end. Your best roll is kept and goes on the online [leaderboard](https://fedorsosnin.github.io/Catch151/leaderboard/) with your gamer tag (asked for after your first roll if you haven't made one), and a game gives joy and speed training like the others (a point for every 40).
- **A new case of its own:** the 3D-printed case is now an original design, replacing the old Poké Ball remix: a round puck 48.6 mm across and 12.1 mm thick with the glass flush with the face, a red bezel that twists on with no screws, a big BOOT key in the side, room inside for the Wi-Fi antenna, and four 6 × 2 mm magnets that hold it on a half-ball stand at 45°. Nothing needs supports. It's on [MakerWorld](https://makerworld.com/en/models/3651088-catch-151-knomi-v2-case-with-magnetic-stand) and [Printables](https://www.printables.com/model/1923425-catch-151-knomi-v2-case-with-magnetic-stand), with 3MFs for Bambu Studio, OrcaSlicer, Snapmaker Orca and PrusaSlicer, an STL of each part and a STEP to remix; the README, the web game's page and the Knomi installer's page show it, on its stand with the game playing.
- **Each game has its own page, with its leaderboard:** tap a cartridge in the Games menu and its game's page opens; left and right (the side buttons, or a swipe) go round all the games, in the cartridges' order, Pic Snap's next to Berry Drop's again, and the X goes back to the cartridges. Each is drawn like an old Game Boy title screen in the screen's own greens: the game's name, its cartridge picture in a Pokémon Red and Blue style box, its best (the high score, the longest run or ride, the deepest floor, the biggest fish and its kind) with a crown before the gamer tag that set it and the day, then the second and third. Your own tag is lit up. **Tap to play** starts that game, and when it ends you come back to its page to see where you stand. The best three come live from the online leaderboard whenever the Games menu opens (and each minute while a page is up); with no connection the page says so. Who's That? keeps no score, so its page says it's just for fun.

## [2.2.14] - 2026-11-19

- **A cleaner leaderboard:** the cartridges on the leaderboard picture are cut out along their own outline, without the Game Boy's green screen showing in the corner each cartridge has cut off. BerryMatch has its row.
- **Even text and lines on the Knomi:** the Knomi's screen is 240 pixels across but the game's picture is 233, so it used to be stretched by showing 7 columns and 7 rows twice, and any letter stroke or line that landed on one came out twice as thick. The picture now shows pixel for pixel in the middle of the screen, with a thin dark edge (3 to 4 pixels) round it inside the rim's shadow, and taps line up with it the same way. Every stroke is the same width on every screen.
- **New mini game: BerryMatch:** the eighth cartridge, on the Games menu's second page. Tap a piece, then one next to it, and the two swap places; three or more of a kind in a row or a column are caught, the pieces above fall into the gaps and new ones drop in from the top, and whatever lines up as they land is caught too, each step of a chain worth more. A swap that lines nothing up swaps back. The pieces are the game's own Razz, Oran and Pinap Berries and the Rare Candy, as big and sharp as in the backpack, on a 5 by 5 board with its corners cut, round like the screen, and a tap that just misses the piece beside the one you picked still swaps with it. Four in a line leave a **Great Ball**, which catches its row and its column; a row and a column crossing, an **Ultra Ball**, which catches everything two steps around it; five in a line, a **Master Ball**, which catches the whole board. Swap a ball with any piece next to it to set it off. A game starts with twenty moves and playing well earns more: a Great Ball made earns 1, an Ultra Ball 2, a Master Ball 3, and a chain that keeps going past its third catch 1 more for each one after, shown as a green +1 by the moves left (a game lasts about 35 moves on average). When no swap is left the board shuffles itself, and after ten seconds with nothing done, two pieces that would match wiggle as a hint (three hints a game, then no more). Your Pokémon plays along: small, as if a little way off, it runs in from the edge of the screen (from the side, or from above or below) to one of the board's cut corners, waits there facing you, hops now and then and whenever you make a ball or earn moves, and runs off again, then comes back at another corner. On a computer the mouse works like a finger, and the arrow keys move a cursor: Space picks a piece, then an arrow swaps it that way. Your best score is kept, and a game gives joy and speed training like the others (a point for every 200). On a computer and the web it has a song of its own, **BerryMatch**, sweet and bouncy (on the [soundtrack page](https://fedorsosnin.github.io/Catch151/music/) too, 32 songs now), and your best goes on the online [leaderboard](https://fedorsosnin.github.io/Catch151/leaderboard/) with your gamer tag, as the other games' do.
- **A missed ball flies away:** a ball that misses keeps going the way you threw it, past the Pokémon and off into the distance, smaller and smaller until it's gone, instead of dropping to the bottom of the screen.
- **Type on your keyboard:** on the Mac, Windows and the web, while the keyboard for a nickname or your gamer tag is open, you can type on your computer's keyboard: letters, numbers and symbols, Space, Backspace, Enter for OK and Escape to close it. The rest of the time the keys work as before (the arrows, and Space for the button).
- **Overfeeding makes a mess:** a berry given when the food bar is already full takes a quarter off its hygiene, so stuffing your Pokémon is no longer free.
- **Goodbye: it walks off into the distance:** a Pokémon you say goodbye to (or that runs away) walks away getting smaller and smaller, then fades out, instead of sinking into the ground. A new Pokémon walking in comes up from behind the hill's top again, not out of the ground below it.

## [2.2.13] - 2026-11-19

- **Search is easier to press:** in a zone, the Search bar is half again as tall, with the grid's squares a little smaller to make room, and it answers anywhere in the band between the grid and the X, the "Page 1 of 5" line included, and out past the grid's sides (Fedor: "too small to press on the knomi"). The squares and the X work as before.

## [2.2.12] - 2026-11-18

- **Instant taps:** a button acts the moment you touch or click it, on the Knomi, the Mac, Windows and the web (Fedor: "this instant click feels way better"). The large copy of a button no longer pops up while you swipe or move around: it shows only when you hold your finger still on a button you slid onto. A swipe that starts on a button presses it; start it beside the buttons, or use the arrows at the sides.
- **Several Wi-Fi networks:** the Knomi remembers the last five networks it joined and connects to whichever it hears best, so it can go between home and work. The **Change Wi-Fi** list ticks the ones it knows, and picking one doesn't ask for the password again.
- **Wi-Fi tries again sooner:** a Knomi that can't join its network, for whatever reason (out of range, turned away), tries again after 1, 2 and 3 minutes before falling back to every 10. Before, only a refusal got a quick retry.
- **Reel Fishing: a better look at your catch:** a fish you land hangs in the air with its name for about two seconds, and the weigh-in stays up until it has said how big it is, so the last quick taps of a reel no longer skip it. A tap moves on after that, as before.
- **Reel Fishing: the moon is out of the way:** at night the moon sat under the LINE gauge's label while you reeled; it has moved a little left and down, and the sun with it.
- **Wi-Fi trouble is easier to see:** the USB console logs every connection event with the reason the router gave, and `TXPOWER` lowers the radio's transmit power for boards that hear a network but can't get in.

## [2.2.11] - 2026-11-18

- **A record for each fish:** the [leaderboard page](https://fedorsosnin.github.io/Catch151/leaderboard/) lists all 23 kinds of fish in Reel Fishing, each with the heaviest anyone has landed, the gamer tag and the day; the ones nobody has caught yet wait there too. Your game sends the heaviest of each kind you land (your biggest fish since the board started over counts for its kind).
- **Shiny music:** a shiny wild Pokémon gets the legendary battle music.
- **The keyboard zooms for fingers only:** on the Mac and Windows apps, and with a mouse in the browser, a click types the letter under it. The Knomi, and the web game on a phone or a tablet, keep the zoom.

## [2.2.10] - 2026-11-16

- **The Leaderboard starts over:** its first scores came from games still changing while they were made (a Berry Drop of 255 from before it sped up), and from before gamer tags. The board is empty again, and each game keeps a best for the board from now on, from zero, beside its all-time record: only games you play from this version count, and the gamer tag is asked for after the first of them. Copies on 2.2.9 no longer put their all-time records on the board.
- **The bedside clock wakes up quietly:** when your Pokémon wakes, the big clock fades out where it is and the clock is back on top straight after, instead of gliding back up over your Pokémon. Its glide down when it falls asleep is a little quicker.
- **The bedside clock on the Knomi only:** on a computer and in the browser the clock stays on top while your Pokémon sleeps.

## [2.2.9] - 2026-11-16

2.2.8 went out in this release too: its Pinball changes and the bedside clock are under 2.2.8 below.

- **The Leaderboard:** each minigame's best ten from every copy of the game, with the gamer tag that set each one and the day, on a [page of its own](https://fedorsosnin.github.io/Catch151/leaderboard/), with each game's best on the README: Berry Drop, Rock Hopper's longest run, Dungeon Crawler's deepest floor, PikaSurf's longest ride, Reel Fishing's biggest fish and Pinball. Each copy sends the buddy relay its bests and its tag, nothing else about you.
- **A golden cartridge for the best score:** hold the best score of any game on the leaderboard and a new medal, **High Score**, is yours for good: a golden Game Boy cartridge on the trophies' shelf beside the level 100 cups (the shelf is called Trophies now). The buddy relay tells your game when one of your bests is the first.
- **Your gamer tag:** up to four characters, typed under ENTER GAMER TAG, asked for once after your first game with a score, and changed from its label on the Game Boy under GAMES in the Games menu. A rude one gets PICK ANOTHER, and one that slips through shows as `****` on the leaderboard.
- **A keyboard you can type on with a finger:** tap near the letter you want and the keys around it zoom in about three times wider; tap the big ones to type as many as you like, and the blue down arrow takes you back to the whole keyboard. For your Pokémon's name, your gamer tag and the Knomi's Wi-Fi password.
- **The repository's front page:** everything is in one `Catch151` folder now, so the README, its art and its moving pictures come straight after a short list of files instead of a long one. To build it yourself, clone it and work in `Catch151/Catch151`, the Arduino sketch (`Catch151.ino`, which was `PokeKnomiGochi.ino`). Knomis keep updating over Wi-Fi as before, and the Mac and Windows apps too.

## [2.2.8] - 2026-11-16 (released with 2.2.9)

- **Pinball, Dugtrio:** beat Diglett twice and the next time the bumpers bring it up, it evolves into Dugtrio, blinking white between the two the way your own Pokémon does when it evolves. Then you have 20 seconds to hit its three heads, three gold dots under it counting them down: 1000 a head, and 2000 more for all three. If it gets away it comes back as Dugtrio, without evolving again.
- **Pinball, a cave at night:** on the night table the tall grass is a cave, a moonlit pile of boulders with eyes glinting in its mouth, and cave Pokémon come out of it (Zubat, Geodude, Clefairy, Onix, Cubone...). Out of the meadow's grass come forest and field ones (Pidgey, Weedle, Oddish, Pikachu...). Something unseen rustles round the grass now, shaking the blades and throwing up bits of leaf, and the cave's eyes blink; both go quiet while the wild one is out in the ring.
- **Pinball, a bigger ball and round corners:** the ball is bigger (13 pixels across its middle, from 10), and the slingshots sit a little higher to leave it room. Where the wall meets the rails down to the flippers, the sharp corner is now a smooth curve, so a ball rolling round the rim keeps its speed onto the flipper instead of stopping dead in the corner.
- **Asleep, the home is a clock:** when your Pokemon goes to sleep, the clock glides down from the top to between it and the icons, about three times bigger, so a Knomi left on a desk is a bedside clock. It glides back up when it wakes. It shifts by a pixel or two each minute, so the screen isn't lighting the same pixels all night.

## [2.2.7] - 2026-11-16

- **Pinball, a seventh game:** the round screen is the table and its rim the wall. Hold the left or right half to raise that flipper (on a computer the Left and Right arrows; the Knomi's button or Space raises both). A ramp straight up the left into the top corner, arrows chasing up it, goes over the orbit lane and becomes a wire rail down the rim back to your left flipper; the ball rolls under the wire round the orbit, lighting berries (all six double the points). Three bumpers, painted as a Poke, a Great and an Ultra Ball: hit all three and Diglett pops up between them, to hit before it ducks back down (+1000). Roll the ball into the tall grass by the right wall and a wild Pokemon jumps out into the ring in the middle of the table: every hit of the ball on it is your Pokemon's move (with its real damage and type), 20 seconds to knock it out (+500). The ball is a Poke Ball that rolls as it goes. Two tables, one at random each game: night-blue on chrome, or a meadow on wood, and a song of its own, **Pinball**, on the [soundtrack page](https://fedorsosnin.github.io/Catch151/music/#pinball) too. Three balls; the best score is kept.
- **Four cartridges a page:** the Games menu shows four, with a second page (Pinball's), its arrows where every paged screen has them; only the cartridges slide as the page turns. A game's end goes back to the page with that game on it, not the first.
- **Reel Fishing weighs in pounds:** every weight in the game now shows in pounds (lb), to a tenth: the weigh-in and its gauge (marked every 100 lb), the total along the top while you fish, and the end with each fish, the total and your record. The goal lines are where they were, about 110, 331 and 661 lb. Records already set carry on and show in pounds too.
- **Your biggest fish:** Reel Fishing now keeps the heaviest single fish you've landed, with what it was. When one beats it, the weigh-in says **YOUR BIGGEST EVER!** under how big it is for its kind.
- **The biggest fish of all, on the README:** each copy of the game tells the buddy relay its heaviest fish (only the weight, the kind and if it's shiny; nothing about who), and the relay keeps the heaviest anyone has landed. It shows on a **biggest fish** badge next to **live players** at the top of the README. A weight a fish can't reach is ignored.
- **Smoother glows in Reel Fishing:** the screen's edge glowing gold at a bite, red with the line too tight and blue too slack was drawn in 4-pixel blocks with a checkerboard over its outer half, which looked coarse in a big window on a computer. It now fades pixel by pixel and eases out with no hard inner edge, finely dithered on computers and the web so a large window shows a smooth fade. On the Knomi it fades smoothly too, and takes less work a frame.

## [2.2.6] - 2026-11-14 (Windows)

- **Windows handhelds and tablets no longer freeze (Windows):** with **Tilt with the Device** on, a PC with a motion sensor (a ROG Ally, say) barely moved, its screen as good as frozen and its fans at full speed: the game asked the sensor for a reading 60 times a second and waited for each one. The sensor now sends its readings to a thread of its own as they come, and the game never waits on it. A PC too slow for a moment also keeps answering taps, the menu and dragging, where before it stopped until it caught up.
- **Holding works on a touch screen (Windows):** holding a finger on the screen did nothing, so the hold menu never opened (taps and swipes worked). Windows kept the touch back while it waited to see if it was its own press-and-hold right-click; the game now takes the finger the moment it lands. Holding a finger on the ring still opens the app's menu.

## [2.2.5] - 2026-11-14

- **Reel Fishing, a sixth game:** five casts off the pier at the Beach. Tap the water by a fish (bigger shadows weigh more), wait out the nibbles, tap when the float goes under, then tap to the beat to reel it in, keeping the white needle in the green of the **LINE** bar on the right: too fast snaps the line, too slow and it slips off, each weight has its own pace, and the fish pulls a little unevenly from beat to beat. Every fish is weighed (a gold gauge on the left fills to its weight and says how big it is for one of its kind) and let go; the score is the total weight against bronze, silver and gold lines (50, 150 and 300 kg), and a giant comes in every game. Everything shows on the screen (the float, rings, a "!", the screen's edge glowing, the line's colour), so it plays as well on the Knomi, which has no speaker; computers add its sounds and two new songs (the fight song plays at the fish's pace), and phones and controllers buzz. The Knomi's backlight flashes at the bite. The rod comes in from the screen's left edge, in your hands, and the five casts are round slots along the top that fill with what each one landed. The Game Boy now holds six cartridges, 3 x 2, and its power light is lit, flickering now and then.
- **Smoother on the Knomi:** the home screen drew about 7 frames a second and the hold menu about 5; both now keep up the full 10, and every other screen has more room to spare. Every frame is sent to the screen while the next one is drawn, and the shapes that never change (the hold menu's ring, the need bars, the icons' band, the bars' labels) are worked out once instead of every frame. Nothing looks different.
- **No freeze when buddies connect (Knomi):** the Knomi now connects to the buddy relay (for buddies on other networks and in the browser) in the background. Before, the screen stopped for a second or two while it did, and for up to half a minute when the relay couldn't be reached.
- **Back on Wi-Fi sooner (Knomi):** turned away by the Wi-Fi, a Knomi tries again after a minute, then two (it waited ten), and it says goodbye to the router before restarting for an update, so it's let straight back in.
- **Sharp medals on the Knomi:** the writing on the medals, in the trophy room and on their cards, was blurry on the Knomi's screen. Each medal's pixels now sit on the Knomi's own, so their names and numbers are crisp. Computers were sharp already.
- **Attack trains slower:** a battle won now adds 3 attack training, not 6, so it takes 34 wins to reach the most, not 17.
- **Catch chances on the Catch 151 Dex:** each Pokémon's page has a new **Catching** tab with its chances of 1, 2 and 3 stars, regular and shiny: of each catch (every wild Pokémon is shiny 1 time in 100, and a catch is 1★ 50 times in 100, 2★ 35, 3★ 15), and how often a Search in its zone or a Wild Encounter turns it up that way. A shiny 3★ Mewtwo, say, is 1 Search in 66,667 at the Mansion. The numbers come from the game's own rules, and a test checks them against what the game really does.
- **Three games renamed:** PokeRun is now **Rock Hopper**, PokeDungeon is **Dungeon Crawler** and Poké Ball Volley is **Volley Ball**, in every language, on their cartridges and in the music. Your records and medals carry on.
- **The soundtrack, online:** [all 30 songs](https://fedorsosnin.github.io/Catch151/music/) (Reel Fishing's two among them), each zone's exploring and battle songs together with its picture, played live in the browser by the game's own synthesizer, with a scope for each of its four voices. The README's computer screens move now (a battle, Knomi Tower, Knomi Island and the starters), and it opens with a short video of the soundtrack and tells how the music and the cries are made, all of it original.
- **New app icons, drawn from the Catch 151 logo:** on a Mac it now sits on Apple's grid like other apps (no longer larger than its neighbours in the Dock), on an iPhone's home screen it's a full square that iOS rounds (no black corners), and Windows gets every size drawn crisp. The online Pokédex's iPhone icon is fixed the same way.
- **Tidied up under the hood:** the original game's look (1.x), kept until now behind a build switch, is gone with its code, about 3,200 lines, along with old screenshots and tools nobody used. Nothing you see or play changes, and the Knomi's firmware is a little smaller.

## [2.2.0] - 2026-11-13

- **The game is now Catch 151** (it was PokeKnomiGochi). The apps are **Catch 151 for Knomi, Mac, Windows and Web**, with a new pixel-art logo and icon: on the About page, atop the web page, and as the apps' icons. The online Pokédex is the **Catch 151 Dex**.
- **Everything moves over by itself, and your Pokémon comes along:**
  - **Knomi:** it updates from the game's new address (and the old one still answers, so no Knomi is left behind). The web installer is at the new address too.
  - **Mac:** the app renames itself to **Catch 151** the next time it updates, and keeps your pet. A fresh download is Catch 151 from the start.
  - **Windows:** the app is called Catch 151 and keeps your pet.
  - **Web:** the game is at [catch151.3dprintsos.com](https://catch151.3dprintsos.com). Opening the old address takes your Pokémon to the new one by itself, once (it never replaces a Pokémon already there). On a phone where you added it to the Home Screen, open the old address in the browser once, then add the new one.
  - **Buddies:** old and new versions still meet: the relay answers at both addresses with one lobby.
- **About page:** the Catch 151 logo, the version, and the GitHub and YouTube buttons.

## [2.1.4] - 2026-11-13

- **Sound and Music apart (Mac, Windows and the web):** **Sound** sets the effects and the Pokémon's cries, **Music** the music, each on its own. Turning Sound off or down leaves the music as it is, and the music makes way for an effect only as far as the effects are loud. The web's **Mute** button is now **Sound: On / Off**, beside **Music**.
- **The CRT screen's edge:** no more black bars at the sides. The thin strip between the picture and the ring now shows the picture's own edge, shading softly into the ring, with the scanlines running straight to it. The need bars stay where they were.

## [2.1.3] - 2026-11-13

- **Music on the Mac, Windows and the web:** 28 original chiptune tracks, in the same square-wave voices as the sounds. Home has its own tune in the manner of the old handhelds' hometowns, slower and dreamier at night, and it fades after 2 minutes untouched until the next tap. Travel has a tune for the island and one for each zone, and each zone has its own battle theme (a swung Beach, an echoing Cave, a Mansion waltz, a Field march). Knomi Tower, legendary, tower and buddy battles, the menus, the mini games, a win, an evolution and a goodbye each have theirs too. The Knomi has no speaker, so nothing changes there.
- **Pokémon cries:** every Pokémon has its own call, built the way the old handhelds' sound chip built sounds (our own, not copied from any game): when you pet it at home, after a battle it wins and when you pat its Pokédex entry. Small, quick Pokémon cry higher and big ones lower, and a line of evolutions sounds alike. The online [Shiny Pokédex](https://fedorsosnin.github.io/PokeKnomiGochi/sprites/) plays them too.
- **Sound and Music levels:** each from 0 to 3, on a slider in Settings, on a computer and the web. **Music** in the Mac and Windows menu (Off, Low, Medium or High), and a **Music** button under the web game.
- **A softer CRT screen:** half the glow and half the curve, and whites and light greys no longer wash out to the same white. White panels keep their light grey and pale blue details, the HP bar's track shows, and the sky stays blue.
- **The Knomi's screen darkens softly into its rim,** for a rounder, bubblier look. The need bars' labels stay bright on top.
- **Ultra and Master Balls:** only battles you win fill their bars now.

## [2.1.2] - 2026-11-12

- **A CRT screen on the Mac, Windows and the web, on by default:** the game as on an old tube TV. Each scanline is a soft beam that swells where the picture is bright, the colours are richer with a warm glow and halo, and the picture bulges as through curved glass into the tube's dark edge, with a reflection and a little grain. Taps and clicks land on what you see through the curve. They now open at Large; **CRT Screen** in the Mac and Windows menu (a **CRT** button under the web game) turns it off.
- **Bigger, sharper windows (Mac and Windows):** the sizes move up one: Small is about the old Medium, Medium the old Large, and a new Large is nearly as big as the web version's. Every size is drawn sharp: the screen is blown up by whole pixels first, and Small and Large land exactly on a Retina screen's pixels (Large on Windows at 100% and 200% scaling too), so the pixel art stays crisp instead of blurring.
- **A drop shadow under the Mac and Windows apps:** a soft shadow under the round window, as if it floats over the desktop. Clicks go through it to whatever is underneath.
- **Your Pokémon's nickname in battles:** the HP panel and lines like "SPLASHY: DRAGON RAGE!" use the name you gave it, in wild and buddy battles, PokeDungeon and Knomi Tower.
- **Travel:** sliding between Knomi Island and Knomi Tower moves the whole map, so the tower no longer shows at the bottom of the island while it slides. Only the ✕ stays put.

## [2.1.1] - 2026-11-12

- **Evolve when you want:** the red **Evolve** button now has a grey **Not now** under it. **Not now** (or **Keep form**) keeps your Pokémon as it is for good: the button no longer comes back an hour later, or after a restart. Whenever you're ready, hold your Pokémon for 3 seconds: while it can evolve, a box saying "Your CATERPIE is trying to evolve!" with an **Evolve** button sits above the release question. Tapping anywhere else while the buttons are up does nothing, so a slip can't decide. Its next form is asked about once again.
- **Party Boost:** a round button with two balloons and **+2**, in the sky to the right of your Pokémon, instead of the green pill that sat on big Pokémon's heads. It's drawn behind every Pokémon, so it never covers one.
- **Clearer need bars:** FOOD, JOY, ENE and HYG are white with a dark outline, so they read on the sky, the sand, every fill colour and the dark places.
- **The Repel:** 10 minutes of mini games earn one, from 20. Time already played carries over.
- **Hall of Fame:** beating the Legend shows a proper painting: a sunset sky with rays over the tower's battlements, a gold frame with the eight floors' crests, your team on a red carpet, confetti and a gleam.
- **Medals earned once:** saves from before 2.1.0 lost their care medals to each new Pokémon. The ones the save can prove (the 7-day streak, and Lv.10/25/50 once a Pokémon reached 100) come back quietly, so they aren't won a second time.
- **Knomi auto-update:** a new version now installs itself from any page left dimmed (not in a game, a battle or a question), from 7 am to 8 pm, or 10 am to 6 pm while your Pokémon sleeps. Before, it waited for the home screen with the Pokémon awake, which could take days. Knomis on 2.1.0 need this one update by hand: **Settings**, then **Check for update**.

## [2.1.0] - 2026-11-11

- **Knomi Tower:** a new islet at the end of Travel's pier, with a tower of eight type floors and the Legend at the top, then Mewtwo. Climb with your Pokémon and two Pokédex friends, HP carrying over from fight to fight. Every fight fills the balls' bars, and beating the Legend earns a Master Ball every time, plus the Tower Master badge and a Hall of Fame the first time. Also: a floor guide, Strong/Weak picks worked out from the fight itself, a tip after a lost climb, friends who cheer (+5% HP per lost climb, up to +15%), and three challenges once it's beaten. Travel gets a second page: the map slides out along the pier to the tower.
- **Both balls' bars after a battle:** at the end of a battle, the Ultra Ball's and the Master Ball's bars come up together in a panel in the middle of the screen, and this battle's step fills in on each, its number turning green. Before, only the Ultra Ball's bar showed, along the bottom. When a battle earns a ball, its bar fills up first, then the ball's moment.
- **Pages slide:** turning a page in a menu, with the side buttons or a swipe, now slides the old page out and the new one in from that side, instead of swapping them at once: the card, Settings, the Pokédex grid and its entries, a zone's grid and entries, the trophy shelves and medal cards, a buddy's pages, the trade grid, the Wi-Fi list and the time zones. The room behind stays still and only the board, panel or grid moves; the side buttons, the page line and the X stay put. On the Knomi the new page is drawn once and the slide just moves the two pictures, so it runs faster than the menus usually redraw.
- **Progress page tidied:** on the card's Progress page, the evolution lines sit closer under the level's bar, without the big gap.
- **Days counted by the calendar:** a goodbye's "Thank you for N days" and the card's age now count the calendar days since your Pokémon came, both ends included. Before, they were its minutes lived divided by a day's, which could come out a day or more short. A Pokémon from before this update gets its first day worked out from its age.
- **Care medals are earned once:** the medals for raising a Pokémon (levels 10, 25 and 50, its favourite berry, a 7-day streak, full bond, its final form and staying fit) are now kept for good, like the trainer's medals, instead of starting over with each new Pokémon and being earned again.
- **Choosing your next Pokémon looks like the Pokédex:** the grid sits where the Pokédex's does, with its page line and side buttons in the same places, and shiny forms move on it as they do in the Pokédex.
- **Magikarp sleeps on the ground:** asleep on its side, it stood on the tip of the fin hanging under it and seemed to hover; it now lies on its body.

## [2.0.7] - 2026-11-11

- **The moon and the sun out of the way:** in a battle the moon (and the sun by day) sits higher and a little left, over the wild Pokémon instead of behind it, where it looked like part of the sprite. Wild Encounter's sun, which hid under the wild Pokémon's name, moved up there too.
- **The battle pads float on earth:** each pad your Pokémon and the wild one stand on now has a chunk of earth under it, a floating island: dirt under the grass, packed sand on the Beach, rock in the Cave and at the Mansion.
- **The pads hover:** both pads bob gently, each in its own time, with the Pokémon riding them, and yours casts a shadow on the ground below, smaller as it rises.

## [2.0.6] - 2026-11-11

- **Your Pokémon faces its foe:** in a battle your Pokémon is seen from behind, facing the wild one up to its right, as in the Game Boy games: standing, attacking and taking a hit. Every Pokémon's sprites now have these back views (a few without them still face you).

## [2.0.5] - 2026-11-10

- **The backpack is in the middle:** the icons along the bottom are now the Game Boy, the map, the **backpack** (in the middle, where your thumb is), the moon and the bath. The backpack is the one you tap most, so it's no longer out at the edge.

## [2.0.4] - 2026-11-10

- **About page:** the last page of **Settings** has the 3D Print SOS logo in pixel art, spinning like a gold coin: it spins when the page opens and whenever you tap it, and a gold gleam crosses it now and then. Under it are the version, "Made by 3DPrintSOS - Fedor", and **GitHub** and **YouTube** buttons. On Mac, Windows and the web they open in your browser; on the Knomi they show a QR code to scan with your phone.
- **Settings tidied:** the first page has the time, then a row each for **Sound** (a switch) and **Language** (its own name; tap for the next), and **Start Over** under them. On the Knomi, your time zone is the button under the time, and Wi-Fi and updates are the next page. The version moved to About.

## [2.0.3] - 2026-11-10

- **Choose a ball, then Throw:** on the catch screen, a tap on a ball chooses it, in a gold frame, and the **Throw** button above the balls throws it. The button is in the ball's colour and says its name (Throw Poké Ball in red, Ultra Ball in yellow, Master Ball in purple), so a Master Ball can't go by accident. Each catch starts on the Poké Ball; with only Poké Balls, the button is ready and a tap on the ball throws too. The hint is up in the sky now.
- **Throw with the keyboard:** on Mac, Windows and the web, the left and right arrows choose a ball, Space or the up arrow throws it, and once it's in the air the left and right arrows steer it.
- **No swiping out of a battle:** a swipe up no longer closes a battle or a catch, so a failed run can't be undone by swiping away.

## [2.0.2] - 2026-11-10

- **Beach Pokémon stand on the sand:** at home on the Beach, the sand now comes up as far as the other homes' grass. Before, a Pokémon stood on the very edge of the sand with the top of its shadow on the sea, so a big one like Blastoise looked like it was hovering when it stepped.
- **Blastoise sleeps on the ground:** asleep, it sits back with a foot stretched toward you, and it used to stand on that foot with its body in the air (over the sea, on the Beach). It sits on its body now.
- **The Repel bar opens the Repel's page:** at the end of a mini game, tap the Repel bar under **Play Again!** to see the Repel's page on your Pokémon's card: what it does, how many you hold and how far along the next one is.
- **Who's That? buttons are all one width:** the three names are as wide as the bottom one, in Who's That? and in Who's That? Showdown.
- **Wild Encounter brings you back to Knomi Island:** when a Wild Encounter ends, whether you run, win, catch it or it gets away, you're back on the island, ready for the next one, the way a zone's Search brings you back to the zone. Before, it went home every time, which made hunting for shinies slow. The physical button's battle (Space on a keyboard) still ends at home.
- **Check for Updates asks again:** on Mac and Windows, **Update to Version…** in the menu now checks GitHub again before offering, so it offers the newest version. Before, it could offer the one it had found earlier, even after a newer one came out. Offline, it still offers the one it found.

## [2.0.1] - 2026-11-10

- **The hold menu is the way around:** no more swipes on the home screen. Hold your Pokémon for the ring of Settings, Medals, Stats and the Pokédex, which leaves room for more there. Swipes still turn pages inside them, and still quit a game.
- **Searching a zone finds what you're missing:** a Search now leans toward the Pokémon you haven't caught there, rare ones too (less often), the way a Wild Encounter does. Before, a missing rare like Jynx at the Beach turned up only about once in 60 Searches; when it's the last one there, now it's about one in 3 or 4.
- **Updates arrive sooner:** the Knomi, Mac and Windows apps look for a new version every hour instead of once a day, and on a Mac or PC the hours it sleeps count, so a version out overnight is there by morning. Installing still waits until nobody is using the game.

## [2.0] - 2026-11-10

A new look for every screen, on the Knomi, Mac, Windows and the web. Your Pokémon, Pokédex and medals carry over.

- **A world that walks with you:** your Pokémon walks toward you while its home slides by, in five hand-drawn zones (Field, Forest, Beach, Cave and Mansion), the ones outdoors at day, dusk and night.
- **Choose your starter:** Bulbasaur, Charmander, Squirtle and Pikachu walk up to meet you. Once a Pokémon has been offered its goodbye, you choose your next from any first form in your Pokédex, shinies included, and the old one walks off over the hill.
- **Items:** an **Ultra Ball** every 25 battles fought to the end (it triples your catch chance), a **Master Ball** every 100 (it always catches) and a **Repel** every 20 minutes of mini games (weaker wild Pokémon stay away for 3 minutes). Each has its own page on the card.
- **Catching:** the balls you hold sit in a row; tap one to throw it. With a Master and an Ultra Ball, the Poké Ball sits in the middle. A ball that hits drops to the ground before the count.
- **The backpack:** berries, candy and Repels on a curved band that slides up out of the bag, its tail pointing into it, spaced out so each is easy to tap; a berry drops onto your Pokémon and it hops. It stays open until you close it.
- **Hover:** on a computer and the web, what's under the mouse lifts a little, with its shadow under it. (No more blue outline.)
- **Smooth on big screens:** on a computer and the web, the need bars, their labels and the icons' and backpack's bands have smooth edges.
- **Hold it for a menu:** hold your finger on your Pokémon for a ring of Settings, Medals, Stats and the Pokédex, with big icons. It stays open until you choose or tap away.
- **Nothing closes on its own:** menus and questions you open stay until you answer or close them: the backpack, the hold menu, release, evolve, goodbye, and a finished trade.
- **Menus:** every menu sits in your Pokémon's bedroom; the card's pages share one layout; "Page 2 of 7" in place of dots.
- **The Pokédex:** each entry turns round to show its Pokémon from every side.
- **Knomi Island:** Travel is a round island with the five zones, its sea, pines and Mansion windows moving.
- **The games:** **Play Again!** at every game's end, and new stairs in PokeDungeon.
- **The games, on a Game Boy:** the mini games sit on a Game Boy's green screen as cartridges in the colours the games came in, and the screen opens at once.
- **Bigger home icons:** easier to tap on the Knomi, with the games as a little grey Game Boy, outlined like the backpack's foods, and a little space between each. Your Pokémon and its world sit higher, so the backpack's foods never cover it. Poops land anywhere around your Pokémon.
- **Pokédex: one entry to the next:** arrows on every entry step through the Pokédex, or a zone's list.
- **Crisper on the Knomi:** round buttons with a dark ring, text and keyboard letters in sizes that land on whole pixels, and Pokédex entries in capitals as on the Game Boy.
- **The trophy room:** all 25 medals as things in one room, a gleam sweeping over the ones you've won. Tap a part of the room for a closer look at that group, every trophy with its name under it, and tap a trophy for its card. Each is drawn in the same pixel-art style as the Pokémon and the food: zone badges in a case, Poké, Great, Ultra and Master Ball statues, a golden Pikachu under glass, bronze, silver and gold cups, photos of your buddies, and rosettes marked with what they're for.
- **Who's That? counts down:** ten seconds for each silhouette, alone or in a Showdown; out of time counts as wrong, and the answer shows.
- **Every Pokémon on its feet:** each one stands and walks on the ground instead of floating over its shadow (Venusaur and Ivysaur on their legs, their heads hanging in front, awake or asleep; Diglett and Dugtrio down in their mounds), and big ones like Snorlax, Lapras and Dragonite come out bigger.
- **The hills in order:** the Forest's big pines and the Mansion's fence and graves stand behind the hill your Pokémon walks on, not over it.
- **Evolving:** while your Pokémon evolves it still goes by its own name, and by the new one once it has.
- **And more:** a new evolution scene, counts in the middle of their circles, more lines under your Pokémon's name, a new click sound, **ERASE EVERYTHING** asks twice, and while your Pokémon sleeps only the home screen dims.
- **Buddies on the hill:** buddies and visitors stand on the hill's curve, lower toward the sides of the screen, instead of in the air.
- **More memory for buddies over the internet:** sprites keep their colours and animations in the Knomi's large memory, leaving more of its small fast memory for Wi-Fi and the buddy relay.
- **The save** has a name of its own: an older save is copied over on the first start, and left as it was.

## [1.51] - 2026-11-06

- **Home screen:** your Pokémon's level now sits small above its name, and the name is bolder, like on a Pokédex entry. In Japanese and Korean the name is a size bigger than the level.

## [1.50] - 2026-11-06

- **Auto-update:** a new version can now go in by itself, with nobody having to tap anything. It's on unless you turn it off: on the Knomi with the **Auto-update** switch on the settings page (swipe down, then left), on Mac and Windows with **Update Automatically** in the menu, and on the web with the **Auto-update** button under the game. It only updates while nobody is using it: the home screen showing, nothing being played with a buddy, and no touch for a minute. The Knomi also waits for daytime with your Pokémon awake, so the restart doesn't light up a dark room. Your Pokémon is kept, as with any update. With it off, they ask first, as before.

## [1.49] - 2026-11-06

- **How to play, with a buddy too:** Poké Ball Volley, Who's That? Showdown and PikaSurf open under the same card as the other games. Each of you presses **Ready, GO!** (or swipes the card away), and the game starts when you both have; until then it says it's waiting. A buddy on an older version starts as before.
- **Poké Ball Volley on green:** the court is a deep green now instead of blue, and its tile on Play together shows the same court. The directions written on the court are gone: the card has them.

## [1.48] - 2026-11-06

- **PikaSurf with a buddy:** Play together has PikaSurf now. You both surf the same course at the same time, each on your own screen, with your buddy's Pokémon riding alongside yours. Whoever lasts longer wins. Crash first and it says you lose, then waits for your buddy to finish; when you're both out, it shows both times and goes back to Play together.
- **Play together tiles:** Poké Ball Volley (on a green court), Who's That? Showdown and PikaSurf are app tiles, like the Games menu.
- **Messages come first:** a new medal, the **EVOLVE!** button and "… wants to tell you" now dim the rest of the screen, and a tap can't reach anything behind them. Tap the message to open it, or tap off it to put it away (the medal is kept; evolving is offered again later; the goodbye as "stay together").
- **The visitor:** tap it to see its stats. It no longer leaves when your Pokémon goes to sleep: once it's here, it stays its hour.
- **PikaSurf:** the rocks are a little bigger, so two side by side leave no gap to sit in: the way through is always an open lane.

## [1.47] - 2026-11-06

- **PikaSurf, a new mini game:** your Pokémon surfs down the screen on a board while the water rushes up, and rocks come at you in three lanes. Tilt, drag your Pokémon or use the arrow keys to dodge them. Pikachu surfs alongside on his own board and never hits one, until he's just faster than you and pulls ahead out of sight. It speeds up like PokeRun, and one rock ends the run. It trains speed and keeps a record, like the other games.
- **How to play:** when a mini game opens, a white card drops in over it, the game waiting dimmed behind, with the ways to move and what the game is about. Press the green **Ready, GO!** or swipe the card away, and the game starts. On the Knomi the cards list tilting and touch; on Mac, Windows and the web they add the arrow keys.
- **App tiles:** the games and the Travel zones are now rounded tiles, framed in white and each one's own colour, with a soft shadow. The games sit on a grid like Travel's, two on top and three below, and a long name takes two lines (Poke / Dungeon).
- **Back to the games:** when a game ends, you're back on the Games menu to pick the next one, not on the main screen.
- **After a win,** once attack training is maxed the battle just ends: no more "maxed" line.
- **The rubber duck** in the bath sits right beside your Pokémon, on the side toward the middle of the screen, and moves with it.
- **Medals explain themselves:** tap any medal to see how to earn it, whether you have it yet, and a ✕ to go back.
- **Who's That? has 10 silhouettes** instead of 5, and the same Pokémon never comes up twice in a game. A perfect game gives up to +33 joy.
- **Berry Drop:** Tilt Catch is now called Berry Drop. Besides tilting and the arrow keys, a finger (or the mouse) held on the screen now leads your Pokémon to it.
- **Evolution stats:** a new page, [Evolution stats](docs/EVOLUTION.md), lists every evolution line with each form's HP, ATK, DEF and SPD and what evolving adds, for all 151 Pokémon. The README's How to play section links to it.

## [1.46] - 2026-11-06

- **Time zones on the Knomi:** swipe down and tap the city under **Time zone**. Each city shows its own time, so pick the one that matches your clock; summer time changes by itself. Knomis start on New York, as before.
- **The clock sets itself:** on Wi-Fi the Knomi's time screen just shows the time (**Set by Wi-Fi**). Without Wi-Fi you still set it by hand, and a time earlier than the one shown now means the next morning, so a Knomi unplugged overnight catches up in one go. Mac, Windows and the web follow the computer's clock and time zone, and their time screen only shows it.
- **Changing the clock doesn't pay:** the game counts its own minutes and only takes time away from a clock nobody can set: network time on the Knomi, and on Mac, Windows and the web a time server plus the computer's own sleep-proof clock. Setting the clock forward no longer levels your Pokémon up, and a new day (candies, the visitor, the streak) needs 12 hours of play since the last one began, so setting the time to 11:59 PM doesn't hand out candies. The day never goes back either: when the real time returns, nothing is lost and the streak carries on.
- **The big clock** is centred whatever the hour, and looks the same in Japanese and Korean.
- **New Sleep and Bath icons:** the moon on the home screen now drifts off with a blue zZ instead of sparkles, and bath is a drop of water instead of a bubble. Giving a bath matches: little drops shower down on your Pokémon and splash around it while soap bubbles foam up and a rubber duck sits beside it, before it sparkles clean.

## [1.45] - 2026-11-05

- **A map for battles:** the middle icon on the home screen is now a folded region map instead of a Poké Ball, and the screen it opens is called **Travel**: the zones are places to travel to and hunt.
- **Party Boost:** with company, energy now drains a quarter slower (it was half).
- **The Mac and Windows apps update themselves:** from PokeMacGochi 1.30 and PokeWinGochi 1.13 on, a new version installs from inside the app, like the Knomi's: it downloads, checks the update's signature, and reopens on the new version with your pet as it was. This version still has to be downloaded by hand once.
- **Zones are a real hunt:** each zone's Pokémon are common, rare or legendary. Common ones turn up all the time; rare ones (and what they evolve into) about a third as often; and the legendary can appear on any Search, not just after the rest, but only about once in a hundred. Searches no longer steer you to what you're missing, except a little toward common ones, so filling a zone takes several times longer. [How it works](docs/HOW_IT_WORKS.md#zones) lists each zone's rare ones.

## [1.44] - 2026-11-05

- **Your bag:** the first icon on the home screen is now a green backpack with an orange pocket. It opens your berries and candy, and will hold other items later.
- **Wild Encounter:** Random Battle is now Wild Encounter, the last circle on the Battle screen. Its window shows your Pokémon's home, and the wild Pokémon is met right there, in the same scene as the main screen, by day or night.
- **Games menu:** brighter windows onto each game, ringed in its own colour, with more going on: berries falling, a Who's That? burst, a leap over a rock and a startled Zubat. The title reads Games, and the windows are centred between it and the ✕, as on the Battle screen.
- **Page arrows:** round arrow buttons at the sides of the Pokédex and of each zone's list turn the page, as well as swiping. There's none before the first page or after the last.
- **Screens stay open:** the Games menu, the Battle screen, a zone's list and a wild battle no longer close by themselves when left alone. A battle with a buddy still ends after a minute, since they're waiting.
- **Moves chart:** [Moves](docs/MOVES.md) shows each move's power, so you can see when a Pokémon learns its strongest move before or after evolving.

## [1.43] - 2026-11-05

- **Sharper on the Knomi:** the Knomi shows the game's 466-pixel picture on its 240-pixel screen. Each screen pixel now comes from a fixed pair of picture pixels (they used to drift by one every 16), and the Pokémon, icons and text are drawn on even pixels so they land whole: no more blurred bands. The Pokédex thumbnails are cropped to the Pokémon, so tall ones like Charmeleon are no longer shrunk by dropping rows, and the web version scales the screen smoothly when it's shown smaller than its own size.
- **The Knomi stays dim asleep:** turning the light off could send the screen to full brightness when the backlight chip had lost count of its level (after an update, for example). Every brightness change now starts the chip from a known level.
- **Games menu:** a round window onto each game, as on the Battle screen, with your own Pokémon in it: the woods of Tilt Catch, a Who's That? silhouette, the PokeRun trail and a PokeDungeon room. They follow day and night.
- **Battle screen:** the zones in two rows of three, with Random Battle last as a round button whose window is a pie of all five zones.
- **Pokédex:** the Pokémon a little smaller and crisper; three small gold stars under a Pokémon with a 3 ★ form, instead of the gold outline; and no thin black ring around the edge of the Pokédex or any other menu.
- **Winning a battle** says "Pikachu fainted..." (the wild one's name) instead of "YOU WON!".

## [1.42] - 2026-11-05

- **Every Pokémon runs its own way:** after a battle, the wild Pokémon's run in front of the Poké Ball follows its speed. A Slowpoke ambles there and back in about 6 seconds, a Pikachu in 4½, an Electrode darts across in under 3. Each one also speeds up and slows down a little, never the same twice, and the quick ones sometimes turn back halfway.
- **A bigger Pokédex:** the Pokédex and each zone's list are now 3 × 3 grids with the Pokémon about twice as big. The number caught sits small over the centred title, and "Page 1 of 17" replaces the dots.
- **Shinies move:** a shiny you have moves in the grid with its sparkles, as on its own page.
- **Gold for 3 ★:** a Pokémon with a 3 ★ form, regular or shiny, has a gold outline around it in the grids.
- **Pokédex pages:** the number sits small over the name, which is bigger and bolder. Tap the Pokémon to give it a pat: it hops and a heart pops up, just for fun.

## [1.41] - 2026-11-05

- **Pokédex stars:** every form in the Pokédex has 1–3 ★, its genes kept simple (regular and shiny apart). Every wild win can now be caught, even a Pokémon you have, and after the ball holds, a screen of its own shows the Pokémon and its stars until you tap its ✕: a new form joins, a better one replaces your weaker one ("New best!"), and one that isn't better goes back to the wild. Stars show on each Pokédex page (where the sprites are now bigger), in trades and when you choose your next Pokémon, and a 3★ form gives you a 3★ Pokémon. Your Pokédex is kept as it is: each form you already have gets its stars once, the one you're raising from its own genes.
- **Five icons on the home screen:** berries, a new handheld for the mini games, the Poké Ball for battles, the moon and the bath, evenly spaced along the bottom. The Poké Ball goes straight to the zones on every device, and Back from the zones goes home. The Games menu is just the four mini games, in the same order everywhere: Tilt Catch, Who's That?, PokeRun, PokeDungeon. The bars and the food picker sit a little higher to make room.
- **Medal banners show up again:** a medal or streak earned away from the home screen (in a battle, a mini game, the Pokédex) used to time out unseen. The banner now waits and slides down when you're back home.
- **Mansion:** the little ghost at the right of its picture is gone.
- **Screenshots:** every one in the docs is now cropped round, like the screen.

## [1.40] - 2026-11-04

- **Random Battle:** a teal button under the zones in Games > Battle meets a wild Pokémon from anywhere, like the Knomi's physical button. The Mac, Windows and web versions have no button, so this is their way to a random battle (Space on a keyboard still works too).
- **PokeRun's obstacles as pixel art:** rocks, bushes, logs, stumps and mushrooms are now drawn like the Pokémon and the home icons, with a thin black outline, and each one's hit box is the size of its art.
- **Tilt Catch in the woods:** two tall trees frame the screen with berries growing in their leaves and vines hanging down, a treeline behind, and darker colors at night.
- **Volleyball court:** Poké Ball Volley is played on a court seen from above, with side lines, an attack line and the net along the top where the ball crosses to your buddy. Your Pokémon has a shadow on the court, and the Poké Ball spins slowly as it flies.

## [1.39] - 2026-11-04

- **Your next Pokémon is a first form:** after a goodbye or letting one go, the Pokédex grid you choose from shows only first forms, since the new one starts from the beginning: Pikachu, not Raichu.
- **Pick a shiny:** a shiny in your Pokédex is its own square with sparkles there, and picking it gives you a shiny for sure. A regular one still has its 1 in 4 chance.
- **Levels stop at 100:** past that a Pokémon would be too strong to battle, so it stays at 100; one that is already older comes back to 100 and stays. The progress page shows a full bar and MAX.
- **Level 100 medals:** a new page of achievements for raising 3, 5 and 10 Pokémon to level 100. Each Pokémon counts once, the one you have now too when it's already there.
- **Poké Ball Volley:** your Pokémon runs left and right as you move it and faces you when it stands still, on the ground instead of just above it.
- **PokeRun:** fallen logs, tree stumps and big mushrooms join the rocks and bushes.
- **PokeDungeon:** the berries are the Razz, Oran and Pinap Berries from the food menu.
- **Keep form, then evolve later:** choosing Keep hides the Evolve button for an hour, then it comes back. Before, it waited for the next level, which never comes at level 100. A new Pokémon also no longer inherits the last one's Keep.
- **Medals arrive in style:** a new medal drops in from the top on a red and blue ribbon, a gold medal with a star over the banner, settles with a little bounce and sparkles. Tap it to open your achievements at its page and see it in green; the tap no longer goes through to your Pokémon. A streak milestone drops in the same way, with a flame.
- **A new photo:** the Knomi in its Poké Ball case running the latest game now opens the README and the PokeWebGochi page's Knomi section.
- **[Moves chart](docs/MOVES.md):** every Pokémon's moves and the level it learns each one, with when it evolves. It's generated from the game's own move data, so it always matches.
- **Moves explained:** the README, How it works and the PokeWebGochi page say how the two battle moves are picked and when new ones are learned.

## [1.38] - 2026-11-04

- **Tilt Catch keeps speeding up:** the berries stopped getting faster after 40 catches, so with arrow keys a game could go on forever. Now they keep speeding up, slowly, with no limit, until your Pokémon can't get under them in time. Your record stays.
- **Real berries in Tilt Catch:** the falling berries are the Razz, Oran and Pinap Berries from the food menu, a random one each time, slowly turning as they fall.
- **Live players:** PokeWebGochi shows how many are playing right now (Knomis, apps and browser tabs together) next to its buttons, and the READMEs show it as a badge.
- **PokeMacGochi runs on older macOS** (PokeMacGochi 1.22): it opens on macOS 12 Monterey and newer, including Sequoia. It only opened on the latest macOS before, because it was built for the Mac that built it.

## [1.37] - 2026-11-04

- **A livelier Poké Ball:** a thrown ball spins all the way to the Pokémon, and during the count to 3 it tips over to one side on each count, as if the Pokémon inside is trying to get out. A red number on the Poké Ball shows how many you have left, like the one on the candy.

## [1.36] - 2026-11-04

- **The wild Pokémon runs for it:** after the battle, while you throw Poké Balls, it runs back and forth across the field in its walking animation, facing the way it goes, with a shadow and a little dust behind it, instead of sliding along the horizon. The rings run with it and the ball lands on the field; how to aim and the odds are the same.
- **Tilt and controllers on Windows** (PokeWinGochi 1.3): a controller's left stick tilts smoothly and walks in PokeDungeon with the D-pad, and a motion sensor that Windows knows about tilts the game like a phone (**Tilt with the Device** in the menu turns it off). On a ROG Ally, mapping the gyro to the left joystick in Armoury Crate makes tilting the Ally tilt the game.
- **Vibration on Windows** (PokeWinGochi 1.2): PokeWinGochi buzzes with the game's sound effects on a controller that can rumble: the built-in one of a handheld PC like the ROG Ally, or an Xbox controller. **Vibration** in its menu turns it off.

## [1.35] - 2026-11-04

- **Back out of a trade any time:** the screen where you pick a Pokémon to give now shows an ✕ (it worked before, but you couldn't see it), and so does waiting for your buddy after you've picked or confirmed. Backing out leaves both Pokédexes as they were.
- **Defense training is fairer:** good care now adds +1 every 6 hours instead of 12, hours asleep count, a need can dip under 40 for up to 15 minutes before the count starts over, and the count is saved, so a restart or an update no longer wipes it.
- **How many are playing:** the buddy relay's [`/stats`](https://pokeknomigochi-relay.fedor-dd0.workers.dev/stats) shows how many Knomis, apps and browser tabs are connected right now, as one number.

## [1.34] - 2026-11-04

- **PokeWinGochi, the game on Windows:** the same round window as the Mac app, for Windows 10 and 11, in one `.exe` with nothing to install. It meets Knomis, Macs and browsers as buddies, lives in the taskbar's notification area, and checks for its own updates.
- **Running can fail:** 1 run in 20 from a wild battle fails. The RUN button turns red and says "Couldn't get away!" for the rest of that fight. A battle with a buddy can always be left.
- **Shinies are rarer:** about 1 wild Pokémon in 100 is shiny now, instead of 1 in 50.

## [1.33] - 2026-11-03

- **Vibration in the browser on Android:** PokeWebGochi buzzes softly with taps, meals, medals, catches and the other sound effects, even with the sound muted. A **Vibration** button under the screen turns it off; it only shows on phones whose browser can vibrate (iPhones can't).
- **No more "Zz" next to the moon** while your Pokémon sleeps: the "Zzz..." under its name already says so.

## [1.32] - 2026-11-03

- **Poké Ball Volley** uses the new Poké Ball from the home screen.
- **The Poké Ball has a round button**, like the real one: a thick black ring around a white center, instead of a square. It's the same ball on the home screen, in catches and in Poké Ball Volley.

## [1.31] - 2026-11-03

- **Wi-Fi updates work with buddies around:** the update check and install failed ("Update failed") while the Knomi was connected to the buddy relay, because two secure connections at once don't fit in its memory. The update now closes the relay first and reconnects it afterwards. Knomis on 1.30 or older need one USB install from the web installer to get this fix.
- **"... wants to tell you" only once:** after you choose to stay together, the goodbye isn't offered again by itself (it used to come back daily and after every restart). A note says how to bring it back: hold your finger on your Pokémon.
- **A bigger ✕:** the close button is a little larger and much easier to hit, especially just beside and below it at the bottom of the round screen.
- **Lag report:** the Knomi logs any pass of its loop longer than 150 ms over USB, with how much went to the network and to drawing, and the slowest in its 5-minute health line.

## [1.30] - 2026-11-03

- **Friends' stats:** on Party Boost, tap a friend to see its stats first: level, HP, ATK, DEF and SPD, and a buddy's Pokédex count. Swipe to its Battle, Trade and Play menu, and the ✕ goes back to Party Boost. The visitor has a stats page too, with its minutes left. Tapping a buddy's Pokémon on the main screen still opens its menu first, with its stats a swipe away. Buddies now send their stats; one on an older version shows "?".
- **Candy refills energy** to full, as well as food and joy.
- **The visitor brings a candy:** a third one on the day it visits ("PIDGEY brought a candy!"), shown on its stats page.
- **Candies left:** a red badge on the food menu's candy says how many are left today.

## [1.29] - 2026-11-03

- **Party Boost:** while a buddy or the daily visitor is around, energy drains half as fast and your Pokémon has +2 ATK, DEF and SPD in wild battles and PokeDungeon. It's the same however many friends are around. The green button at the top now says **PARTY BOOST +2**. Tap it for who's here and what you get, and tap a buddy there for its menu. The Battle Stats page shows the +2.
- **The daily visitor stays an hour,** standing in the row with any buddies. It steps out while yours sleeps and comes back the same day, and remembers its time across restarts. Wild battles are no longer blocked while it visits.

## [1.28] - 2026-11-03

- **Swipes over buddies:** a swipe that starts or ends on a buddy (or its name at the top) stays a swipe, so the card, the Pokédex, the achievements and the clock open as they should. A buddy's name box only shows when your finger rests on it, and a tap still opens its menu.
- **PokeWebGochi:** with the mouse over it, the Poké Ball ring grows to twice its width, like the Mac app's. A change to the page alone now also counts as a new version, so an open tab offers it.

## [1.27] - 2026-11-03

- **Training page:** the card has a new page after the stats, showing ATK, DEF and SPD training (0–100) at full size, with **MAX** when it's full and what trains each one: winning battles trains attack, every 12 hours in a row of good care trains defense, and mini games train speed. Weight has a row too: food adds it, play burns it.
- **Battle Stats:** the stats page is now called Battle Stats.
- **Clearer wins:** a won battle says "ATK TRAINING +6", or "ATK TRAINING MAXED" once there's nothing left to train.
- The README and How it works list what trains each stat.

## [1.26] - 2026-11-03

- **A close button everywhere:** a round gray ✕ at the bottom of every menu and screen closes it: the games menu, the card, the Pokédex, the zones, the clock and settings, the buddy menu, Play together, the choice of your next Pokémon and trades. It replaces "tap: back", "swipe up to go back" and the Back buttons. Swipes still work, and games in play still quit with a swipe up.
- **Achievements get their own screen:** swipe from right to left on the home screen. Every medal, at most 6 to a page in a 2×3 grid so none is cut off, earned ones green with a white check mark.
- **Swipes:** from left to right opens the Pokédex, from right to left the achievements, up the card (now profile, stats and progress) and down the clock.
- **Battle Wins:** the stats page says "Battle Wins", higher up and with a trophy.
- **Caught!** The Poké Ball bursts with light when a catch holds.

## [1.25] - 2026-11-03

- **New look for the home screen:** the four buttons are bigger pixel-art icons without boxes: a Razz Berry, a Poké Ball, a crescent moon and a bubble.
- **New food:** the berries are now a Razz, an Oran and a Pinap Berry, with a new wrapped candy. Each Pokémon still loves the same one as before, and its card now shows that berry's icon once you've found it.
- **Catch rings:** while you aim, rings show around the Pokémon. Land the ball in the small green circle and it always holds, in the bold ring three times in four, in the faint outer ring one time in four. The catch uses the home screen's Poké Ball.
- **Attack effects:** every move shows a little of its type: flames, splashing water, leaves, sparks, ice crystals, bubbles, mind rings, pebbles, gusts or an impact burst.
- **A lost battle earns nothing:** no training and no bond, but your Pokémon is still tired out.
- **Renaming is easy to find:** a pencil sits beside the name on the card, and the name is centered above the Pokémon.
- **Zone Pokédex:** says "Swipe up to go back" at the bottom.
- **Mac:** the ring grows when the mouse is over the window, and only the ring moves it: the whole screen is for touching. Over the screen the mouse is a pointing finger that presses when you click. The app icon is now Gengar.
- **Mac and web:** all four arrow keys walk in PokeDungeon. In the browser, too, the mouse is a finger.

## [1.24] - 2026-11-03

- **Shiny Pokémon in the wild:** about 1 wild battle in 50 brings a shiny, in its official shiny colors with gold sparkles twinkling around it. The battle opens with "Shiny ...!". Beat it and you get Poké Balls even if you already have the regular one.
- **Sparkles:** every shiny twinkles: your own, a buddy's, a visitor, a wild one, and in the Pokédex.
- **Both forms in the Pokédex:** the regular and the shiny form of a species are kept apart. A square with the shiny gets a gold sparkle (and shows the shiny if that's the only one you have), and an entry with both shows them side by side.
- **Trade shinies:** the trade grid shows each form you have as its own square, so a shiny can be traded on its own and the regular one stays. Only the exact form you're raising can't be traded.
- **Zone medals:** a medal for each zone you complete, legendary included: Forest, Beach, Cave, Mansion and Field. They have their own Zones page on the card.
- Every one of the 151 can be caught in the zones; a test now makes sure it stays that way.
- Both players need this version to trade shinies.

## [1.23] - 2026-11-03

- **Poké Ball Volley:** a second game under **Play** with a buddy. Each screen is your half of the court, your Pokémon is the paddle, and a ball over the top of your screen drops in at the top of your buddy's. Tilt or drag to move. Every shot curves, more off the edge of your Pokémon, so standing in the middle doesn't win. The ball speeds up slowly the longer it stays in the air, so a match to 3 points lasts about a minute. Same rewards as Showdown, and it counts for the **Playmate** medal.
- **Who's That? Showdown** now has 10 questions instead of 5.
- **Trades cost a Pokémon:** the one you give is gone from your Pokédex. Your own partner can't be traded, and with only one Pokémon, Trade is greyed out.
- **The catch takes three shakes:** after a hit, the ball rocks three times with a tone and a count to 3. Your Pokémon has a 75% chance to stay in; if it breaks out, it runs away ("... got away!").
- **Buddies while your Pokémon sleeps** stand on both sides again, instead of piling up on the right.
- A buddy's invite to play no longer says it wants to trade.
- Both players need this version for the new games and rules.

## [1.22] - 2026-11-02

- **Play with a buddy:** the buddy menu now has **Play**, next to Battle and Trade, with games only buddies can play together. The first is **Who's That? Showdown**: the same silhouette on both screens at once, the first to tap the right name gets the point, a wrong tap is out for the round, best of 5. Both get joy and bond, the winner a bit more, and the new **Playmate** trainer medal. Both players need this version.

## [1.21] - 2026-11-02

- **Yours stands out:** whenever buddies or a daily visitor are on screen, your Pokémon stands in the middle and a size bigger than everyone else, even next to buddies of the same species. Buddies and visitors stand at the sides.

## [1.20] - 2026-11-02

- **PokeWebGochi:** the game in any browser at https://pokewebgochi.3dprintsos.com, the Knomi screen centered on a black page. It saves in the browser by itself, with **Export save** and **Import save** for backups, plays in one tab at a time, has Small, Medium and Large sizes, and uses a phone's own tilt. It updates itself: a tab left open offers the new version.
- **Buddies through the relay:** browsers can't send the Knomi's local Wi-Fi messages, so a small relay on Cloudflare passes the same messages between devices on the same home network. Knomis and PokeMacGochi join it too, so everything meets everything. It stores nothing, and a device that is alone sends nothing.

## [1.19.1] - 2026-11-02

- The first version delivered over Wi-Fi: no other changes.

## [1.19] - 2026-11-02

- **Buddy parties:** up to 4 buddies (Knomis and PokeMacGochis in any mix) show up at once. With two or more, everyone stands in a row, smaller; tap one to battle or trade with it, and swipe in the buddy menu to switch. New trainer medals: **First buddy** and **Party of 5**.
- **Updates over Wi-Fi (Knomi):** the settings page has a **Check for update** button, and the Knomi also checks once a day while the screen is dimmed. Updates download from the web installer's site into the spare firmware slot, along with the sprites when they changed. The save is never touched, and a new version that fails to start rolls back.
- **Update check (PokeMacGochi):** the Mac app looks for a new version at launch and once a day, tells you once, and has **Check for Updates** in its menu.
- **Public:** the repository and the web installer at https://fedorsosnin.github.io/PokeKnomiGochi/ are now public.
- **Weight matters:** every meal adds a little weight and eating while already full adds more, so overfeeding makes your Pokémon chubby and sluggish. It burns off slowly and faster with games and battles. The Fit medal now needs weight 20 or less.
- **Zone Pokédex:** tap a Pokémon in a battle zone's grid to open its full Pokédex entry.
- **Press and slide:** holding a finger on any button, menu row or key shows it large above your finger, the way the Wi-Fi keyboard does. It only fires when you lift, so if you landed on the wrong one you can slide to the right one first. A quick flick still swipes.
- **Trainer medals:** a new card page with medals that stay with you across every Pokémon you raise: find a shiny, register 10, 50, 100 and all 151 in the Pokédex, and raise a Pokémon to level 100.
- **Stats page:** the card's second page is now called Stats instead of Battle.
- **PokeMacGochi:** the window no longer dims when you leave it alone; only a sleeping pet dims it. Its size and place are kept with your save, and opening it a second time says where the running one is.
- **PokeMacGochi:** the same game as a small round window on a Mac desktop, in a Pokéball ring, with arrow keys for tilt and its own save. Build it with `mac/build_app.sh`; see `host/README.md`.
- **Buddies:** other PokeKnomiGochis on the same Wi-Fi show up on your screen, and you can battle them or trade Pokédex entries. The Knomi stays connected to Wi-Fi to make this work.
- **3D-printed case:** a Poké Ball case for the Knomi, with the print file and recommended colors.
- **Auto-rotating screen (Knomi):** turn it any way you like and the screen, touch and tilt follow. It starts ready for your right hand with the cable going off to the left. It holds still during Tilt Catch and when aiming a Poké Ball.
- **12-hour clock:** the clock now shows the time with AM and PM.
- **Joy is earned:** only the first 3 pets each hour add joy, though it still loves every one. Candy is limited to 2 a day and leaves the menu after that.
- **Tilt Catch feeds your Pokémon:** it now gives +5 food and only costs energy.
- **How it works:** new guide with charts of what everything does.
- **Battle zones (Knomi):** Games > Battle opens five zones to hunt in, with progress and silhouettes of what's missing. Filling a zone brings out its legendary. The Games menu now goes Battle, PokeDungeon, PokeRun, Who's That?, Tilt Catch.
- **PokeDungeon:** explore floor after floor with your own Pokémon. Tap to step or fight, find the stairs, and see how deep you get.
- **Shiny odds:** the next Pokémon has a 25% shiny chance after a goodbye or release.
- **Run-away:** the button now asks first, and offers to take care of the Pokémon instead of letting it go.
- **Next Pokémon:** after a goodbye or release, choose your next Pokémon from your Pokédex. A run-away still gives a random common Pokémon.
- **Moves:** every Pokémon fights with its own level-up moves from Red and Blue, instead of one move per type.
- **Catch results:** each throw ends in a large banner, and a missed ball visibly bounces away.
- **Catching:** winning no longer registers a species; lean to steer a thrown Poké Ball at it.
- **Games menu:** Tilt Catch (replaces the ball game), Who's That Pokémon? and PokeRun. Swipe up from the lower half of the screen to quit any game with nothing earned.
- **Knomi web installer:** `web/knomi/` flashes the firmware and sprites from the browser.
- **PokeRun:** tap to jump rocks and bushes in a forest that keeps getting faster; your best time is saved. The tuning lives in `pokerun.h`, with tests.
- **Daily visitor:** a Pokémon drops by to hang out, then says goodbye.
- **Pokédex info:** tap a registered Pokémon for its type, evolution and a fun fact (English only).
- **Knomi settings page:** swipe left on the clock screen; pick a network and type its password on the device.
- **Wild battles replace the training bag:** turn-based, with the Gen-1 damage formula and type
  chart (one type per species). TACKLE from the start, a type move at level 10. Winning trains
  STRENGTH and registers the rival in the Pokédex. The rules live in `battle.h`, with tests.
- **BTT Knomi V2 support** (`BOARD_KNOMI_V2`): 240x240 panel, sprites in flash, NTP clock, BOOT button (tap: battle, hold 1-3 s: screen, hold 10 s: erase the game, after confirming).

## [1.18] - 2026-10-27

Three contributions from **ViezeVingertjes** (PRs #25, #26 and #27), merged together.

### Added

- **Battery percentage from a LiPo discharge curve** (`batcurve.h`). On battery
  the figure comes from a typical single-cell curve over a smoothed voltage, and
  only goes down while discharging, so the charge-inflated voltage right after
  unplugging does not raise it. On USB or while charging the PMU's own gauge is
  still used.
- **Safe power-off.** When the smoothed voltage stays under 3.30 V for 30 s (and
  not in the first 30 s after boot) the pet is saved and the PMU powers off. The
  PMU is also set to cut at 3.1 V as a backstop. Assumes a 4.2 V LiPo/Li-ion
  cell, like the one the board is designed for.
- **Power policy** (`power.h`): the frame rate follows activity (10 fps in use,
  down to 1 fps when the screen is almost off, 2 fps while the pet sleeps
  untouched), static screens (keyboard, clock, card pages 2-4, starter choice)
  are painted once, the speaker amplifier is off while the pet sleeps or the
  screen is dimmed, and under 20 % battery the brightness is capped and frames
  are slower. About 68 % fewer frames reach the panel over 10 idle minutes.
- **Light sleep** with the screen off or almost off, on battery only. A touch
  wakes it. Never with USB connected, so the serial port for the SD card stays
  available.

### Changed

- Sprites are drawn as runs of equal pixels instead of one rectangle per pixel
  (same output, far fewer draw calls), and `loop()` yields 1 ms on passes that
  do not draw.
- The pet walks by real time, so a lower frame rate does not slow it down.
- Battery is read over I2C every 10 s instead of 2 s when the screen is off.

## [1.17] - 2026-09-18

### Added

- **Korean, the eighth language.** Full UI (85 strings), the three medal name
  lengths and the 151 gen-1 species names, on the same `STRINGS[LANG][StrId]`
  structure as every other language. The text measurement centralised in 1.15
  carries almost all of it; the four byte-based spots a UTF-8 row turned up are
  listed under Fixed.
- `u8g2_font_unifont_t_korean2` for Hangul, selected per language in
  `applyLangFont()` rather than through a single `CJK_FONT`. The Korean added
  uses 296 distinct syllables, all of them in KS X 1001, the 2350-syllable set
  that matches the size of `korean2`; `korean1` holds 478. Coverage was checked
  as membership in KS X 1001 rather than by walking the font table, and the
  ASCII in the strings is assumed present. Not yet checked on the board:
  whether `CJK_SIZE_DIV` suits `korean2` as it does the Japanese subset.

### Fixed

- **The release dialog could cut a Korean name mid-character.**
  `renderRelease()` built into `char q[28]`. `"%s 놓아줄까요?"` is 17 bytes
  before the name, so names of four syllables or more (34 of the 151) did not
  fit, and `snprintf` truncated inside a 3-byte sequence, leaving a tail the
  font cannot decode. Now 48; the longest case needs 33 bytes including the
  terminator.
- **Three places sized and positioned text with `strlen()`**, which counts
  bytes: the stat-card header, the species name under a nickname, and the
  gallery detail header. On a UTF-8 row the centring offset and the auto-shrink
  threshold worked off a byte count rather than a width. All three now go
  through `textW()` / `centerX()`. With the classic font `textW()` returns
  `strlen()*6*size`, the same expression as before, so the six Latin languages
  land on the same coordinate at the same size, checked at every length from 1
  to 25.
- **Three Japanese texts were cut short**, all already in 1.15 and 1.16.
  Their buffers were sized when every string was one byte per character, and
  `snprintf` truncates without a trace. The minigame record read `きろく 2`
  with a best of 219, since `char rec[12]` left room for one digit. The streak
  milestone banner never fit at all: `"%u にちれんぞく！"` passes 20 bytes with a
  single digit, and the cut landed mid-character. The streak line on the stat
  card lost digits from 100 days on. The release dialog fixed above was the
  fourth.
- **Every formatted text is now checked against its buffer, in all eight
  languages.** A new test in `test/test_tools.py` finds each
  `snprintf(buf, sizeof(buf), T(...))` in the sketch, reads the size of `buf`,
  and computes the worst case per language from the argument types (5 digits
  for `%u`/`%d`, 10 for `%lu`, and a declared maximum for each `%s`). It is what
  caught the three above, and it would have caught all four. To keep it passing
  by type rather than by typical value, four more buffers get headroom they had
  not yet needed: the medal count, the next-level line, the evolution countdown
  and the profile line.
- **`tools/test_i18n_formats.py` reads only the first `len(LANGS)` language
  blocks**, and `LANGS` listed six, so later rows were skipped without a
  warning. It now lists all eight, and the docstring notes that it needs to
  stay complete.
- **`test/test_i18n.cpp`'s `LANG_NAME[LANG_COUNT]` had six entries**, fewer
  than `LANG_COUNT`, so every entry past the sixth was null. Four of the tests
  build a label from `LANG_NAME[lang]` on every iteration, not only when a
  check fails, so each run passed a null pointer to `%s`. Now lists all eight.

## [1.16] - 2026-09-09

### Fixed

- **Japanese was silently dropping every `！` and `？`.** 21 exclamation marks
  and 4 question marks — a quarter of the Japanese strings, including the mood
  line on the main screen (`ごきげん！` rendered as `ごきげん`). The cause is that
  `u8g2_font_unifont_t_japanese1` carries kana and kanji but no CJK punctuation
  at all — no `！？。、「」` — and `Arduino_GFX` draws nothing for a glyph it can't
  find, without even advancing the cursor, so the loss is invisible in the
  source and on screen. Switched to `japanese3`, the only U8g2 Japanese font
  that has them. Same unifont family: the metrics header is byte-identical and
  all 226 codepoints the firmware uses have byte-identical bitmaps, so nothing
  moves. Costs 102 KB of flash (705 KB → 810 KB, 22% → 25% of the app
  partition); RAM is unchanged.
- **Nidoran♀ and Nidoran♂ both showed as ニドラン in Japanese**, leaving #29
  and #32 indistinguishable in the Pokédex. No U8g2 unifont subset carries
  ♀ (U+2640) or ♂ (U+2642) — not `japanese*`, `korean*` or `chinese*` — and
  `Arduino_GFX` draws nothing for a glyph it can't find, without even
  advancing the cursor. `gen_names.py` already substituted F and M on the
  Latin path; it now does the same on the UTF-8 one, so the names read
  ニドランF and ニドランM. Convention chosen by @usakomint, who preferred it
  over ニドラン(女)/(男) as closer to a species name and shorter on a small
  round screen.

Both confirmed on hardware by @usakomint, who also — without knowing it —
supplied the evidence for the first one: the missing `！` was visible in a
photo he posted of the v1.15 main screen.

## [1.15] - 2026-09-08

### Added

- **Japanese.** UI, medals and all 151 species names in katakana (フシギダネ,
  ピカチュウ). Selectable from the settings screen like any other language.

### Changed

- Text measurement and cursor positioning are now centralized (`textW()`,
  `centerX()`, `setCur()`, `setSize()`, `printT()`), replacing ~180 sites that
  assumed one byte per character and a fixed 6 px width. Latin languages render
  identically — the equivalence is arithmetic, not approximate. This is what
  makes CJK possible without a per-language branch at every draw site, and
  Chinese and Korean now only need their strings.
- Bar positions on the stat card and the care row are derived from the width of
  the widest translated label instead of fixed coordinates, so they stay aligned
  in any language. With Latin labels the numbers come out identical to before.
- New dependency: **U8g2**, for its CJK font data only.

Japanese font handling, readability and layout were all tuned against real
hardware by @usakomint, who found and diagnosed every issue in the process.

## [1.11] - 2026-09-07

### Fixed

- **The whole loop froze for exactly 1 second when touching the screen.**
  `touch.getPoint()` hung on a sleeping CST9217 for the ESP32 I2C driver's
  default 1000 ms timeout, which `Wire.setTimeOut(50)` doesn't bound because
  SensorLib doesn't route through it. Most visible in the ball minigame, where
  taps come fast and two or three stalls ran together — reported as "freezes for
  2–3 seconds on ball tap". An address-only Wire transaction before the read
  fixes it. Measured on hardware over equivalent play (~470 touch reads): 5
  stalls in 60 s before, 0 after. Reported by @gingsiro.

## [1.10] - 2026-09-07

### Fixed

- TPK2 sprites with zero-length frame durations spun `pmdFrameAt()` forever,
  hanging the render loop. These files arrive over USB, so they aren't trusted
  input: durations are clamped at load time and the loop is bounded regardless.
- `thumbs.bin` was mapped into PSRAM without bounding its size or checking that
  the offsets it contains point inside what was actually read. A truncated file
  (plausible — the transfer takes minutes) could read past the allocation.
- The serial `PUT` handler ignored `f.write()`'s return value, so a full SD card
  still reported `DONE` while leaving a truncated file behind. It also took the
  destination path straight from the serial line, so a crafted `PUT` could write
  anywhere on the card; writes are now confined to `/mons/`.
- Touches just outside the Pokédex grid and the on-screen keyboard were treated
  as cell 0. The guard divided first and then checked for a negative index, but
  integer division truncates toward zero, so it never saw one. On a round screen
  that strip is exactly where a finger lands near the edge.

All four from @ajtudela.

## [1.9] - 2026-09-07

### Fixed

- All ~13 game timers compared `millis()` against an absolute deadline, which
  gives the wrong answer once `millis()` wraps at ~49.7 days of uptime: a timer
  could stay active forever, or a ceremony cut off instantly.
- The sprite transfer restarted from scratch on every attempt. It now records
  each confirmed file, so a reload after a dropped connection doesn't redo the
  full ~40 MB / ~10 min.
- Minigame physics advanced per frame rather than per unit of time, so the ball
  fell measurably slower with a large sprite on screen (Charizard) than a small
  one (Diglett) — high scores weren't comparable between species.

### Security

- `esp-web-tools` was loaded from a floating `@10` range with no integrity
  check. Pinned to 10.4.0 with a verified sha384 SRI hash.

All from @ajtudela.

## [1.8] - 2026-09-07

### Fixed

- **The level counter wrapped to 0 after ~10.6 days of play.** `level()`
  returned `uint8_t` and, at 60 minutes per level, the level is the hour count —
  so it rolled over at 256. Reachable in ordinary play, since "stay together"
  postpones the farewell indefinitely. Now `uint16_t`, capped at 999.
- Two related truncations found while fixing it: `calcStat()` took the level as
  `uint8_t`, so stats would have overflowed anyway; and `canEvolveNow()` compared
  against `(uint8_t)(evolveLevel + careMistakes)`, which wrapped with many care
  mistakes and let evolution happen early. The stat card already computed that
  threshold as `int`, so the screen and the actual check could disagree.

Diagnosed by @ajtudela.

## [1.7] - 2026-09-07

### Fixed

- **The UI had no accents, and the assumption behind that was wrong.** The code
  stated in two places that the font had none. In fact `glcdfont.h` is a full
  256-glyph CP437 table and `write()` doesn't filter bytes ≥ 0x80. Spanish now
  has its tildes and ñ, German its umlauts, French its accents. Characters are
  written as single bytes in octal, never UTF-8, because the UI centres with
  `strlen(t) * 6`. Only strings whose length was unchanged were touched.
  Uppercase accented vowels other than É aren't in CP437, so `EVOLUCION` and
  `PROGRES` stay unaccented, as do Portuguese ã/õ.
- German grammar, from the same contributor: "Wähle deinen Starter" (accusative),
  "Leb wohl" as two words, "Entwicklung" rather than "Entwickelt", and more.

Discovered by @danielberndt.

## [1.6] - 2026-09-07

### Fixed

- **Short sound effects were inaudible.** The amplifier was switched on 8 ms
  before each effect, far less than the NS4150B needs to settle, so a 35 ms tap
  finished before the speaker woke up. The boot jingle survived because it's
  ~440 ms — which is why sound seemed to work at startup and nowhere else. The
  amplifier now stays powered while sound is on and the pet is awake, matching
  Waveshare's reference. Notes and amplitude are unchanged: this doesn't alter
  the sound design, it just makes it audible.

Diagnosed by @djyf1.

## [1.5] - 2026-08-19

### Added

- Localized Pokémon names in French and German (Bulbizarre, Bisasam…). Only
  those two differ in gen 1; Spanish, Italian and Portuguese officially use the
  English names. Names come from PokéAPI via `tools/gen_names.py`.

## [1.4] - 2026-08-07

### Fixed

- **Bond was mathematically stuck.** It could gain at most 12 points a day, but
  a single care mistake cost 3 and could repeat every 30 minutes — up to 144 a
  day. With poops draining hygiene, mistakes chained and bond never recovered.
  Two players independently reported it pinned at exactly 10, which is the
  first-day ceiling of 13 minus one mistake. Daily cap 8 → 20, penalty 3 → 1,
  cooldown 30 → 60 min.

## [1.3] - 2026-08-07

### Fixed

- **The new Pokémon arrived by itself during starter selection.** Game time kept
  running while the starter screen was open, so taking more than 3 minutes to
  choose meant it arrived as the species already rolled, with no animation, and
  the player's choice ignored. Three community reports matched (Pikachu twice,
  Eevee once). Time now freezes until a starter is chosen.

## [1.2] - 2026-06

### Added

- Firmware version shown at the bottom of the clock/settings screen.
