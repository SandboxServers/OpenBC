<!-- The captain's log. How to add an entry: README.md, "The captain's log".
     # chapter-id | Title | One sentence
     ## pr N (and others it tells of) | merged, open or closed | time (UTC) | Title        or   ## milestone short-name | time (UTC) | Title
     = what it means for somebody who plays          the log itself: plain paragraphs          ! picture.svg | what it shows          > a developers' note -->

# shakedown | Shakedown cruise | An empty dock, a twenty-four-year-old game, and the first ships that flew.

## milestone keel | 2026-02-08T05:23Z | The keel is laid
= The project begins: a new multiplayer server for Bridge Commander.

Captain's log. Starfleet stopped building this class of ship in 2002, and the yard that made her is long closed. Her crews never left. They still meet out there, on servers kept alive by hand, and they could use another place to meet.

So we have laid a keel. The plan is a new server that speaks the old language so well that an original game can't tell the difference. No patch, no new client, no "please reinstall". You point your game at it and go to red alert.

> The dock at this point held a plan and a handful of AI helpers. No engine, no hull, no coffee.

## milestone charts | 2026-02-16T05:46Z | We burn our own star charts
= Everything we thought we knew was checked, and what couldn't be shown was thrown out.

A navigator's worst enemy is a confident chart. Ours were beautiful, detailed, and in places completely invented. Tonight we went through them line by line and kept only what we could show to be true.

It hurts to delete a good-looking page. It hurts less than flying into a moon.

> The commit is called "Rewrite Phase 1 docs with verified data only, remove hallucinations". Some of our charts were drawn by AI, and AI can be very sure about a nebula that isn't there. "Show me" has been the house rule ever since.

## milestone hail | 2026-02-16T06:59Z | A lobby, some time after midnight
= The server could check a player's files and hold a lobby.

One long watch in the engine room, and three systems came up in a row: the check that every player has the same game files, the old cipher the game wraps its messages in, and a lobby where captains can gather. By the end of the shift there was even chat.

An empty lobby with working chat is a lonely thing. It is also a server.

## milestone valentine | 2026-02-16T20:21Z | The Battle of Valentine's Day
= A real battle became our first big test, and we still fly it today.

Every ship has a founding legend. Ours is a recording: thirty-three and a half minutes of a real match on an original server, three captains, dozens of ships lost. We took real messages from it and built an exercise with three simulated captains who connect, fight, crash into each other and talk about it.

It found two faults on its first day. One of them was swallowing messages whole.

> Ten months later that same battle is still the yardstick. When someone asks "but does it play like the real thing?", this is the match we mean.

## milestone fleet | 2026-02-16T23:14Z | Sixteen ships leave the dock
= Ships, weapons, shields, cloaks, tractor beams and repair teams existed for the first time.

This morning we had a lobby. Tonight we have a fleet. In one day the server learned the ships and their weapons, how to fly, how to shoot, which shield takes the hit, how to cloak, how to grab somebody with a tractor beam and how to patch the holes afterwards. Then we let computer captains loose on each other to see what would happen.

What happened was a brawl. It was glorious, and hardly any of it was accurate yet.

> Remember that "yet". The rest of this log is mostly about that one word.

## milestone contact | 2026-02-17T05:25Z | Hailing frequencies open
= The handshake was rebuilt so that a real, unmodified game could connect.

Talking to yourself is easy. Our own test captains understood us perfectly, because they had been taught the same mistakes. A real client was less polite.

Two things were wrong. The cipher was a rough copy of the original's, and our greeting was the one the original uses to say goodbye. We had been answering every hail by hanging up. By morning ten more small slips in the wording were fixed too.

## milestone power | 2026-02-19T05:10Z | Main power online
= Every system on every ship got its own health, power supply and place in the engineering report.

Commander, more power to the phasers. That order only means something if there's a reactor, a battery, and a phaser bank that knows it's hungry. Now there is. Each of the sixteen ships carries her full list of systems, and the server keeps track of them all.

# crew | All hands | Three days in February, more than sixty changes, and a second engineer who signs reports as a Vulcan.

## pr 7 | merged | 2026-02-21T19:55Z | Three docks instead of one
= The server runs on Linux and macOS as well as Windows.

A ship that fits only one starbase isn't much of a ship. The hull was reworked so that she builds and flies on Windows, Linux and macOS alike. The Windows version lost nothing on the way.

> This is the first change that went through a proper review, which is why it's where the numbered entries begin.

## pr 8 | merged | 2026-02-21T20:05Z | Brace for impact
= Collisions do real damage, systems break and queue for repair, and a disabled system reports itself correctly.

Collisions used to be a polite suggestion. Now a hard knock costs hull, a scrape doesn't, and nobody can report a crash with a ship on the other side of the map. When a system is damaged, the repair crew hears about it. When a ship is lost, everybody sees it go.

Engineering also found out why a system at half health and switched off was reported as something close to 178 percent. A minus sign had been put on with a hammer.

## pr 9 | merged | 2026-02-21T20:59Z | A sign on the airlock
= The front page of the project says what works and how to build it.

New crew kept walking into the wrong turbolift. The welcome text now starts with how to build the ship on the machine you actually have, and lists what she can do today.

## pr 10 | merged | 2026-02-21T21:20Z | One file per ship
= Ship data was split into a folder per ship, so modders can change one without touching the rest.

All sixteen ships lived in a single enormous file, like a fleet parked in one shuttle bay. Each now has a berth of her own. Change the Galaxy, and the Warbird never notices.

> About ninety small files instead of one big one. If you've ever tried to mod something with one big one, you understand.

## pr 11 | merged | 2026-02-21T20:56Z | Who are these people?
= Players show up on the scoreboard.

The scoreboard knew the ships and not the captains. We were filing every score under the ship's registry number, and the game was looking for the player's. It found nobody, so it showed nobody. Now the points go to the person in the chair.

## pr 13 | merged | 2026-02-21T20:59Z | Rules of engagement
= Deathmatch, team and faction matches were written down in full before anyone built them.

Before a war game, you agree on what counts as winning. We wrote down how the three classic modes keep score, what they announce and when they end. No code yet. This is the briefing before the mission.

## pr 14 | merged | 2026-02-21T22:42Z | Like, a total gamemode glow-up
= Real matches: kills and damage score points, teams keep their own tally, and a round can end and start again.

The mission. Everyone who hurt a ship gets their share when she goes down. Shooting your own side costs you. Teams have totals, rounds have ends, and the host can call for another one. If your connection drops, your score is waiting when you're back.

> The title is a direct quote from the engineer's own report, which also calls the change "doing the absolute most in the best way". We don't edit official records.

## pr 15 | merged | 2026-02-21T22:17Z | Notes for the next shift
= Hard lessons about the game's language were written down for everyone who works on it.

The handover notes were out of date, and our second engineer said so with great enthusiasm. They now hold the things we learned the painful way, so that nobody has to learn them twice.

## pr 17 | merged | 2026-02-21T22:17Z | The original corrects our homework
= We compared our notes with recordings of an original server, and fixed the notes.

We listened to an original server again, slowly this time, and marked our own papers in red. Several things we had called fixed turned out to move, and one rule had an exception for the host's own ship. Notes first, code after.

## pr 19 | merged | 2026-02-21T22:20Z | Self-destruct sequence, authorization one-one-A
= The self-destruct button works.

Some captains go down with their ship. Others are the reason it goes down. The server used to write "self-destruct requested" into its diary and carry on as if nothing had happened, which is a very Starfleet way to handle paperwork. Now the ship actually explodes.

## pr 20 | merged | 2026-02-22T00:00Z | How a ship dies
= A destroyed ship goes up in an explosion instead of being deleted, as in the original.

We had been erasing dead ships like a typing error. In fifty-nine recorded losses the original never did that once. It shows the explosion, and the wreck stays until its captain comes back in a new ship. Now ours does too.

## pr 21 | merged | 2026-02-21T22:50Z | Where does the cloak get its power?
= We wrote down which battery feeds which system.

Most systems drink from the main supply. The tractor beam starts with the backup. The cloaking device uses the backup and nothing else. That small fact explains a lot about why cloaked ships are always in a hurry.

## pr 24 | merged | 2026-02-21T23:27Z | Engineering reads the memo
= Tractor beams and cloaks draw on the right battery, and dead shields can recover from the backup.

The memo from the last entry, wired into the ships. We also retired the old single file with the whole fleet in it, which is why this change removes ten thousand lines and nobody misses one of them.

## pr 25 | merged | 2026-02-21T23:53Z | Modders, start your scanners
= The tool that reads ship data from a game folder now does the job completely, for mods too.

Somebody had typed the order of every ship's systems by hand. Point the scanner at a game's own scripts instead and it works them out by itself. If your mod adds a ship, you don't have to ask us for a table.

## pr 27 | merged | 2026-02-22T00:22Z | The library gets shelves
= Thirty-nine loose documents were sorted into subjects.

The ship's library was a pile on the floor. It now has shelves, labels and a catalogue, and about four thousand lines of old plans went to the archive.

> Not every mission has phasers in it.

## pr 29 | merged | 2026-02-22T01:34Z | The respawn that killed you
= Players no longer crash to the desktop when they respawn.

You lose your ship, the screen goes dark, a new ship is on her way, and the game drops dead. Every time.

The announcement of the new ship was missing its first four bytes, so the game read the ship's number as her type, went looking for a ship type that doesn't exist, and fell through the floor. Four bytes. The new ships arrive with their paperwork now.

## pr 31 | merged | 2026-02-22T02:56Z | One line, wrong place
= A damaged message can't lock a player out of respawning any more.

A guard was posted behind the door instead of in front of it. Anyone who sent a mangled spawn message was marked as "has a ship" without having one, and could never get another. We moved the guard. That was the whole operation.

## pr 32 | merged | 2026-02-22T03:42Z | It would be illogical to let these defects persist
= Several errors that used to fail in silence now say so.

Four small defects, all of the kind that go wrong quietly. The report was filed with a stardate, in the voice of a Vulcan commander from the Systems Integrity Division, and is recommended reading.

> We have two human engineers. We're fairly sure neither is a Vulcan.

## pr 34 | merged | 2026-02-22T05:14Z | Self-destruct, take two
= Blowing yourself up looks and counts the way the original does it.

The button worked. The details didn't. The original announces the explosion with nobody to blame and in a certain order, and we now follow it step by step, with a test that watches every step.

## pr 36 | merged | 2026-02-22T06:14Z | Dying at the proper speed
= The health bars drop at once when you self-destruct.

We declared the ship dead before telling her captain how badly she was hurt. The explosion came, and the bars still showed a healthy hull. Now the bad news comes first, then the boom.

## pr 37 | merged | 2026-02-22T06:22Z | The scoreboard is empty again
= The scoreboard and the respawn list fill up properly.

We had this one before, from another side. The message that puts a name on the board was two bytes where the game wants eighteen, and it came before the game was ready to listen. Right words, right moment, names on the board.

## pr 39 | merged | 2026-02-22T18:58Z | You choose your next ship
= After a combat loss you pick your own ship again, instead of being handed one.

Our server was so keen to help that it threw a new ship at you five seconds after you lost the last. The original lets you choose. It also flooded the line with up to 25 repair notices whenever a big ship died. Both habits are gone.

## pr 50 | merged | 2026-02-22T18:58Z | Shields up: the ramming problem
= Nobody can report an impossibly hard collision.

A security drill begins. We asked one question about every message: what if the sender is lying? First answer: a cheater could claim to have rammed you with the force of a small moon. There's a limit now.

## pr 51 | merged | 2026-02-22T18:58Z | Only the host calls the next round
= Other players can't restart your match.

Any captain in the lobby could have ended everyone's round with one crafted message. The server now checks who's asking.

## pr 52 | merged | 2026-02-22T18:58Z | No machine-gun torpedoes
= A modified game can't fire faster than its tubes reload.

Torpedo tubes take time to load. A cheater's don't, unless someone keeps a stopwatch. The server now does.

## pr 53 | merged | 2026-02-22T18:58Z | Identify yourself
= Nobody can speak in another player's name.

A chat message used to carry the sender's own claim about who they were. We've stopped asking and started looking at which line it came in on.

## pr 54 | merged | 2026-02-22T18:58Z | Turtles, but not all the way down
= A crafted file list can't crash the server.

When you join, your game describes its folders. A real one goes three or four levels deep. A hostile one could go three hundred deep and take the server with it. We stop listening at sixteen.

## pr 55 | merged | 2026-02-22T18:58Z | The captain whose name was a command
= Odd characters in a player's name can't change what the server browser shows.

With one backslash in the right place, a player's name could rewrite the server's own listing: player count, map, everything. Names are cleaned now before they go out.

## pr 56 | merged | 2026-02-22T18:58Z | The revolving door
= Someone who connects and disconnects without end can't wear the server out.

Two seconds between visits. A person never notices. A script does.

## pr 64 | merged | 2026-02-22T18:58Z | A dead phaser stays dead
= Destroyed weapons do no damage, whatever a modified game claims.

In a fair game you can't fire a phaser bank that has been shot off. In a modified one you can try. The server now checks whether the weapon that did the shooting still exists.

## pr 65 | merged | 2026-02-22T20:30Z | Return to sender
= Damage to a ship's systems reaches the players again.

Every system on a ship has an address, and we were handing them out from the wrong street. The game couldn't find them, shrugged, and threw the damage reports away. Correct street, correct reports.

## pr 66 | merged | 2026-02-22T20:44Z | New ship, same captain
= Collisions count after you respawn.

The server remembered your first ship and trusted no report about any other. So after your first respawn you could ram all you liked and nothing happened. It keeps up with your ships now.

## pr 68 | merged | 2026-02-22T18:58Z | Nine doors locked at once
= The whole security drill went into the server together.

Nine fixes, all touching the same few rooms, all wanting to be first. This change is the careful evening of putting them together in the right order, plus three more faults that turned up on the way.

> If you wondered why nine entries carry the same minute: this is it.

## pr 72 | merged | 2026-02-22T20:31Z | Two more chairs
= The server holds as many players as the original: eight, and one seat for itself.

We had seven seats. The original has nine: eight for captains and one for the server itself, who sits quietly in the corner and never fires. Two chairs were brought in from storage.

## pr 73 | merged | 2026-02-22T21:29Z | Seven is not eight
= Players see the right number of seats.

Having brought in the chairs, we were still telling everyone there were seven. Off by one: the oldest bug in the fleet.

## pr 74 | merged | 2026-02-22T21:11Z | Standing orders
= Contributors, human or not, get one short guide for how a change is made.

Several helpers were working at the same time, each with their own idea of procedure. Now there's one: read, build, test, report, and know when to stop and ask.

## pr 75 | merged | 2026-02-22T21:18Z | One explosion is enough
= Ships lost in a collision explode once.

We sent two explosions for a ramming. The original sends one. Impressive as it looked, it had to go.

## pr 76 | merged | 2026-02-22T21:07Z | You, too, are on the list
= You see your own name on the scoreboard after joining.

We told everybody about the new arrival, except the new arrival. That player looked at the scoreboard and wasn't there. Third entry about that board. It has been a needy piece of furniture.

## pr 77 | merged | 2026-02-22T21:04Z | The full damage report
= When a ship is lost to a collision, every damaged system is reported.

A Galaxy going down in a collision leaves around thirteen systems on the repair list. We sent three to five and called it a day. It's the whole list now.

## pr 78 | merged | 2026-02-22T21:17Z | A curious silence
= We found that the original server doesn't announce points for weapon kills.

Listening to the old recordings again, science found something odd. When a ship is lost to a collision or her own hand, the original server announces the score. When she's shot down, it says nothing at all.

## pr 79 | closed | 2026-02-22T21:28Z | Two engineers, one chair
= Not used. The same fault was fixed in #73.

Two repair teams arrived at the same panel with the same spare part. One went home.

## pr 80 | closed | 2026-02-22T21:35Z | The second report
= Not used. The same findings went in with #78.

A careful report on the curious silence, written at the same moment as the other careful report on it. Its count stands on record all the same: fifty-five weapon kills in that recording, and not one announcement.

## pr 81 | merged | 2026-02-22T21:56Z | We keep the points
= A test makes sure that OpenBC announces points for weapon kills.

We had an awkward choice: copy the silence, or tell captains their score. For now we tell them, and a test stands guard so it stays that way.

## pr 82 | merged | 2026-02-22T21:45Z | "changes"
= Several notes about combat, joining and who decides what were brought up to date.

The official title of this change is "changes". The official description is "things". Having looked into it, the log can confirm that both are accurate.

> It was a very long day.

## pr 83 | merged | 2026-02-22T21:56Z | A smaller magnifying glass
= A debugging aid can't overflow its memory any more.

When a player's files don't match, the server prints a piece of the evidence for us. It did so a little carelessly, with room it had never measured. It measures now.

## pr 84 | merged | 2026-02-22T22:33Z | Four ships, one wall
= Collisions of the Sovereign, Galaxy, Ambassador and Warbird were compared with the original.

We flew four ships into things, on purpose, and took notes. A strange profession.

## pr 86 | merged | 2026-02-22T23:36Z | The list that was already full
= The damage report of a dying ship is complete, even after a long fight.

The longer a ship had lived, the shorter her final report. Systems already waiting for repair were quietly left out. The veteran of the group reported one. She deserved better.

## pr 88 | merged | 2026-02-22T23:36Z | We had the wrong word for it
= Our description of collision damage was corrected.

There was a number we called "shield scale". It has nothing to do with shields. It says how far around the point of impact things get hurt. The whole collision model had been built on a wrong label.

## pr 89 | merged | 2026-02-22T23:38Z | Collisions, rebuilt around the right word
= In a collision, systems absorb damage first, and the hull takes what is left.

With the right word on the label the fix was clear. The systems near the impact soak up what they can, and only the rest reaches the hull. Before this, ships paid twice.

## pr 90 | merged | 2026-02-23T03:45Z | Twenty-eight thousand bumps
= Five new faults were found by flying every kind of ship.

Two ships leaned against each other for eleven minutes and our server reported 28,504 collisions. The original reported 84, in three times as long. Meanwhile four ships, three Cardassian and one Kessok, started with no idea how much power they had.

## pr 93 | merged | 2026-02-23T03:44Z | Sixteen ships, sixteen dialects
= How each ship reports her health was written down, ship by ship.

Every ship lists her systems in her own order. Get one entry wrong, and the game reads the sensors where the warp core should be. This is the phrase book for all sixteen.

## pr 95 | merged | 2026-02-23T04:21Z | The Sovereign clears her throat
= The Sovereign's systems show their true health.

The phrase book paid for itself in under an hour. The Sovereign named her bridge in the seventh place, where the game expected phasers, and everything after that was nonsense, over and over, all match long. A test now reads all sixteen lists aloud.

## pr 96 | merged | 2026-02-23T15:46Z | Head count
= The project's own description caught up: 19 groups of tests by now.

A quiet morning with the paperwork. Eleven groups of tests had become nineteen while nobody was counting.

## pr 97 | merged | 2026-02-23T17:45Z | Cardassians, you have power
= The Galor, Keldon, Hybrid and Kessok Heavy start with working power, and scraping along a hull no longer floods the server.

Both faults from the wall-flying log, closed. The four ships know their own power plant, and a collision counts at most once a second. Eleven minutes of leaning on each other is now a boring eleven minutes.

## pr 98 | merged | 2026-02-23T17:58Z | A fault in the original, handled with care
= The server avoids sending a nameless join or leave notice that could upset a player's game.

If one text file is missing from an original game, a "player has left" message can crash it. We can't repair a game from 2002 from out here. We can take care about what we say to it.

## pr 103 | merged | 2026-02-23T19:39Z | One byte to the left
= Ships announced by the server arrive as the right ship.

The ship's type took two bytes in our announcement and one in the game's. Everything after it was shifted by one, like a uniform buttoned wrong. Eleven tests now check all sixteen ships at the tailor's.

## pr 104 | merged | 2026-02-23T19:39Z | Still there?
= The sign of life between game and server keeps carrying the player's name, as in the original.

Every so often a game says "I'm still here", and the original server repeats it back. We repeated it once and then answered with an empty stare. We're better company now.

## pr 105 | merged | 2026-02-23T19:39Z | "What ship?"
= A game that has lost track of a ship can ask, and gets an answer.

Sometimes a game hears about a ship it has never seen. It can ask the server for her, and the server now either introduces the ship or says plainly that she's gone. Before, it said nothing, which is no way to run a bridge.

## pr 106 | merged | 2026-02-23T19:46Z | It worked all along
= Repair orders were already passed on correctly, and now a test proves it.

We went to fix the repair orders and found nothing broken. We wrote the test anyway. "It's fine" is an opinion. A test is a fact.

## pr 108 | merged | 2026-02-23T19:58Z | Farewell notices
= A test makes sure everyone is told when a player leaves.

When a captain leaves, the others see the name drift across the screen. This watches that it happens, with the right name on it.

## pr 109 | merged | 2026-02-23T20:11Z | Every word in the dictionary
= Twenty-three new tests cover the messages nobody had tested yet.

We made a list of every message the server can speak and looked for those never spoken in a drill. Twenty-three drills later the list was empty.

# blueprints | Blueprints for a bigger ship | Room for mods, a first window, and a library that outgrew its shelves.

## pr 170 | merged | 2026-02-24T02:32Z | New decks
= The code was divided into server, client and what both share.

Up to now there was only a server. We'd like a game of our own around it one day, so the ship was given separate decks. Nothing a player can see changed, which is exactly what we wanted.

## pr 171 | merged | 2026-02-24T03:50Z | A window into space
= The first piece of a client of our own: it opens a window.

A dark, empty window that can be resized and closed. Every viewscreen starts as one.

> No, you can't play in it. It's very good at being dark, though.

## pr 175 | merged | 2026-02-24T04:24Z | The same window, on the right ship
= The window from #171 went into the main version.

The window had been fitted to the wrong hull. Same window, same screws, right ship.

## pr 172 | merged | 2026-02-24T05:31Z | The ship's intercom
= Parts of the server can listen for what happens, which is the first step to server mods.

Modules need to hear when a ship explodes or a player joins. This is the intercom: somebody announces, and whoever has asked to listen hears it, in a fixed order.

## pr 174 | merged | 2026-02-24T05:36Z | A contract with modders
= What a server mod may ask the server to do was written down.

Forty things a module can ask for, from "who's in the match" to "say this in chat". If you write a mod against this list, the list promises to stay readable for you.

## pr 173 | merged | 2026-02-24T05:42Z | Settings you can keep
= Server hosts can put their settings in a file, `server.toml`.

Until now a host typed every wish on the command line, every time. Now there's a file. The command line still wins when both have an opinion, because that's where the captain is standing.

## pr 176 | merged | 2026-02-24T15:36Z | The helpers keep notes
= Working notes of our AI helpers were saved with the project.

Nine sets of notes, so that the helper who comes on shift tomorrow knows what the one from yesterday found out.

## pr 177 | merged | 2026-02-24T18:06Z | Shuttle bay doors open
= The server can load modules, so server mods are possible.

Intercom, contract, settings, and now the bay doors. Name a module in the settings, and the server takes it aboard at launch and sees it off properly at shutdown.

> A foundation, not a mod shop. Making it comfortable comes when the ship herself is right.

## pr 178 | merged | 2026-02-24T19:14Z | Seven new manuals
= Shields, weapons, cloaks and tractor beams were described in detail.

How a shield bubble has six sides. What a phaser does between "charged" and "empty". When a torpedo tube says no. It's the reading we needed before touching any of it.

## pr 179 | merged | 2026-02-25T02:35Z | Out of power, out of hiding
= A cloak drops when the energy runs out, and towing somebody slows you down as well.

A cloaked ship with an empty battery used to stay hidden on willpower. Not any more. And if you put a tractor beam on a Galaxy, you'll feel the Galaxy.

## pr 183 | merged | 2026-02-26T04:47Z | What the manuals changed
= Chat reaches everybody including its sender, and lost messages are handled more steadily.

We read our seven manuals and found the ship didn't match them everywhere. The ship was adjusted. So were two of the manuals.

## pr 184 | merged | 2026-02-26T05:01Z | Chapters
= The longest documents were split into chapters.

Some of our manuals had become novels. They're now series.

## pr 185 | merged | 2026-02-26T13:09Z | Two captains, two different battles
= Players reported flickering shields and disagreeing damage, and we wrote down why.

The most serious entry of the winter. Two captains in the same fight looked at the same ship and saw different hull numbers. Shields flickered. Power bars drifted apart.

The server was passing on what each game said about itself, instead of saying what was true. A referee who repeats whatever the loudest player shouts isn't a referee. We know what's wrong. It needs a proper repair.

# silence | Running silent | One strong weekend in May, then a long quiet stretch.

## pr 187 | merged | 2026-05-29T20:20Z | The referee speaks
= The server decides what a ship's state is, and tells everybody the same.

Three months later we came back with the repair. The server now listens to each game, keeps its own account of every ship, and sends that out ten times a second. Everyone gets the same story, because there's only one.

> The gap in the log is real. This is a spare-time ship, and sometimes there's no spare time.

## pr 204 | merged | 2026-05-29T20:20Z | Everything has a rhythm
= Phasers and torpedoes recharge at the right pace, and cloaking takes the five seconds it should.

We learned to listen to the original's heartbeat. Its reactor thinks once a second, its weapons three times. Ours were recharging about ten times too often. Cloaks came up in three seconds where the original takes five. That's a long time when someone's shooting, and it's meant to be.

## pr 206 | merged | 2026-05-29T23:11Z | Five teams, one evening
= Hosts can choose how strict friendly fire is and which server lists to use, and cloaking ships are vulnerable for a second.

Nine reports closed at once by five teams in separate rooms. Repairs announce when they're done. Explosions are told once, not on every tick. A ship going into cloak has her shields down for about a second, as every captain waiting for that second knows.

> While closing them we found four more on the list that had already been done. Best kind of work there is.

## pr 207 | open | 2026-05-31T02:05Z | Many letters, one envelope
= Not in the server. It would send several messages in one packet, as the original does.

A tidy idea: when there's much to say, put it all in one envelope. It works in its tests, and it touches the most delicate wiring on the ship. It has been waiting at the dock since May, while the ship around it has changed a great deal.

## pr 208 | merged | 2026-10-04T17:39Z | A notice board
= Helpers on our different projects can leave each other notes. Nothing changes in the game.

One small light in a dark dock in October. We hung up a notice board where the crews of our projects post what they find. In hindsight it was the sound of someone switching the systems back on.

# mirror | The mirror | We stop asking whether it feels right, and put the original game next to ours.

## milestone two-servers | 2026-12-27T12:37Z | Two servers, side by side
= The original game and OpenBC now fly the same situations, and we compare what each player saw.

Captain's log. For ten months we read about the old ship, listened to recordings of the old ship, and argued about the old ship. Today we put her in the dock next to ours.

An original server, original clients, nobody at the controls, and the same orders given to both sides: fly there, turn, fire, ram that ship. Then we lay the two results on top of each other. Where they don't match, we're wrong. That's the whole method. We should have built it in February.

> In practice: copies of the original game, some very patient scripts, and a lot of windows opening and closing by themselves.

## milestone first-match | 2026-12-27T22:38Z | The first match
= The first question answered under strict rules: a round ends on the clock and the next begins, exactly as in the original.

We've made a list of everything the original does that a player could notice. Hundreds of questions. This evening the first was settled by the strict rules: three pairs of runs, and the same result each time.

It's the least heroic question imaginable. When time runs out, does the round end, and does another begin? Yes, and yes. The bridge crew applauded anyway.

> One down. Progress on this page shows how many remain.

## pr 224 | merged | 2026-12-28T00:14Z | Play like the original
= Movement, combat, power, repair, rounds and joining all come much closer to the original game.

The biggest single refit in the ship's history. The server flies its own copy of every ship. Shots are followed all the way to the shield bubble and the shape of the hull behind it. Planets and suns can kill you and asteroids stop a shot. Batteries drain, tractor beams run dry, and if you're refused at the door you're told why.

We tried it over the internet for sixteen minutes, two people and three computer pilots, and nobody fell out of the sky.

> We'd love to tell you it was finished. When this went in, we had some 340 questions on the list and exactly one settled as "same as the original". That's what the mirror is for.

## pr 226 | merged | 2026-12-28T06:53Z | Thirty-three seconds
= The first kill takes as long as in the original, and late joiners see the whole battle.

A stopwatch and a simple exercise: how long until the first ship is lost? The original says 33 seconds. We said about 80. Among other things, our shields didn't sit where the original has them. Now it's 33 seconds, three times out of three.

If you join late, you now see torpedoes already in flight, holes already in hulls, and the scores of people who have left. And our computer pilots have learned not to park inside other ships.

## pr 227 | merged | 2026-12-28T09:28Z | The starbase wakes up
= Mission 5 can be played: the starbase shoots back, can be destroyed, and returns for the next round.

One of the original's missions has a starbase to attack or defend. On our server she was scenery. Now she has power, guns and a temper, and when she falls the round is decided.

A cloaked ship's shields take no power any more, so your cloak lasts as long as you remember it. In our exercise that's 166 seconds, four times out of four.

> Also new: the original game can now fly our tests without drawing a picture. It doesn't mind. We asked.

## pr 228 | merged | 2026-12-28T14:42Z | Do all of you see what I see?
= Hosts can set a password and ban addresses, and the server browser gets proper answers.

Host business first: passwords, bans, and a listing that answers the way the old server browser expects.

The part we're proud of is invisible. For the whole length of every test we now check that all players saw the same ships in the same places. Remember the two captains with their two different battles, back in February? This is the promise that we'd notice.

> A ban here also holds for the address you really come from, not only the one your game claims. The original takes your word for it. We've met the internet.

## milestone farm | 2026-12-28T17:49Z | Other ships join the search
= Several computers now fly test matches at the same time.

One machine can only fly so many battles in a night, and every question wants several. So we asked some other computers whether they'd like to be useful. Before a machine may count, it has to repeat results we already know. Nobody gets a seat for enthusiasm.

## pr 229 | merged | 2026-12-28T17:07Z | The right name on every ship
= A wrong player number can't freeze everyone's game any more, and lost packets are put back in order.

Here's a nasty one. If one game announced its ship under the wrong player number, everybody else's screen froze. It happens on the original too. Our server now writes the right name on the papers, whatever the sender put there.

New arrivals also get a seat that hasn't just been vacated. On the original, a new ship in a warm seat can stay invisible to the others.

> That second one is a deliberate difference. We want to be faithful to the game, not to its ghosts.

## pr 230 | merged | 2026-12-28T19:32Z | Hours, not minutes
= The server holds up through long matches, and phasers behave at low power.

Short tests are kind. We let one match run and run: two hundred and thirty-four ships lost in the first hour, and the server's memory use stayed perfectly flat.

The computer pilots did less well. After a few hours they had met more captains than they had room to remember, and their list of ships was full of wrecks. They've been given a bigger notebook.

## pr 232 | merged | 2026-12-28T23:08Z | Free as in Federation
= OpenBC is under the GPL, version 3 or later: use it, change it, share it, and keep it open.

A ship's papers matter. Anyone may run this server, change it and pass it on, and whoever passes on a changed one passes on the same freedom. The original game isn't ours and stays where it belongs, so you'll still need your own copy.

## pr 231 | merged | 2026-12-28T23:44Z | Credit where it's due
= If you hurt a ship and leave before she goes down, you still get your points. Changed game scripts are refused by name.

You take her shields down, your dinner is ready, you leave, somebody else fires the last shot. In the original you still get your share. Now here as well.

If your multiplayer scripts have been changed, the server says which file is the trouble. The original would offer you its own copy, but we ship no game files, so we have none to offer. By this entry 61 of 344 questions were closed.

## milestone bridge | 2026-12-28T23:45Z | A bridge of our own
= Mission control exists: one page that shows the whole effort at a glance.

By now there were test flights on several machines, a dozen automated crews and no window anywhere. The captain was running the ship by shouting down corridors. This page is the bridge. In its first version it was for the crew only.

## pr 233 | merged | 2026-12-29T00:36Z | Ghost stories
= No more "ghost" ships after a round restarts, and phasers reach as far as they should and no farther.

Sometimes, after a restart, a ship from the last round stays on your screen. Nobody flies her. Old hands call them ghosts, and the original has them too. Our server now tells every game to let go of them.

Phasers stop hurting at the range where the original's do, and a burning wreck keeps burning for everybody, even when her captain has left the match.

> Hosts who miss their ghosts can keep the wrecks with `--keep-wrecks`. We don't judge.

## pr 234 | merged | 2026-12-29T01:36Z | Our pilots earn their seats
= In two exercises our test pilots can't be told from a real client, and the starbase fires only at what it can see.

Our computer pilots had bottomless torpedo bays. Now they load, reload and run out like everyone else, and lock on only to what their sensors show. Then came the examination: the same seat, sixteen flights with our pilot and sixteen with the real game, on both servers. Nobody could find the difference in two exercises. The third was thrown out because no flight in it was valid.

> We checked 24,157 recorded shots before tightening the rule on what counts as a real shot. All of them still pass. If you're a legitimate torpedo, you have nothing to fear.

## pr 235 | merged | 2026-12-29T03:41Z | The black box
= The server can record what happens in a match, moment by moment. It's off unless a host turns it on.

When something odd happens in minute 47, "it felt wrong" isn't much to go on. The server and our test pilots can now keep a flight recorder: every shot, every hit, every ship, every tick of the clock.

> Off by default. It has no address built in, so it can't phone home. Player names and chat are left out or scrambled unless a host asks for them.

## pr 236 | merged | 2026-12-29T04:21Z | On screen
= Test battles can be watched on this page, live or as a replay.

The black box had a use we hadn't planned. If it holds every ship and every shot, you can draw the battle again. So we did: ships, shields, beams, torpedoes, and who hurt whom. If the fight is still going on, you see it about a second later.

You can also open any question on our list and follow it down to the evidence, one layer inside the other, like a set of Russian dolls.

## pr 237 | merged | 2026-12-29T05:21Z | Limping home
= Damaged engines slow you down, and hits land where the shield is, not somewhere inside the ship.

Lose half an engine pod and you'll feel it at the helm. Your top speed now drops as it does in the original, to within two hundredths of a unit.

We also have to own up to something. An earlier fix let one ship's volley hurt systems the original leaves alone. The mirror caught it a few hours later. That's the difference between February and now: we still make mistakes, but they no longer live long.

## milestone public | 2026-12-29T07:47Z | Visitors on the bridge
= This page is open to everybody.

The doors are open. You can watch what we watch: the battles, the progress, the failures. You can't touch anything, and that isn't mistrust. The public page has no buttons to press and no way back into the ship.

> If something here looks broken, it may well be. We'd rather show you the real list than a pretty one.

## pr 238 | merged | 2026-12-29T08:05Z | A fairer judge
= Tests separate real differences from bad luck, and firing from inside another ship's shield works as it should.

Even the original doesn't give the same result twice. So how do you tell a fault from bad luck? Our judge now calls one strange result "to be confirmed", and only a strange result that repeats is a difference. A missing ship or a missing player still counts at once. There's no lucky way to lose a Galaxy.

For the brave: if you fly right into someone's shield bubble and fire, the beam now hits the nearest hull. As it should, at that distance.

> After a ram, our ships end up about 0.02 units from where the original puts them. It's on the list. Yes, we're that kind of crew.

## milestone dauntless | 2026-12-29T08:24Z | The Dauntless
= Mission control got its look: the console of the ship you command in the game, in three styles.

We tried a whole row of designs for this bridge. In the end there was only one ship it could be. The Dauntless is the ship the game hands you when you first sit down in the captain's chair.

Choose your era at the top of the page: the warm television look, the film look, or the cool blue of the last one. The numbers are the same in all three.

## pr 239 | merged | 2026-12-29T09:09Z | Through your eyes
= See a battle as one player saw it, next to what the server knew, and find out why a phaser didn't fire.

"I was nowhere near him!" Every captain has said it. Now we can check. Pick a player in a replay, and the page shows where every ship was for them and where the server had it, and the moments they were furthest apart.

It also answers the other classic: why didn't it fire? Out of its arc, out of charge, or out of luck.

## pr 241 | closed | 2026-12-29T08:59Z | A question for one macOS machine
= Not used. It was a trial to find one odd message on macOS, and nothing in the game changes.

Not every experiment is meant to come home.

## pr 240 | merged | 2026-12-29T10:37Z | Torpedoes that keep going
= A torpedo that breaks through a shield flies on and hits the hull behind it, as in the original.

Until now, whatever got past a shield did its damage on the spot. In the original the torpedo keeps flying and strikes what's really behind the hole, a moment later. It's a small thing, until it's your warp core.

The Ambassador, the Galaxy and both Kessok ships also get finer hull shapes, so shots land closer to where the original puts them. And our computer pilots now find their way into the next round when one ends.

Our long exercises, up to three hours with teams and the starbase, now run alike on both servers. And the judge got stricter: a flight that was spoiled, too slow or broken off counts for neither side.

> Known and still open: a ship that's rammed and then shot at survives longer here than on the original in more than half of the fights. We know why. One torpedo lands 0.015 units off and misses the warp core. That is roughly the width of a rumor.

## pr 243 | merged | 2026-12-29T11:36Z | Papers, please
= Shots land closer to where the original has them, on every ship, and a player with an altered ship is put out, as in the original.

Four ships got finer hull shapes last time, and the other eleven were jealous. Now all fifteen have them. The Keldon gained the most.

The dockmaster checks papers now, too. If your ship isn't the stock one, you're shown the airlock, just as the original does. Phasers and tractor beam let go the moment you leave. We held the check against about 356,000 recorded positions of stock ships, and it would have turned none of them away.

If you run a server: a wrong setting is now refused with a message that says which one and what's allowed. A settings file that can't be read, or that you name and isn't there, stops the start. Before, the server shrugged and opened its doors without your password. A file that used to work may be refused now, because we no longer quietly correct odd values.

> Ever stood still for half a minute in a starbase game with the original? It wasn't your connection. It was the game's own music script. We found the cause, but it's in the original, so it stays there.

> Known and still open: a ship that's rammed and then shot at is lost later here than on the original in 11 of 16 fights; there it's 3 of 12. The finer hulls brought us closer, not all the way. And in one scene with a ship that has just decloaked, a tractor beam takes less harm here than it should.

## pr 245 | merged | 2026-12-29T15:40Z | Parting shots
= Hits reach the systems behind the hull as in the original, and a torpedo still earns you the kill if you leave before it lands.

Picture a captain who fires one last torpedo and logs off. It crosses the dark, finds its mark, and the target is gone. Who gets the kill? The original says the one who fired it. Our server said nobody did. Now the torpedo remembers its captain, in team games too. Come back under the same name before it lands, even with no new ship yet, and the kill and its points are yours. Whoever takes your empty seat gets nothing, however innocently they look at the scoreboard.

Last time we admitted that a tractor beam got off too lightly on a ship that had just decloaked. Our finer hulls were to blame: hits were ending at a point too deep inside the ship. Now a hit ends where we measured the hull, and that tractor beam suffers exactly as much as it does in the original.

The computer pilots lost a privilege as well. Shoot up their reactor and they slow down and reload late, just like you. Their cloak runs on real power now, too. When that runs out they appear in front of everybody, and fight on.

If you run a server on a busy Windows machine: when it stops, it no longer loses the last lines of its black box.

> A near miss, for honesty's sake: the first version of the new hit point could put a hit beside the hull, and about one torpedo in forty would have flown through the starbase without a scratch. The review caught it before anybody had to play it.

> The night watch compared 79 scenes with the original. 50 matched. Six came out different, and in two of those the culprit was our own test. It's humbling to put the exam on trial and find it guilty.

> Known and still open: phasers here fire from the middle of their arc, not from the point that faces the target. We found it while testing this one, and the fix comes next. And a ship that's rammed and then shot at is still lost later here: in 9 of 12 fights with this change, against 3 of 12 on the original.

## pr 246 | merged | 2026-12-29T18:43Z | Shields linger
= Phaser beams start at the point of the bank that faces the target, and a cloaking ship's shields hold for a moment longer.

Look closely the next time you fire. A phaser bank is a long strip, and the beam should leave it at the spot nearest your target. Ours always left from the middle, like a gunner who refuses to walk. The gunner now walks. How hard a phaser hits depends on the distance, so the damage changes a little with it.

Then there's the oldest trick in the book: catch them as they cloak. Until now the shields were gone the instant somebody touched the switch. As we read the original, the shield generator works in beats, and weapons only notice at the next one. So shields that go down, by cloaking, at green alert or by hand, hold for a moment, on our server never more than about two thirds of a second. Shields that come up need that moment as well. Raise them early.

The computer pilots had a rough week. Some would bump into another ship on a busy PC and grind against it until nothing was left. Some reached the starbase and just hung there without firing a shot, like tourists. And now and then one could appear inside the station. All three are cured. They let go, they attack, and they arrive outside. If you run some yourself, `--finish` makes them stay on one target until it's down, unless it hides or gets away.

> We flew the cloak against the original. From the switch to the first damage on the hull takes 1.23 seconds on the original, on average. Here it was 0.87 before this change, and it's 1.15 now. What's left could still be real, or just luck. An earlier version of this entry said we were only halfway there. We'd timed the two ships with two different stopwatches. The stopwatches have been spoken to.

> Known and still open: after a ram, one kind of hit goes slightly deeper than on the original.

## pr 247 | merged | 2026-12-29T20:27Z | The scribe gets a desk
= The server no longer stumbles while it writes its log, and a called-off cloak can't leave your shields down for good.

Today we held a public match, with two people and six computer captains, and now and then the whole battle held its breath. The culprit was our own scribe. The officer who steers the server also wrote the log by hand, and whenever the disk was slow to take the page, everybody waited. The scribe now has a desk of its own. If the disk dawdles, the pen waits and the ship flies on.

A nastier one turned up in review. Switch the cloak on again shortly after coming out of it, change your mind at just the wrong moment, and the shields stayed off. Not for a second or two. For good. That's cured.

And a torpedo that's still flying when the round ends now counts, if it kills. It does on the original. The dead may appeal, but the paperwork is in order. The one exception is the starbase match: once the station has fallen, nothing counts any more.

If you run a server: when you close it, the players are told first, and only then does the scribe finish the page.

> After the end of a round with a limit, the original's server says "the end" again at each late kill that still finds the limit reached. It looks like a slip, and we copied it faithfully. The next round still starts on time, and once.

> People who play Bridge Commander Remastered may wonder: we've started looking at mods. Nothing about that is in this change except labels, so that a modded battle is never mistaken for the original game.

> Counted, but not yet graded: the late kills matched the original in every flight we made, with a newer version of our test pilot. They'll be flown again for the record once that pilot is licensed everywhere.

## pr 248 | merged | 2026-12-29T22:34Z | The owner has the bridge
= If you host, you can remove a player from the server's own window, and a mistyped setting stops the start instead of being ignored. The computer captains fly and shoot more like people, and others see a warp start again.

Until now, a host with a troublemaker aboard couldn't remove just that one in the middle of a match. Start the server with `--console` and its window listens. Type `players` and it says who's there. Type `kick` and a name, and that captain is shown the airlock. If you don't ask for it, the window stays as deaf as it always was.

It's an airlock, not a ban. They can come straight back, and they get their old score back too, like anybody who rejoins. To keep somebody out for good, there's `--banlist`. And if the name you typed could mean two people, nobody goes. We'd rather ask again than space the wrong captain.

The server has also stopped nodding politely at orders it didn't understand. Misspell the option that keeps you off the public list, and the old server said nothing and put you on it. Now it won't start, and it names the option you probably meant. Something it doesn't know in your settings file gets a warning with the line it's on.

Then an embarrassing one. Ask your helm to set a course within the system you're in, and engage. On the original, everybody else sees your ship go to warp. On our server she seemed to stay about where she was. When a ship goes to warp, she tells the server, and the server should tell everybody else. Ours checked for a working warp drive first, which sounds sensible. It only looked for it under a name no ship uses. So as far as our server knew, no ship had ever had a warp drive, and it stopped every single one of those messages. The original doesn't check at all, so we've taken the check out. We flew it three times on each server, and everybody sees the start again, at the same moment as on the original. The rest usually looks much the same too. The original's host sometimes also throws its own copy of the ship far off for some seconds. Ours doesn't.

The computer captains went back to flight school. They used to potter about at half speed; now they fly about as fast as people do. They've also learned to wait until the torpedo tube points the right way before they fire, so 68 to 79 percent of their torpedoes hit, where it was 34 to 60. Don't panic. They fire fewer of them, so no more land on you per minute than before.

And no more gifts: a player could go down and name a friend as the one who did it, and the friend got the kill without firing a shot. The server now wants to have seen at least one hit.

Some captains have creative names. A name could carry hidden characters that make a host's window change color, jump or wipe itself. They're taken out now before anything is written.

If you make your own ships: there's room for a lot more systems and weapons, and when something still doesn't fit, the server says so and won't load the data. Before, it quietly cut the ship down to size, or gave you a gun that never fired. Ships from the big mods aren't playable here yet. If you've written a module for the server, build it again: one made for the older version is turned away at the door.

> We've known the word "warp_drive" for ten months. No ship in the game has ever answered to it.

> The original believes a player who names their own killer. This is one of the few places where we chose not to copy it.

> We've tried `--console` by hand on Windows only. On Linux it has had its commands from a script, and on a Mac nobody has typed into it yet. If you do, tell us how it went.

## pr 250 | merged | 2026-12-30T00:14Z | Room to maneuver
= Computer captains keep their distance like people do, a burning ship can still be hit, and a nebula hides you as it should. If you run a server, there's a first, experimental step toward modded games.

Our computer captains had a bad habit. They'd pick a fight, close in, and then all of them would sit in one big knot, bumping elbows. Two people in a real fight don't do that. They choose a distance that suits the ship and its guns, and when it gets too cozy, they open out again. So now the computer captains do the same.

! spacing-before.svg spacing-after.svg | Six computer captains, 90 seconds seen from above. The dot is where each one ended. Both pictures have the same scale.

They used to have another ship within 10 kilometers 34 percent of the time. Now it's 16. They land about 12 percent fewer torpedoes a minute, and yet their targets go down a little sooner. Dogfights still happen. They're just not a group hug any more.

Next, the ship that's already on fire. In the original, a dying ship is still a ship: beams burn her, and torpedoes chase her until she blows. Ours wrote her off the moment her hull gave out: beams let go of her, and torpedoes lost her. We flew it three times on each server, and she takes her hits now.

And if you like to lurk in a nebula: a ship inside one is seen at only half the usual range, by the computer captains and by the starbase. You still see out as far as ever. That's how the original does it, and it's exactly as unfair as it sounds.

Now for the people who fly with mods. A server can only host what it knows, and ours knew only the original game. There's a tool now that reads the modded game you have installed and writes down what the server needs: the ships, the weapons, the maps. It also tells you what it had to leave out. This is experimental, and no complete modded round has been shown yet. The server only knows a mod's ships roughly by shape, so it isn't exact about where a hit lands or when two ships touch.

If your mod has a mission our server can't make sense of, it says why and won't start it. Before, it quietly gave you a deathmatch instead.

> Nothing of any mod is in our project. The tool reads what's on your own disk, and the server runs none of the mod's scripts.

> We've also taken back some of our own results. A few sensor tests moved ships around by hand and looked too soon, and the original's sensors don't always keep up with that. Those checks are open again.

## milestone full-house | 2026-12-30T00:30Z | Every seat taken
= Fourteen computer captains and two people in one game. The server flew on, but both people's games froze, and that was the original's music again.

Sixteen seats, and somebody in every one of them. Fourteen were ours, two were people with the original game. Every 25 seconds or so another new ship came in, because somebody had just lost the old one.

A few minutes in, one of the two people's screens began to stutter. A fifth of a second. Half a second. Five seconds. Then 26, and after that it never came back. The other one stood still for a whole minute.

The first suspect was obvious: sixteen is a lot of ships. It was also the wrong one. We counted, and it was an old acquaintance: the music script. Every time somebody else gets a new ship, the original's music gives itself a little more to check. After a dozen or so, it's too busy to let you play. A full game doesn't cause that. It only gets you there in minutes.

The server didn't freeze, and we found nothing in it to repair. The trouble sits in the game on your own computer.

> We told you about this one before and said it happens in starbase games. That was too narrow. It happens in a plain deathmatch, too.

> If your game starts to hiccup in a busy match: as far as we can tell, the counting starts over when you get a new ship of your own. It's the only time we'll ever recommend losing one.

## pr 249 | merged | 2026-12-30T00:37Z | Show your work
= Nothing changes in the game. You can now look up every single thing we check against the original, and see how far we really are.

We keep saying that this server behaves like the original. Fair question from the back of the bridge: says who?

There are 344 things we want to be sure of, from how you join to what a torpedo does to a warp core. Each of them now has a page of its own. It says what we check, when it counts as passed, which test flights were flown and what came out. If the proof has gone stale, it says that too.

So here is where we stand, with the shields down. None of the 344 is final. 20 are ready for a release. 55 were closed once, but we've changed code they rest on, so they have to be shown again. The other 269 are still open.

And before anybody toasts the 20: not one of them is a real match, flown on both servers and compared. Ten were shown in other ways, and ten are things that can't happen in multiplayer at all. The flying ones all have to go out again.

That may look like a poor report card for a server you can already play on. It's a strict one. A check doesn't stay passed because it passed once. Touch the code under it, and it goes back in the queue.

> Nobody writes these pages by hand. They're made from the test records, and our own tests fail if a page and its records disagree. Not even the captain gets to round up.

> This change touches 380 files, and 374 of them were written by a machine. Please don't review them by hand. We value your eyesight.

## pr 251 | merged | 2026-12-30T02:52Z | Change the music
= The server keeps your game from freezing in a long fight, with nothing to install. Whoever runs a server can now also open it to 16 players.

Remember the freeze from the full house? A captain on the bridge had seen it before, and named it on sight: the original's own music, checking more and more every time somebody else gets a new ship, until the game stands still.

We had filed that under "not ours to mend". It sits in the game on your computer, and we don't touch your game. But a server is allowed to talk. So after each new ship it now sends one small message, one the original already understands, and the music starts its count from the beginning. Nothing to download, nothing to click.

We flew it six times. Three games with the message saw 32 to 39 new ships come in and never stopped for more than about a quarter of a second. Three games without it all froze.

Since then we've flown three more with the message, three hours each. The longest anybody's game stood still was 2.1 seconds.

It's switched on from the start. We haven't tried it in every mission yet, or with somebody joining halfway through. If you run a server and want the original's way, freeze and all, `--no-fresh-music` turns it off, or `fresh_music = false` in the settings file.

The full house itself is official, too. A server takes up to 16 players if its owner says so. Eight stays the default, as in the original's menu. We flew full games with original clients, and the scores came out the same on every screen.

Computer captains got two lessons in manners. They no longer come back to life on top of somebody else, and after a ram they stop spinning like a dropped coin.

Phasers now recharge by the same clock as the original's. And we have to correct our own chart of the nebula. We told you a ship inside is seen at half the usual range. It's stranger than that: each cloud has its own strength, and it matters how much of it lies between you. We copied that as it is, odd arithmetic included.

For people who fly with mods, still experimental: six maps that our server had begun to turn away load again, and the tool that reads your modded game understands more of what it finds. If you run a server and give it the same option twice with two different values, it now refuses to start. Before, it dropped one of them and didn't say which.

One quiet change for everybody: the server now introduces each player to the others under a made-up address. Your game never needed the real one, because everything goes through the server anyway.

> Known and different: leave a game and come straight back, and the original can take it badly. We saw crashes, players who weren't there, and newcomers turned away. Ours lets you back in after about 6 seconds. We're keeping that one.

## pr 252 | merged | 2026-12-30T04:01Z | Nobody took your chair
= A server can now bring its own computer captains, and they never take a player's seat. We also flew the tractor beam against the original.

An empty server is a sad place. You join, you look around, you leave, and the next person does the same five minutes later. So whoever runs a server can now give it a crew of its own: `--captains 6`, and six computer captains are out there flying when you arrive.

They don't sit in your chair. Players' seats stay players' seats, and the number in the server list counts people only. The one limit is the size of the game: people and computer captains together are at most 16. In team missions they fill up whichever side is short of hands.

They also know whose game it is. While they're alone, they fight, but no round ends. The first person through the door gets a fresh one, with a clean scoreboard, even if the last round was already over. If you were already in the round and drop out, it waits for you, and so does your score.

Then we spent a good while on the end of a tractor beam. In multiplayer it does one thing: it tows. We flew it on both servers with a ship ahead, astern and off to the side, close by and far off, round a turn, with somebody parked in the way, with two ships pulling at one, with broken emitters, and until the battery gave up. So far ours does what the original's does.

That includes the part nobody will like. The original's tow is weak. In our test the towing ship flew off, and the ship on the hook came along for about a seventh of the way. If you ever thought your beam was broken: no, that's the genuine article. And held with every system at full, it lasts about 100 seconds before the battery runs dry.

We also practiced leaving. Go, wait a minute, come back, and both servers take you in as if nothing had happened. Come straight back and the original still stumbles, in every one of nine tries. Ours let the player in, three times out of three.

> The beam isn't signed off yet. The exact distance where it lets go and a few rarer cases still have to be measured.

> Two notes from the test range. Our flight recorder used to look away the moment a ship died. Now it watches the wreck until it's gone, as the original's record does. And the original itself doesn't fly quite the same on every computer, so we only call something a difference when both flights were flown on the same machine. It's only fair to blame the ship once you've ruled out the dock.

## pr 253 | merged | 2026-12-30T04:56Z | The shape of things
= Experimental, for people who play with mods: a modded ship now has its real hull on our server, so shots land where the ship actually is.

Imagine fighting a ship you can only feel, not see. That was our server with a mod. It knew a ship's systems and roughly how big she was, but not her shape. So it aimed for the middle, and every torpedo ended up in the same unlucky compartment.

You can guess how that went. With BC Remastered, our test ship was lost to torpedoes after 43 seconds. On the original she lasts two minutes. (The 43 seconds are from a single run.)

Now the server knows her hull. If you run one with a mod, our setup tool reads the ships' shapes from the models in your own copy of the mod. It has done that for every ship in BC Remastered and in Orion Delta. Then we flew the same torpedo run again, three times on the original and three times on ours. Two minutes on both, about a second apart.

If a ship's shape can't be read, the server says so when it starts, and shots hit a plain box around her systems. Not pretty, but much better than the unlucky compartment.

Now the small print, in large letters. This is experimental. With the new hulls we've flown one attacker against one target, with torpedoes, in BC Remastered. Orion Delta's hulls are read, but haven't been in a fight yet. Phasers and collisions with the new hulls are still to come. And a mod's own scripts don't run on our server yet, so its special weapons don't work.

> Nothing of any mod is in our project, not a model and not a number. The shapes are worked out on your computer, from your files, and they stay there.

> The original's own ships already had their hulls. For them, nothing changes.

## pr 254 | merged | 2026-12-30T08:55Z | A name for every torpedo
= The original game can close without a word in a very long battle. We've found out why, and whoever runs a server can try a first remedy. It's experimental and switched off unless you ask for it. We also found the player number that locked people out for good.

You're two hours into the best fight of your life. No warning, no message, and then you're looking at your desktop.

If that has happened to you, it may not have been your computer. The original game carries a fault that has been waiting since 2002, and we've finally caught it in the act.

It goes like this. Whenever a torpedo or a pulse bolt appears, two of your bridge officers, Helm and Science, politely ask it for its name. Torpedoes don't have names. The game handles that awkward silence badly and loses a tiny bit of something it needs, every single time. After about 4,000 to 5,000 shots there's nothing left to lose, and the game is gone. Everybody's shots count, yours and theirs. Phasers don't. Nobody asks a phaser its name.

We saw it on the original server too, so it isn't something OpenBC brought along. In a monster battle with 32 computer captains it took about 20 minutes. In long games with five or six captains, eleven of our watching games closed after 80 to 150 minutes, and it looks like the same fault.

So what can a server do about it? Give the torpedoes names. The officers ask, the torpedo answers, and nothing is lost. If you run a server, you switch it on with `--named-shots-after 2000`.

There's a catch, and it's your ears. A shot that arrives with a name makes no launch sound. So we name the ones you'd miss least first:

From the start: other ships' single torpedoes, which never had a launch sound in the original anyway, and every bolt of a pulse salvo except the first. You hear a salvo as one shot, a little quieter.

Once your game has been through 2,000 shots without a name: everything else too, except what's aimed at you or fired from close by. Those you still hear, and they still count.

Your own shots always sound, and always use up a little. So it buys time, it isn't a cure.

We flew it with 14 computer captains and two players who never let go of the trigger, three games with it and three without. Without it, every player's game closed after 28 to 35 minutes. With it, the Bird of Prey lasted 74 to 78, and the Sovereign was still flying when we stopped at 101. Those flights went fully silent after 3,500 shots. We've taken that out since, because nobody should be hunted by a ship they can't hear; by our reckoning it costs the Bird of Prey two to five minutes.

Does a shot with a name still hit? We asked that separately: six games with it, six without, some 3,200 shots each. They hit just as often.

Nobody has listened to it yet, though, so it's off until somebody with ears has.

And one more, found on the way. Our server gives every newcomer a number, and the 91st since it started got number 92. Whoever drew it could knock as long as they liked. The server mistook everything they said for somebody browsing the server list, answered politely, and showed them the door after 45 seconds. After that it hit one newcomer in every 109. The original never hands that number out. It must have known something. Now ours doesn't either.

> Until then, the simple advice for a long evening: close the game and start it again now and then. It starts counting from the beginning. Leaving the match and coming back isn't enough: we tried it twice, and it doesn't bring back what was lost. A new round doesn't either.

> We also watched what happens when one phaser bank runs dry and the next takes over. Ours does it the way the original does. Nothing to change, and we wish we could write that sentence more often.

## pr 256 255 258 | merged | 2026-12-30T09:38Z | The manual
= There's a proper manual now: how to start, how to play with friends, and how to run your own server.

Every ship has a manual. Most crews find it years later, under the captain's chair, still in its wrapping. We'd like you to find this one sooner.

It starts where you do: a first game with friends, and what to do when something won't work. If you'd like to run a server, it takes you from the first start on Windows or Linux to getting her back on her feet after a bad night. And if you're the kind of person who opens panels to see what's behind them, there are short pages, with pictures, on how it all works.

The engineers got a shelf of their own: a paper for each big question, such as how the server decides who hit whom, and the language the game speaks, sorted by subject.

It came aboard in three parts, and the last one brought a new front page, every option and file looked up in one place, how we test and what we accept as proof, and a corner each for people who build mods and people who'd like to help.

> The honest label on the box: nobody who's new to hosting has followed the guides yet. If you're the first and you get stuck, the guide is wrong, not you. Please tell us where.

> Nobody has run a server on macOS by hand yet either.

## pr 259 | merged | 2026-12-30T09:51Z | Good manners
= Joining should no longer freeze your game, or crash the game of somebody already aboard. Lowered shields cost power as they should, and the right person gets to restart a round.

Good manners matter on a starship, and the first rule is to let people get through the door.

If somebody else's ship appeared at just the wrong moment while you were loading, your game tripped over it. Full screen, it picked itself up and went on. In a window it stopped at its error console and waited there for good. It didn't take a crowd: one ship was enough. We went through our recorded joins. Of 25 where a ship turned up at that moment, about half froze. Of nearly 18,000 where none did, not one.

From what we read in the original's code, it sends those ships too. Ours now lets you get in first, and then tells you about all the ships at once.

Then we tried the door again. Twelve joins into a game with 14 computer captains who kept coming back, and three into one with 120. All 15 got in. In 11 of them ships appeared while the player was still loading, the very thing that used to freeze about every second game. And everybody ended up seeing exactly the ships the server had.

The next rule is about introductions. When a new officer steps onto the bridge, you hear who they are first and that they've joined second. The original doesn't always manage that order. Now and then the notice overtakes the introduction, your game looks up somebody it has never heard of, and it crashes. Our server now holds the notice back until your game has the introduction in hand.

We fixed the goodbyes too. If your game stood still for a long time and then says farewell to a server that has already given up on it, it gets an answer, as it does from the original, and knows at once that it's out. Nobody should have to say goodbye to an empty room.

Then there's the shields. Going to green alert lowers them, but on the original they go on drawing power, and now they do on ours. If you've been doing that to fill your batteries, we're sorry: on our server it worked far too well. Turning the shields' power down to nothing still helps, on both.

And who may restart a round? The player who has been there longest, and never a computer captain. They have enough power as it is.

If you run a server, the log now names a player who has left as the one who fired their torpedoes, instead of blaming the server, and it writes down the final score before a new round wipes the board.

> We haven't looked for the same fault in missions that come with mods.

> We haven't checked the shield changes in games that drew their picture on a screen, and we haven't tried lowering them from the engineering panel. The original game shows its Restart button only to the host, so on a dedicated server you won't see one.

> In mission control, battles whose server sent us no telemetry can be watched too. Ships are dots there, not arrows, because nobody wrote down which way they were facing.

## pr 260 | merged | 2026-12-30T10:41Z | Two steps back
= Nothing changes in the game. We've got stricter about our own proof, so fewer checks count as passed than yesterday, and the manual got its first corrections.

Every captain knows the report that says all systems green because nobody looked at the lamp.

Most of our test flights happen in the dark: the original game runs, but it doesn't draw a picture. That's faster, and we can fly far more of them. But a game that draws has more to do, and now and then something comes out differently. So each flight in our records now says whether anybody could have seen it. A flight in the dark only counts as proof where we've shown that the picture makes no difference.

Seven checks that we'd called passed didn't survive that rule and are open again. That leaves 73 of 347 closed. Before, it was 79 of 344. We could have kept quiet about it, but then why keep a log?

It isn't all backwards. 167 flights joined the records, 1,123 in all: shields, tractor beams, what a newcomer sees, and what happens when a torpedo hits after the one who fired it has left.

The manual got its first round of red ink, too: 28 corrections, some of them commands that didn't work the way we'd written them. If you tried one and doubted yourself, it was us.

> An idea waits for a decision: if your game crashes and you come straight back, a full server could let you in again after 15 seconds. Today it keeps your old seat for 45 and turns you away until then.

## pr 261 | merged | 2026-12-30T12:10Z | Read the label
= Nothing changes in the game. Our test pages now say what they rest on, our tools stopped dropping things, and every command in the manual has been checked.

A sickbay can have the best medicine in the quadrant. If the bottle has no label, nobody should drink it.

So we've been writing labels. 45 of our check pages rest on flights that ran without a picture, where we haven't yet shown that it makes no difference. Each of them now says so, right above the proof, in plain words. None of the 45 was counted as passed, and that's how it stays until we've looked.

Then we went after the things that fall off the table at night. A test machine with a full disk now holds on to its recording. A very long recording travels in parts. And a test player who finds the server full waits a moment and knocks again, instead of going home in a huff.

Remember the red ink in the manual? We got tired of finding those mistakes by reading. Now a test takes every command the manual shows and checks that the program and its options exist. It found six more on its first day. Humbling, but that's what it's for.

> Mission control had two labels of its own to fix. The page on data delivery said "in the last day" and saw only a small part of it: 135 flights of 5,839. And it now tells you when the newest flights haven't been loaded yet.

## pr 262 | merged | 2026-12-30T13:16Z | Mind the distance
= Phasers hit at full strength far away again. After a crash you're back in a full server much sooner, and somebody leaving can't trip up a player who is still loading.

A phaser beam has a long way to go, and it gets weaker as it goes. That's as it should be. But how long is the way?

The original measures to where the beam meets something: your shield, or your hull. Ours measured to the point it was aimed at, somewhere inside the ship. That's further, so the beam arrived too weak. At 90 units, about 16 km, it was 6 percent on a Sovereign and 11 on a Warbird. At half that distance there was nothing to notice. It had been like that since February. If your long shots felt a little tired: they were.

Then the door again. Your game crashes in a full server, you start it up as fast as you can, and there's somebody in your chair. It's you. The server kept your old seat for 45 seconds and turned you away until then. Now it lets you back in after about 17, as long as you spell your name the same. Your score stays yours, and your old ship counts as lost. A seat whose player is still talking to the server is never touched. We tried it nine times, also with a stranger at the door and with two games on one computer, and everybody ended up where they belonged.

And one more way to trip at the door. We mended the ships that appeared while you were loading. A player who leaves at that moment sets off the same fault. We first found it by reading the original's scripts. Then we had somebody leave at just the wrong moment, on purpose, again and again. Without the repair, 11 of 14 games froze. With it, none of 16. Now you hear about a leaver once you're in.

If you run a server: a ship file that can't be read now stops the start, and the message says which one and why. Until now the server flew on without it, and that ship's shots reached nobody. And if you stop the server while it's still loading, it goes quietly.

> 11 of 14 isn't how often this happens to you. We aimed for the worst moment. In 9 of the 14 we slowed the connection down to hit it, and all 9 froze. Of the 5 we left alone, 2 did. All of these joins were flown without a picture. We haven't repeated them with games that draw.

> Two small ones about cloaks: coming out of one no longer puts a point on an empty shield, and low power ends a cloak a little earlier, as on the original. With today's numbers you won't notice either.

## milestone big-games | 2026-12-30T13:25Z | A hundred and twenty captains
= We wanted to know how big a battle the server can carry. With 64 computer captains it held on all three machines we tried, once the third one ran the right version. With 120 it only just missed our limit, and the original game gave in first.

A game of Bridge Commander has sixteen seats. That's plenty for an evening, and nowhere near enough to find out what a server is made of. So in the test yard we took the number off the door.

First came 64 computer captains, for an hour, with two original games watching. Every captain flew, every captain fired, and about six ships a minute went up in smoke. On two machines the server hardly noticed. On a third it fell behind: about one step in nine came late. That machine runs Linux, and we had given it the Windows server and a translator. So we gave it our Linux server instead, and in a quarter of an hour not one step was late.

Then 120. All of them came in and flew. We want fewer than one step in a thousand to be late, and here it was a little over two. Close, but a miss is a miss.

The first to give in was the original game. It went from 52 pictures a second down to 13, stood still for up to ten seconds at a time, and closed after 61 minutes. We can hardly blame it. Nobody in 2002 told it about 120 starships.

> If you host on Linux, use the Linux server. It needed 5 to 6 milliseconds a step where the translated one needed about 14. That comparison was shorter than the big test, and no original game was connected.

> This is a test of strength, not a new game mode. A normal game still holds sixteen, people and computer captains together.

## pr 263 | merged | 2026-12-30T16:42Z | The ship in between
= A phaser beam that hits another ship on the way now loses strength by the distance to that ship. The rest is test records and sturdier tests.

You aim at a Warbird far away, and somebody blunders into your beam. How much does it hurt them? In the original that depends on how far away they are. Ours went by the distance to the Warbird you were aiming at. Now it's the blunderer who counts. It shows when the ship you're aiming at is far away, and mostly to whoever flew into the beam: they got off about a quarter too lightly.

The rest was patient work with two servers side by side: ours and the original.

Near the seams of a Warbird's shield, the same side takes the hit on both. Disabled phasers and a disabled shield generator behave alike. A destroyed system stays destroyed, and no repair crew brings it back. And a tractor beam lets go when the sensors go off, and takes hold again when they're back.

None of that closes a check yet. It's still 74 of 347. These flights had no picture, and some checks want more than one look.

> When this went in, we had only calculated the beam with a ship in between. We've flown it since, with three ships, three times on each server and without a picture. The ship in the way took 13.8 percent of its shields on the original and 14.0 on ours. Before, it was 10.6.

> Our own tests embarrassed us three times this morning. One lost patience with a slow machine. Two took a packet that wasn't meant for them for the server's answer, one of them mail for a guest who had already left, and declared the server broken. The server was fine.

## pr 265 | merged | 2026-12-30T17:34Z | Leave the wrecks alone
= Starting another round no longer crashes a player's game. And whoever runs a server can offer players our own small script against the original's crash in long battles. That offer is off unless they switch it on.

The round is over, somebody calls for another, and one of the captains is gone. Not beaten, just gone. Their game had crashed.

That one was on us. When a round started again, our server tidied up and had the old round's ships taken away. Very neat, and exactly wrong: a player's game could still be busy with its display of those ships, and fall over. The original leaves them alone. So now we do too. Before, 7 of 12 test flights lost somebody's game, with eight restarts in each. Since then we've done 96 restarts in 12 flights, and nobody went missing.

The other crash is an old acquaintance. In the original, every torpedo and every pulse bolt uses up a little of something that never comes back, and when it's gone, so is your game. We can't change your copy from out here. But the original has a way for a server to hand a player a file, and it asks you first. So a server can now offer you a small script of our own.

Say OK, and shots stop using it up. Say Cancel, and you're put out once; join again under the same name, and you're in without it. Then, after a couple of thousand shots, distant ones go silent to spare your game, and a warning on the screen tells you that it may close soon.

The box that asks you is the original's own, written long ago for any file from any server. It recommends Cancel. We can't change the words, so there's a page that shows the box and says what the file does, and all of the script is there to read.

> What the script doesn't do yet: when you get a new ship, your game still loses about one for every shot in the air at that moment. It goes far more slowly, but it still goes. So we don't call it cured.

> The restarts were flown at normal speed, but without a picture. We haven't tried them with games that draw.

> A smaller one: on a server that had stood empty for over an hour, a burning wreck could keep a seat to itself. It has given it up.

## pr 266 | merged | 2026-12-30T18:44Z | Shields up at the door
= A server now stands up better to nonsense, floods and people who begin to join and never finish.

Every starbase gets them sooner or later. Somebody hails you in gibberish. Somebody hails you a thousand times. And somebody asks for a berth, gets halfway through the airlock, and just stands there.

None of that should bother the captains who came to fly. So the door has become sturdier.

If you're one of them, you should notice nothing. We had original games join four times with the change and four times without it. Nobody was thrown out who shouldn't have been, and nobody was turned away.

> That's all we'll say about this one. A door is no better for having its lock described.

## milestone three-long-fights | 2026-12-30T17:49Z | Three captains, three long fights
= Three times, three original games flew among 64 computer captains. The one without our small script closed after about 8 to 9 minutes. The two with it flew the full hour, every time.

The original game has an old fault: every torpedo and every pulse bolt uses up a little of something it never gets back, and when that's gone, the game closes. Our server can offer players a small script against it. But does it help when things get really loud?

So we sent three original games into the biggest brawl we have. Two said OK to the script, one said Cancel. Then we did it again, and once more, and each time a different one said Cancel.

Three times, the one who had said Cancel was gone before the tea was cold. The other two were still flying after an hour, with more than 24,000 shots gone by.

> We don't call it cured. When a player gets a new ship, the game still loses about one for every shot in the air at that moment. In these fights that was a small part of what it had.

> This was the first version of the script, and the games ran without a picture. A server only offers it if its host turns that on.

## pr 267 | merged | 2026-12-30T19:39Z | Same crew, new stars
= A server can change the map after every round, and everybody stays aboard. Computer captains mind their manners, and whoever runs a server can look after it from afar.

Winning in the same nebula for the ninth time gets old. The original has no way to play another map each round. Now a server can go through a list of maps, one each round, and you stay in the game while the stars change around you. We flew it through all nine maps and back again, with two original games and eight computer captains. It's off unless the owner turns it on.

Then we tried to catch it out. The map changed 18 times with three original games aboard, somebody still flying as it did. In one more flight, somebody joined at the very moment of the change, five times over. Everybody came through.

There's one catch. The original's clock runs too fast after a change of map. So your game isn't sent a time limit then, and the server tells you in the chat how long is left.

The computer captains have been to finishing school. In team games they split evenly and fire only at the other side. In Federation against Non-Federation they fly the ships of their own side. Nobody turns up in a freighter any more. They have names now, too, so you'll know who it was: say hello to Captain Arden and Captain Brisco. And on Albirea and Poseidon you can finally see them, which makes it a fairer fight.

If you run a server, you can now send messages, remove or ban somebody, start a new round, change the number of captains or announce a shutdown, all without sitting in front of it. It's off until you set it up, and then only the server's own computer can reach it, unless you say otherwise.

> The script against the crash in long battles, still off unless a server's owner offers it, now also puts a large reserve by. We tried the reserve on its own among 64 computer captains: two original games flew the hour with it, and the one without closed after about 9 minutes. That's one flight, without a picture, and longer ones are still to come. So we still don't call it cured.

> All the flights with a change of map ran without a picture. So did a longer one, with eight original games and eight computer captains: three rounds of Deathmatch, 20 minutes each, and nobody lost. That was one run, on a slightly older version, before the new maps and the captains' new manners.

> Grazing shots: ours counts some hits that the original misses. We've measured it and written it down. It isn't mended yet.

## pr 268 | merged | 2026-12-30T21:55Z | There and back again
= You can warp between the places of Albirea and Poseidon, fight there and come home alive. And if a round ends or begins while you're in warp, your game no longer freezes.

Albirea has three places to be, Poseidon has two, and your helm has always known the way. On our server the trip out was fine. It was the trip home that killed you: the server still had you flying past the planets of the place you'd left, and one of them got in the way. Three times out of three. Now you come home in one piece.

While you're away, you're away. A torpedo that was after you misses, and a phaser held on you stops counting. Everybody is told when you arrive. Somebody who joins meanwhile sees you where you really are. On the original they see you where you started, and can't hit you.

The computer captains had to learn it too. They used to hang on to a target that had long since left. Now they let go, and when you come back, so do they.

Then we found something older. If a new round starts while you're between two places, the original loses its footing, and about ten seconds later your game stops for good. We tried it three times on an original server, and it stopped three times. It did on ours, too. The same happens when the time runs out while you're in warp. So now a new round waits until nobody is in warp, and if the round ends while you are, you hear of it ten seconds after you arrive. We flew both again, three times each, and every game kept going.

One small thing for long battles. An owner can have the server send some distant shots without their sound, so that the original's crash comes much later. If they do, your game now tells you so, once. You aren't going deaf.

If you run a server: big ships crowded together cost it about half the time they did. With computer captains aboard, the match clock starts over when the last person leaves, so nobody arrives in a match that has been running for days. And the readme in the download now says how to tell that the server is ready, which port to forward and how to stop it.

> Yes, somebody could keep a round waiting by warping back and forth forever. After a minute and a half they're told, and then they're removed. They can come straight back in.

> Almost all of these warps were flown without a picture. We haven't yet compared one with the original on a drawn screen.

> We also played whole team matches to a winner, three on each server in two of the team modes. The same side won, with the same messages. The points differ a little from one match to the next on the original as well, so we haven't judged those.

## pr 269 | merged | 2026-12-30T23:03Z | Would you mind not warping?
= If you warp while a new round is waiting, the server now asks you nicely before it does anything else. And six more things are shown to match the original.

This afternoon we taught new rounds to wait until nobody is in warp. We also said what happens to somebody who warps back and forth and keeps everybody waiting: after a minute and a half, out they go. Then we read our own rule again, and it was a bit quick on the trigger. Two warps were enough. You could do that without knowing that anybody was waiting for you.

So now you're asked first. After 45 seconds everybody gets one line in the chat: please don't warp until the round starts. Only somebody who reads that, waits ten seconds or more and sets off anyway can be shown the airlock, and only if the round is still waiting after a minute and a half.

Meanwhile the lab ticked off six more checks against the original. Among them are who gets the last free seat when two arrive at once, what happens when several players turn up under the same name, and where a hit lands on a ship that's turning.

> Nobody has been shown the airlock with a real game yet. That part has only been through our own tests.

> One of the six is a phaser handed from one bank to the next. In two of its five pairs the picture alone didn't settle it. We've written those two down as undecided.

## pr 270 | merged | 2026-12-31T00:44Z | The whole chart at once
= A server can now have all nine maps open at the same time. Set a course, engage, and you're in another system, in the same match.

Until now a match had one map, and the stars you started under were the stars you were stuck with. Your helm has had a Set Course menu all along. It just never had many places to go.

Now it can. If the owner turns it on, everybody starts in Space, and from there all nine maps are in your warp menu, twelve places in all. You need no patch and no new files. You see and fight whoever is in the same place as you, and the score counts for everybody, wherever they are. Lose your ship, or start a new round, and you're back in Space.

Nine maps are a lot of room to be lonely in. So the computer captains go where the people are. Their next ship starts near somebody, and one who's left alone warps after you. Some always stay in Space, so there's company when you begin again. In our tests, somebody alone in an empty place usually had a captain on the doorstep in about half a minute.

Then there was the matter of the planets. The original doesn't look where it puts you down. By our sums, on one of the maps 44 of 100 arrivals would end inside a planet. So while your ship is still flying in, no planet or sun can destroy it. Torpedoes still can.

Something for every server, too: nothing destroys your ship in the first two seconds after a warp, as on the original. And the computer captains now start where a player would, somewhere near the middle, instead of lined up in a row like cadets.

If you look for games on the web, the lists can now show the mode in words and the name of the map. Computer captains are no longer listed as players. An empty server used to look as if somebody was home.

> We flew two long matches with three original games and eight computer captains, 40 and 44 minutes, without a picture. Nothing crashed and nobody was thrown out. Both flew before the last changes. Four shorter ones with those brought 152 arrivals, and nobody died on the way in.

> Since then we've flown the full hour, on a version shortly before the finished one: 62 minutes, three original games, eight computer captains, still without a picture. Three rounds ran out and the next one began each time. Nothing crashed and nobody was thrown out. The three players arrived somewhere 58 times and lost no ship on the way in.

> Two things to know. Very rarely, your own game loses track of where your ship is at the end of a warp. The original's server has that too. Warp again, and it's back. And right beside the sun of Star System, Warp doesn't start, on the original either. Fly away from the sun first.

> What the web lists show has been through our tests, but we haven't looked at it on a real list yet.

## pr 271 | merged | 2026-12-31T02:10Z | The show goes on without you
= On a server that changes maps, rounds now go on while no people are there, so you don't always arrive on the same map. If your ship gets lost at the end of a warp, the server helps. And computer captains fly around planets.

If nobody watches a battle, does it still happen? Until now, not really. An empty server stopped the clock and waited for its first guest, so whoever came first always found the same map and a fresh round.

Now, on a server with computer captains and a list of maps, the round runs out and the next one begins on the next map, whether you're there or not. You walk in on whatever is going on, with whatever time is left. If the owner has picked just one map, nothing changes, and the first person in still gets a whole round.

Next, the ship that isn't anywhere. Very rarely, your own game loses track of where your ship is as it comes out of warp. The original does that too, and it leaves you to work it out by yourself. Now the server notices, and after about three seconds it tells you in the chat what to do. Usually that's: warp again. If your ship is still nowhere 20 seconds later, the server takes it back and you pick a new one. That costs you nothing, unless somebody had already hit you. Then it counts as a loss, and they get the points.

And we need to talk about the captains. In the long flight with every map open, computer captains flew into a moon four times and into the sun twice. They had their eyes on the target, and there was a moon in between. They've been sent back to navigation class, and now they go around, even where two planets stand close together.

> We joined rounds that had been running without people in 12 test flights: in the middle, in the last seconds, in the break, and while the map was changing. Everybody got in and got a ship. The lost ship is too rare to wait for, so we made it happen on purpose, in six flights. All of these ran without a picture.

> Do the captains really go around now? We counted, with twelve of our own test pilots on all nine maps, three hours of game time before the change and three after. Before, 33 of 306 ships ended in a planet, a moon or a sun. After, none of 279 did. Then we corrected one more thing and flew only one of the maps again, for an hour and a half: none of 161.

> Those were test pilots, on our server, at eight times the speed, with no original game and no picture. The captains that live on the server itself haven't been counted since. So we won't promise that nobody ever hits a moon again.

## pr 272 | merged | 2026-12-31T04:58Z | Time, on screen
= The time left in the round now stands in the corner of your screen, in the game's own clock. And a server checks its data against the data's own list. If a file is missing, it names it instead of starting anyway.

"How long have we got?" is a fair question on any bridge. The game you already have can answer it: there's a clock for it in the top right corner, and in a match hosted by the original, it runs. Ours never started it. We told you the time in the chat, where it scrolled away between two insults.

Now it's up there, where you'd look for it. It works on a server that stays on one map, and on one that has the whole chart open.

On a server that changes maps, you still get the time in the chat. That's on purpose. After a change of map, the original leaves its old clock on the screen, stopped. A wrong clock is worse than no clock, so there we don't start one.

Next, engineering. A server's data comes with a list of what should be aboard: the ships, the weapons, the maps. If one of those files had gone missing, the server could start anyway, sometimes without a word. Now it checks the list first. If something on it isn't there, it stays in dock and tells you what's missing. And on Windows, a server could start on a port that another program was already partly using. Everything looked fine, except that some players never got through. Now it only starts if it has the port to itself.

If you'd like to host a match yourself, there's now a ready-made folder for running a server in a container on Linux. It covers starting it, updating it, going back to the version before and seeing how it's doing. The hosting guide says when it's worth using.

> The clock was flown with original games, and we looked at it on the screen, on a server with every map open. For a server that changes maps, the games' own records show that no clock starts. We have no picture of that one.

> The server can only miss what's on the list. If you use data whose list leaves out one of the original's maps, the server still starts on that map, with a warning in its log. Ships and shots then fly straight through whatever is on it. The data in our download lists all of them.

> There's one way to get a stopped clock after all. If the owner of a one-map server lines up a different map, the old clock stays on your screen until you leave and join again. The time comes in the chat from then on.

> Our test pilots misjudged how fast a moving ship was when they first saw it. If they bumped into it straight away, their own ship could end up nowhere at all, and the server had to take it back. They read it right now. Your game always did.

## pr 273 | merged | 2026-12-31T05:08Z | Strange new torpedoes
= Experimental, for people who play with mods: our server can now run the special weapons of BC Remastered and Orion Delta. There's no modded server to join yet, and we're still comparing these weapons with the original's server.

In a mod, a torpedo often comes with instructions of its own: go through the shields, upset the reactor, stop the engines. Those instructions are a small script, and until now our server didn't read it. The torpedo hit, it hurt, and the clever part was lost.

Now the server can run the script itself, from the owner's own copy of the mod. It's off unless the owner turns it on, and it's picky. It runs only the scripts it knows, from BC Remastered 1.2.3 and Orion Delta RC4.1. If it finds another one, it names the file and doesn't start, unless the owner insists. A script that takes too long is stopped, and what it had half done is undone.

The ships of both mods have been to the yard too. They're the right size now. And they draw power as they should, which they didn't: if a modded ship had its shields down, or was under cloak, the shields didn't charge up again on our server. The ships of the original game never had that trouble.

Something for everybody, mods or not. The original game stops working after a very large number of torpedoes, so an owner can have our server send some distant shots without their sound. For that it counts what your game has heard. An owner with several servers on one computer can now let them share that count, so it comes along when you move from one to the next. It holds no names and no readable addresses, and it's forgotten after eight hours.

> Which of these weapons do the same on both servers? We don't know yet. Those flights are going on now. One difference is already known, and we're keeping it: a mod's bolts that steer always hit on our server, while the original's loses some of them.

> If you've set up a server with one of these mods, run the setup tool again. The data it made before has the shield fault in it.

> The shared count can be fooled. About one restarted game in 17 is taken for the one before it, and then hears fewer distant shots than it could, until you restart it again.

> Nothing of any mod is in our project. The scripts stay on the owner's computer, and ours only knows how to recognize them.

## pr 274 | merged | 2026-12-31T05:18Z | Somebody's in my chair, part two
= If your game crashes, you now get back in even when every seat on the server is taken, computer captains included. And a map can have stations that everybody sees alike.

We've told you about the chair before. Your game crashes, you hurry back, and the server is keeping your seat for somebody who has gone quiet. That somebody is you. We mended that yesterday morning, and we thought we were done.

We weren't. To find out who was knocking, the server had to offer them a seat first. With eight people and eight computer captains aboard there isn't one left to offer. So on the fullest servers, you still stood outside for 45 seconds.

Now it asks your name at the door. If it's yours, and it's your old seat that has gone quiet, in you come. Spell your name the same as before, and give it a moment: a seat has to be quiet for 15 seconds before the server believes that you're gone. Most games take longer than that to start anyway. Anybody else who knocks meanwhile hears that the server is full, as before.

Next, something for later. A map can now have ships of its own, such as an outpost. The server looks after them, so everybody sees the same one, with the same damage. You can shoot at it and destroy it, but you can't fly off with it. No map uses this yet. The starbase in the original's own mission works as it always has.

If you run a server and have it record its battles, a recording now stops at 4 GB and says so. Until now it went on until the disk was nearly full. You can set another size.

> We tried the door with eight players and eight captains aboard. The crashed game was back after 22, 36 and 44 seconds, on the first try each time.

> Then we had two games crash at the same moment, eight times. Seven times both got back in. Once, one of the two was turned away, and we don't know why yet.

> For the people who play with mods: some mods put a station into every player's game separately. Our server now tells each game to drop its own copy, so that only the shared one is left. We haven't shown that with an original game yet. And a mod's map that comes out different on every computer is now left out, because you'd each be flying around different planets.

## pr 275 | merged | 2026-12-31T05:32Z | Make an entrance
= When a ship warps in, you now see it fly in to where it arrives. Before, it stood in the middle of the map for three or four seconds first.

Coming out of warp ought to look like something. A flash, a streak, and there she is. On our server there she was, all right: parked in the exact middle of the map, not moving, for three or four seconds. Then she was suddenly somewhere else.

It wasn't the pilot's fault. While your game flies you in, it doesn't yet say where you are. It sends three zeros, and three zeros happen to be the middle of the map. The original's server knows better. It doesn't pass that on, and flies the ship in by itself until your game has caught up. Ours believed every word, and told everybody.

Now ours doesn't pass it on either. Your game says where you're headed as you go to warp, so the server knows where to bring you in. Two seconds of flight, and you're there. As soon as your game says where you really are, it has the helm again.

This was more than an ugly entrance. If somebody's game lost sight of your ship and asked for it in just those seconds, it could be handed your ship right on top of its own. In our test, that cost a ship three times out of three. Now it's three out of three without a scratch.

You'll see it wherever you can warp: with all nine maps open, and between the places of Albirea and Poseidon.

> We flew two warp scenes with original games, three times each. No ship stood in the middle after it arrived, and none collided. These flights came just before the change was joined with the two before it. The joined version has been through all our tests, but hasn't flown them again.

> Two things no flight has shown yet: what somebody sees who joins in the very seconds a ship arrives, and what happens if you shoot at a ship as it comes in. For the first we only have a test of our own.

> It isn't a perfect entrance yet. Your own game starts its fly-in about three seconds after the server has brought you in. So the others see you arrive, slip back and arrive once more. On the original they see you shoot thousands of units past your goal first. We've left that part out.

> And one older fault is still open. If you join while a ship is still in warp, your game is told that it's in the middle of the map.

## pr 276 | merged | 2026-12-31T06:27Z | Check the checklist
= We read our own test records again, and some promised more than our tests hold. So there are new tests, and one check we had called done is open again. The server also knows ten kinds of stations now, though you won't meet them on a map yet.

A captain who signs every report without reading it will be fine, right up to the day it matters. So before these results went into the log, somebody read them who hadn't written them.

It paid off. Some records said a message reaches everybody else. Our own tests tried that with two players, and with two players "everybody else" is one person. Now they try it with three, for shots, orders, chat and team chat.

And one check went back on the pile: how a match is told that it's over. The record said the original passes on a player's own word that the game has ended. It doesn't. We had counted some of the server's own messages as the player's. Our server was right all along, it was the paperwork that wasn't. It stays open until somebody has read the corrected half once more.

Then the stations. Bridge Commander is full of them: outposts, drydocks, relay stations. You mostly know them from the single-player missions. Before our server can put one on a map, it has to know how it's built, down to the number of each part. Get one number wrong, and the first player to join beside it is left without a ship. We know, because ours were wrong. So we measured ten kinds in a running original game: nine new ones, and the starbase we already had.

The evening's flights brought good news too. A ship turns as far at full speed as it does standing still, on both servers. The game's own tactical orders fly and fire your ship alike on both. And two players on slow connections see each other equally late, whichever server they're on.

> About those turns: our earlier recordings said "at full speed", and they weren't. The ship had rammed another one on the way, lost part of its engines and limped through the rest at half speed. The new flight has nobody in the way.

> All of these flights ran without a picture.

> Two differences wait for a decision. Ours holds a new ship back from a player who is still loading. And if you join after a round has started over, the original's server can hand you ships left over from the round before. Ours doesn't.

## pr 277 | merged | 2026-12-31T06:38Z | Mind the gap
= Nine kinds of stations now have their real shape on our server, holes included. You can't fly to one yet: no map has them.

Until now, a station was a box to our server. Shoot at the empty space between two of its arms, and you'd have hit something that isn't there.

So we measured nine kinds in a running original game, the same way we once measured the ships. The Cardassian starbase is the best of them. It's open right through the middle, and a well-aimed shot can go in on one side and out on the other.

We also looked at batteries. Say a ship is running its batteries flat, and somebody joins in the middle of it. Do they see how much is really left? They do, on our server as on the original's: within one percent of what the ship's own captain reads, in all six pairs we flew.

> Nobody has fired at one of these stations in a real game yet. Our tests send lines through their shape, and that's all so far.

> How quickly the newcomer has the right battery reading isn't measured, so that check stays open.

## pr 279 | merged | 2026-12-31T07:26Z | Hold the line, please
= If your game takes long to check its files, it no longer gives up on the server while you're joining. And a ship that warps in now arrives once, not twice.

When you join, your game and the server go through your files together. On a slow computer that can take a while. Meanwhile the server waited politely and said nothing. But a game that hears nothing from a server for 45 seconds takes it for dead and hangs up. So the server was being patient, and your game thought it had been left alone.

Now the server says "still here" every so often, from the first check on.

Then the double entrance. In our last word on warping we had to admit that the others see you arrive, slip back and arrive once more. We didn't like it either. Now the server brings you in, and there you stay. In three flights, from the fifth second on, the ship stayed within 5 units of where it was headed.

And there's news about the clock. On servers that change maps, the time left comes in the chat, because the original starts another countdown with every new map. Its clock then runs faster and faster, and the old one stays on the screen. Our small script for players, the one against the crash in long battles, now has a second part that mends this. With it, the clock is right through every change of map. It's off unless the owner of a server turns it on. Then your game asks you first. If you say no, it leaves the server once. Join again under the same name, and you're in without the script, get the time in the chat as before, and aren't asked again while the server runs.

> We couldn't make a file check slow on purpose. We found the fault with the box that offers you our script: leave it unanswered, and six games out of six hung up after 46 seconds. Now they stay. But not forever: if you never answer, the server lets you go after two minutes.

> The single entrance has a price. For about three seconds, the server counts you as already there, while on your own screen you're still flying in, up to 700 units behind. A shot at you in that moment is judged by where the server has you. We haven't flown any shots to see how that feels.

> The clock was flown with original games through ten changes of map: with the script accepted, refused and already there.

> Also from the lab: a shield that's shot down stays at about 10 percent on both servers, and further hits go through to the ship. Somebody who joins just then is told the right value. Three pairs of flights, all alike.

## pr 280 | merged | 2026-12-31T07:36Z | Seventy-five new places
= An owner can now open 21 systems from the single-player game to everybody: 75 more places to warp to, in one match. On such a server you have to accept our small script, or you can't play there. It's off unless the owner turns it on.

If you've played the campaign, you know these stars. Biranu. Tezle. Riha. Omega Draconis. You went there once, alone, because the story sent you. Then the story moved on, and nobody has fought there since.

Now you can go back, and bring company. The new systems stand in your warp menu beside all nine multiplayer maps, in the same match. The files have been on your disk since the day you installed the game. It just never loads them when you play with others.

That's what the script is for, the same one we offer against the crash in long battles. A server asks your game, and your game asks you. Here, for once, a no has a price: you're disconnected, and your game says "Disconnected." without telling you why. Come back, and you're asked again. If you don't answer at all, you're let go after two minutes.

We don't like turning people away at the door, so here's why we do. We let a game without the script into such a match, next to one that had it. In two of three tries, that game stopped for good. In the third, it showed a ship without a name.

On every other server nothing changes. If one offers you the script and you say no, your game leaves once there too. But join again under the same name, and you're in without it, and nobody asks a second time.

The server knows these places too. It has the measured positions of their planets and suns, so you can be hit, lose your ship and get a new one there as on any other map.

> When you join such a server, your game stands still once for about three seconds. It's loading all 21 systems. It hasn't crashed.

> Flown with original games: three said no and were disconnected. Three said yes and warped eight times each, and arrived every time. One never answered, was let go, came back, said yes and flew.

> What's missing is the furniture. Some of these systems have stations in the single-player game, and those aren't there yet.

## pr 278 281 | merged | 2026-12-31T09:39Z | Here they come. There they stay.
= Wave Defense from the Remastered mod runs on our server by the mod's own script. You can't really play it yet: the attackers appear, but they don't fly or fire. Experimental, and off unless the owner turns scripts on.

Red alert. Two ships have dropped in on the starbase we're guarding. Shields up, weapons hot, all hands to stations.

They haven't moved.

We checked the sensors. They're real. They have names, they're on everybody's screen, and they count if you shoot them down. They just don't do anything. It's the politest invasion in the history of the quadrant.

What does work is everything around them. In Wave Defense, ships attack a starbase in wave after wave, and the mod's own script decides when they come, how many, what they're worth and when it's all over. We didn't rewrite those rules. Our server now runs that script itself, and it does so only with files it knows by their fingerprint.

Two original games flew a whole round of it: the first wave, the fall of the starbase, the end, and a new round with its first wave. No crash, and no script error. The first ships came 12.6 seconds after the starbase. On the original's server it's 12.5.

Next, the attackers learn to fly and fire. Then we'll need those shields.

> Nobody shot the poor things in those flights, so with original games we've only seen the first wave on our server. The later waves have run in our own tests, with the mod's real script. There were two flights, on a version just before the last small changes, so this shows that it works, not that it's the same every time.

> One thing we do differently on purpose. When a new round starts, we take away the attackers left from the last one. On the original's server they stayed, the new round's first wave never came, and the host stood still. We saw that once.

> Two repairs came along, and they help without any mod too. If you join in the two seconds while another ship is arriving from warp, you now see it in the right place. Before, it was thrown thousands of units out and came to rest about 300 off. Six flights out of six were right after the change. And no ship is announced any more to a game that hasn't been told its mission yet, because the game's script would stop on that.

> From the library (#281): the guides now cover both the crash and the clock part of our script for players. They also say that joining by address always goes to port 22101, which we read in the game's own code. And 17 checks on single kinds of messages were flown again on a newer version and read by a second reader.

## pr 282 | merged | 2026-12-31T09:50Z | Mind the starbase
= When a station blows up, it now hurts the ships near it, as on the original. And if you join while somebody is in warp, their ship has its name when it arrives.

A starbase is a very large thing with a very large reactor. When one goes, you want to be somewhere else.

On our server, you could be right beside it. The station went up, and your shields didn't notice. We flew the same thing on the original's server, and there they noticed very much. The blast reaches out to twice the station's radius, and the closer you are, the more it takes. Shields first, if they're up. If they're down, your hull gets all of it.

Now both servers agree. With Starbase 12 at 230 units, each side of the shields lost between 1,330 and 1,338 points, on theirs and on ours. At 450 units it's just a nice view, on both.

You won't meet this on the original's own maps, because none of them has such a station. The starbase you attack or defend in the team mission is another matter: when it falls, the round is over, and there's no blast. This is for maps and mods that bring stations of their own.

The other repair is about names. Join on the original while somebody is in warp, and your game hears of their ship at once. Then it arrives, and it's called "None" for as long as it flies. We tell you a moment later, when the ship comes out of warp, name and all. You couldn't have seen it before that anyway. Six flights out of six showed the right name in the right place.

> Dropping your shields beside a dying starbase is a bad idea on both servers: at 230 units, about a third of the hull is left. But in 2 of 8 flights on the original, the shields took the blast although they'd been switched off. We don't know why.

> The stations were put there for the flights, on both servers. They don't fire back yet, and only two kinds have been blown up so far. One last change to the names, for a seat that somebody else takes, is covered by a test but hasn't been flown.

## pr 283 | merged | 2026-12-31T10:03Z | Lost, not beaten
= If your own game loses your ship at the end of a warp, that's a death only if somebody had hit you in the 30 seconds before.

We've told you about the ship that isn't anywhere: now and then, your game comes out of warp and no longer knows where it put you. It's a fault of the original. Our server tells you what to do, and gives you a new ship if yours is still nowhere after 20 seconds.

But it was a harsh judge. One scratch from half an hour ago, and losing your ship to a navigation error went down as a defeat. That's not how anyone would tell the story in the bar afterwards.

Now only a hit in the last 30 seconds counts. If you were in a fight, it's still a loss, so nobody gets out of a kill by jumping to warp. If you weren't, it costs you nothing.

> We counted how often it happens: in 6 of 171 warps, in three runs of 70 minutes with original games on our server. Under the old rule, all six were deaths. Under the new one, three would be. The new rule has a test, but it hasn't been flown yet.

> We still don't know why it happens as often as that. One suspect was the clock of a server that has been running for too long, so we flew warps with it set to ten minutes, five hours and a whole day. The ship got lost once in 104 warps, never in 104, and never in 184. So a high clock alone doesn't do it. What else changes on a server that really has run for a day, these flights can't say. We're still looking.

## pr 285 286 | merged | 2026-12-31T11:21Z | They've found the engines
= The attackers in Wave Defense, from the Remastered mod, now fly on our server as they do on the original's. They still don't fire, so it still isn't ready to play. Experimental, and off unless the owner turns scripts on.

This morning's log told of the politest invasion in the history of the quadrant: ships that came to attack our starbase, and then sat there. Well. They've moved.

They appear, wait a moment, pick a target and come at you. They turn, they brake, they steer around whatever is in the way. For a second or two it's properly frightening. Then they reach you, and nothing happens, because nobody has told them about the weapons yet.

How to fly isn't something we made up for them. The mod's script gives its ships their orders, and our server now carries those out. We held the result against the same mission on the original's server, with original games watching on both. The attackers wait equally long, 12.6 to 14 seconds. They come at the same speed, 75. Near the players, the ships we could match up cruise within 2 percent of the original's speed.

Next, they get to shoot. At the starbase, and at you.

> The first try was a little too fast near the players. The reason is a lovely piece of engineering: on the original, a tractor beam that isn't doing anything still keeps its share of the ship's power, and wastes it. Ours had handed that share to the engines. Now we waste it too.

> With the mod's real script, all 21 waves run through in our own tests without a script error, in 13 tries out of 13. No game took part in those: a test program shoots the attackers down. The flights with original games were flown by our test pilot. People haven't tried it.

> A new round that starts in the middle of a wave begins cleanly on our server. On the original's, attackers left over from the last round kept the first wave from coming, and the host stood still. We've now seen that twice, in two tries.

> A correction from the next watch (#286): that sounded more finished than it was. A second reader went through the attackers' flight only after it was in, and found nine faults. Seven are mended. One of them would have left a server without room for new orders after some rounds. The other two turned out to be the game's own ways, so they stay. Each repair has a test, but nothing has been flown with them yet.

## pr 284 | merged | 2026-12-31T13:22Z | The Cardassians shoot back
= Cardassian outposts, stations and starbases fire their cannons at whoever attacks them, as on the original. For maps and mods that have such stations.

This morning you could still park in front of a Cardassian outpost, pick a weapon, and take your time. It had cannons. It just never got round to using them.

It has now. Shoot at one, and a second or two later the answer arrives: three quick pulses from each cannon, and then one every 3 to 4 seconds for as long as you care to stay. In the first half minute, an outpost sent 58 pulses, a full station 100 and a starbase 44. On the original it was 58, 100 and 46.

They hit as hard, too. In ten seconds, the starbase took between 1,085 and 1,105 points off the side of the shields that faced it. The original's took 1,105 to 1,111. And they reach as far: at 380 units you're still in trouble, at 500 you're not, on both servers.

They're fair about it, in their way. They only fire at ships that have shot at them. Keep your hands off the weapons, and you can fly past. And if you wreck a cannon badly enough, it falls silent at the same point as on the original.

You won't find these stations on the original's own multiplayer maps. They're for maps and mods that bring some.

> Each of these was flown two or three times a side, with original games. One gap is left: if you cross in front of the starbase at full speed, you lose some 5 to 7 percent less on our server. And we can't compare how soon the original's stations open fire, because we had to give them their orders by hand.

> Their pulses count, like anybody's, towards the crash that can end a very long battle. So the server's warning in the chat takes them into account.

> A repair to "Lost, not beaten": the 30 seconds before your own game loses your ship were counted from about three seconds too late. Now they count from the moment it was lost.

> The 81st of our 347 checks is closed: a damaged cloaking device gives up at the same point as on the original, before you cloak and while you're hidden.

## pr 288 | merged | 2026-12-31T13:56Z | Where it hurts
= Ships from mods are now hurt in the same places as on the original. An owner has to make the mod's data anew for it. Experimental, like everything with mods.

"Direct hit, Captain! Their aft weapons are down."

"On which server?"

It was a fair question. We'd put a Warbird right behind a Defiant from the Remastered mod and fired torpedoes at it, once on the original's server and once on ours. The hull lost the same on both. But on the original, one of the Defiant's aft weapons was badly damaged, and on ours it hadn't got a scratch.

The reason is a habit of the game that nobody would guess. Some ships have systems that sit outside their own hull, a little way out in space. You can't hit those, so the game quietly moves the spot where they can be hurt back onto the hull. For the original's own ships, we had all those spots. For ships from mods, we had none.

Now the tool that reads a mod works them out from the ship's shape, by the game's own rule. If you serve a mod, let it make the data once more. Without a mod, nothing changes.

> We compared the result with the running game. Of the original's own ships, 437 of 439 spots are right, and of 15 of the mod's ships, 425 of 427. The few others are off by a tenth of a unit at most.

> We flew the Defiant again with the new data, three times on each server, and all three pairs match. Every time we looked, the same parts were hurt. After 90 seconds the hull stood at 47.5, 47.5 and 45.1 percent on ours, and at 49.4, 47.5 and 45.1 on the original's.

> Also in: three pairs of flights with a cloaking device that's damaged while the ship is hidden. On both servers the ship shows itself at once, can't cloak again, and hides by itself when the device is mended.

## pr 287 | merged | 2026-12-31T15:13Z | Starbase 12, this is a friendly
= A host can add Starbase 12 and Vesuvi to the systems you can warp to, with their stations. It's off unless the host turns it on. And our file for players has a cure for a game in a window that stops when you leave.

If you've played the campaign, you know the place. You've docked there, you've been told off there, and you've probably scratched the paint on the way out. In multiplayer, it was never on the map.

Now it can be. Open Set Course and there's Starbase 12, and Vesuvi with two stations of its own. Everybody sees the same ones, because they belong to the server and not to each player's game. They mind their own business until somebody shoots at them. Then they shoot back.

You can destroy them, if you must. A station that's gone is gone for everybody, also for whoever leaves and comes back. In the next round, it stands there again as if nothing had happened.

What you can't do yet is dock. The repairs would happen in your own game only, and nobody else would know about them. So the Dock button stays off at Starbase 12, and you'll have to live with the scratches.

The other thing is an old fault of the original. If you play in a window and leave a server with a time limit, the round's clock can tick once more after its display is gone. The game trips over that, opens a console and waits there for good. On the one test computer where we saw it, it happened in 6 of 108 leaves. With the cure, it was none in 48.

> For hosts: `--stations`, together with `--all-systems` and `--torpedo-fix`. Players need our file for it, and whoever says no can't stay. The cure for the window is in every copy of the file.

> For players: if your game already ran an older copy of our file, restart it once. Until then the two systems can be missing from the menu, and the old fault stays. Without the file, the fault is still there. Playing full screen or leaving after the round's end should avoid it, but we haven't tried that.

> The stations were flown with original games: joining, leaving, coming back, blowing them up and starting a new round, twice each. The campaign was the same afterwards, docking included. We haven't compared how these stations take fire with the original's server. The computer captains didn't fly there yet. Since #291 they do.

> Also in: the tool that reads mods now works out the right spots on stations and a few very large ships too. An owner who serves such a mod should make its data once more. And the 82nd of our 347 checks is closed: with the shields down, phasers hurt the hull and everything in reach at every power level, as on the original. At medium and full power, ours may take a little more.

## pr 290 | merged | 2026-12-31T15:26Z | Have you tried turning it off and on again?
= If your game still runs the file of an earlier server, it now tells you so, and that a restart helps.

Your game keeps our file for players until you quit. Play on one server, move to the next, and it still has the first one's copy in its head. Usually that does no harm. But we'd changed the file that morning, and a game with the old copy joined, looked at its Set Course menu, and found neither Starbase 12 nor Vesuvi in it. Nobody said a word. You'd have blamed the navigator.

Now the server knows its own earlier files when it meets them. With your first ship you get one line: "If systems are missing under Set Course, quit your game and start it again." Once, not every five minutes.

> Flown twice with the original game: it joined, was told, had neither place in its menu, and warped everywhere else as usual.

## pr 289 | merged | 2026-12-31T16:30Z | They've found the trigger
= The attackers in Wave Defense, from the Remastered mod, now shoot on our server. Experimental, and off unless the owner turns scripts on. And our file for players now always cures the window that stops when you leave.

This morning they came to attack our starbase and sat there. By noon they could fly, and scared everybody for a second or two. We promised that next they'd get to shoot.

They do. They pick somebody, aim, and let go with phasers, cannons and torpedoes, whatever their ship has. They reload. They go for the starbase, and they go for you. When the script tells them to stop, they stop.

It took a second try. In the first three flights they fired at the starbase and never once at a player. The part that picks a target had chosen somebody, and the part that pulls the trigger hadn't been told. Even invasions have trouble with internal communication.

Then there's ramming, for those who consider it a tactic. When two Sovereigns from the mod met head-on, two neighbouring phasers were always both gone on our server. On the original, one of them often lives. We'd measured the place of the hit a tiny bit too close to the middle of the ship, by 0.8 percent, and that was enough to take the second one along. Now one survives in 13 of 32 ships. On the original it's 16 of 30, and before the repair it was none of 30.

And the console that waits for you when you leave a server in a window: the cure is now in every copy of our file, whatever else the host has switched on. So if you have an older copy, your game asks you once more. Take the new one, then restart your game once.

> Do they hurt as much as on the original? We can't say yet. With one armed attacker close by, players lost shields or hull in 29 of 80 short stretches on ours, and in 28 of 104 on the original's. That shows no difference, but it doesn't prove there's none: the mod draws its attackers by lot, so no two flights are alike. The flights were flown by our test pilot with original games. People haven't tried it.

> Two readers and the review went through the shooting and the tool that reads mods before it went in, and found 18 faults. All are mended, each with a test.

> If a server can't do without our file, whoever says no to the new copy can't stay.

> The repair to ramming changes the aim points in every fight, also without mods. Ordinary fights of the plain game came out the same with it and without it.

> Also in: somebody joins while a ship is fading out or coming back, three flights on each server, and the newcomer sees the same on both. And thirteen checks on single kinds of messages were flown again.

## pr 291 | merged | 2026-12-31T17:54Z | Small ships, honest shields
= A fast shot no longer slips past the far shield of a small ship, so small ships aren't tougher than they should be. And the computer captains now follow you to Starbase 12 and Vesuvi.

Fly a Bird of Prey, let somebody shoot your rear shield away, and the next shot comes in through the hole. If it misses the hull, it should run into your front shield from the inside. That's how the original does it. It isn't fair, but it's the rule.

On our server, fast shots didn't always bother. It looked at each shot about 30 times a second, and on a ship that small, a shot could be in at the back and out at the front between two looks. The front shield never heard about it. Good news for the Bird of Prey, bad news for whoever was shooting.

Now the server follows each shot in smaller steps, about 64 a second. We flew it with a Sovereign from the Remastered mod behind a Bird of Prey. The front shield ended at 22 and 25 percent, and at 22 and 23 on the original's server. Before the repair, it was 69.

The other news is about company. Since earlier today, a host can open Starbase 12 and Vesuvi, but the computer captains stayed at home. Nobody had told them the place existed, and they'd have asked for it by the wrong name. Now they come after you. In two flights with two original games each, captains warped in, both games saw them arrive, and later saw them come back.

> Without mods it takes a rarer moment for a shot to slip through like that. We could show it in a test there, but not in a flight. In the plain fights we compared, ordinary hits came out as before.

> The closer look costs a full server a little: a step now takes 0.95 thousandths of a second on average, and took 0.79 before. It has 33 for each.

> Still open: when a Vor'cha attacks a Bird of Prey from behind, the Bird of Prey goes one volley sooner on our server. On the original it gets through that volley with about 1 percent of its hull left, in all four flights. On ours, it doesn't. A Sovereign under the same attack comes out alike on both.

> A figure set right: this log said that leaving in a window went wrong about once in 8 to once in 32 times. We've added up all our tests. On one computer it was 6 of 108, and on two others it never happened, in 46.

## pr 292 | merged | 2026-12-31T18:46Z | Turned away at the door
= The server itself didn't change. But if a server turns you away because your game's files are different, there's now a page that says what to do.

"Disconnected: File version mismatch," says your game, and names one file you've never heard of. It doesn't say what's wrong with it. It doesn't say what to do. It just puts you back in the menu to think about what you've done.

Most of the time, a mod is behind it. You've got one and the server hasn't, or the other way round. "Why was I refused?", in our guide for players, now shows the message as you'll see it, and takes you through both cases. That includes a server that plays with the Remastered mod, step by step. Playing with mods is still experimental.

The rest of this watch was paperwork: test flights written into the records, and a few of our own tests taught some patience with slow computers.

## pr 295 | merged | 2026-12-31T23:12Z | The hull is where the hull is
= Ships from a mod are now hit on the surface of their own model. Experimental, like everything with mods. Ships of the plain game are reckoned as before.

Ask our server where a modded ship's hull was, and it used to answer: about there. It had a rough copy of the ship made of little blocks, and a shot that met a block had met the ship. With BC Remastered's ships, about one shot in twenty then damaged something other than it should have.

Now the server knows the ship's real outline, every plate of it, and a shot stops where the ship starts. Weapons you can target are hit where they sit, and when one is gone, it stops firing. And Deep Space 9, which had a few odd ideas about what counts as inside, is hit in the right place by all 64 shots we measured there.

We flew three pairs of whole Deathmatch rounds with the mod, one on the original's server and one on ours. Every step and every death came out the same.

> Not everything does. In one scene, the Delta Flyer's torpedo launchers were down to between 0 and 11 percent on our server. On the original, they had 11 to 29 percent left. That missed the limit we'd set beforehand, and we don't know the cause yet.

> Some shots of the Cardassian outpost and the Krenim timeship still start a little off their place.

## pr 298 | merged | 2026-12-31T23:19Z | Write your own orders
= A new tool turns small mission scripts of our own into the form our server can run. You won't see it in the game.

Our server can run a mission's script, but only one that's already been packed the way the original packs them. Until now that took a copy of the game. Now we have a small tool of our own for it.

It doesn't speak the whole language. When you ask for something it doesn't know, it says so and stops. We've had officers who could learn from that.

## pr 297 | merged | 2027-01-01T00:04Z | Choose your enemies
= A host can now say which ships the computer captains fly. With a mod, captains can fly the mod's ships and fight with them from the first minute.

Want an evening of nothing but Galaxies and Warbirds? Write those two into the server's settings, as `captain_ships`, and that's all the captains get. Each one draws from your list every time they come back. Say nothing and they pick as they always have. Name a ship the server has never heard of and it won't start, but it will tell you which name it was.

Captains also find their way around a mod's ships now. They used to need a while to work out how such a ship reports its damage. Now they know when they board.

We tried it with BC Remastered, which is still experimental: one player, eight captains, eight minutes, 24 ships lost. The server didn't crash. We can't say the same for the ships.

> That fight was flown without a picture, so nobody has watched one yet. That comes next.

## pr 312 313 314 316 318 | merged | 2027-01-01T00:13Z | The bridge gets its own inspection
= Mission control, this very place, does less work for nothing and tells more. The servers didn't change.

The board you're reading had a secret. One of its lists, the one that finds two people changing the same piece of code, hadn't been finished once since we last started the board. Each time something new came in, it threw everything away and began again. Something always came in. That kept a processor and a half busy without a break.

Now it remembers what it has read. The first look takes a few minutes, and after that it's mostly seconds.

The event log is back, too. It stood empty on this page while change after change came in, because our own reports had taken all the seats. And the board now speaks up when our long test matches fly a version that's a day old. It had something to say about that at once.

Every open change now says what it's waiting for, and who's waiting for it. And a test computer that's switched off because somebody switched it off is no longer reported as lost in space.

> For those who like the engine room: the computers' page now shows the seats for test flights with a picture, used and free. Few machines can do those, so an empty one is worth seeing.

## pr 293 | merged | 2027-01-01T01:02Z | Permission to dock
= You can dock at Starbase 12 in multiplayer now, as in the campaign, and come out repaired. It's there on servers whose host has turned the stations on.

On the day we put Starbase 12 on the map, we had to tell you that the Dock button stays off, and that you'd have to live with the scratches. That was this morning.

Now you open the helm menu, press Dock, and your ship flies itself in. Commander Graff has a room there and you get to see it. Then you're flown out again, with your hull, systems and shields mended, your batteries full, and torpedoes back in the racks. Everybody else sees the repaired ship too, because the server does the repairs.

There's one rule, and Graff is strict about it: no repairs in the middle of a fight. The station waits until nobody has hit you for ten seconds, and until you haven't fired for ten seconds either. Turning up with a pack of Warbirds behind you and asking for a quick polish won't work. The chat tells you so.

We did what you'd do. We pressed Dock three times in a row. We sent in two ships at once. We blew up the station with a ship on its way in, which is no way to thank anybody. We left the game halfway and came back. All of that was flown with original games.

> For hosts: it needs `--stations` together with `--all-systems`. For players: if your game already ran an older copy of our file, restart it once, or there's no docking.

> The computer captains are told to leave a docking ship alone and to come back for it afterwards. Our tests say they do, but we haven't seen it in a flight yet.

> Also in: the original doesn't tell the others when you first switch your shields or your tractor beam in a new ship. A host can now mend that, and it's off unless they do. And games in a window have one reason less to stop: the distance check no longer trips over a ship that's gone.

## pr 304 294 296 301 305 307 308 309 310 311 320 322 324 | merged | 2027-01-01T01:06Z | The night shift
= Nothing new to play. Thirteen small changes around the edges: pages put right, records brought up to date, and a tidier test lab.

Not every watch has an invasion in it. This one had a broom.

Twenty of our guide pages were read again beside the code they describe. Twelve had something wrong or missing. One said that eight players was the most a server takes. It's 16. Another said that a missing ship file is quietly skipped. It isn't: the server stops and says so.

Three questions came off our list for good, because no player can ever ask them. The Cardassian freighter, its weapon, and one of the torpedoes are in the game's files, but no menu in multiplayer leads to them. Another was answered: the last stage of joining we hadn't compared, the screen you stare at while your files are checked, looks the same on both servers. That makes 86 of 347.

And the lab learned some manners. On some of our machines it used to pull the plug on a test server after each flight. Now it asks, and the server says goodbye properly. Before that, we couldn't tell an ordinary end from a real silence.

> One of these changes broke one of our own tools, and another mended it within the hour. Both are in this list. We don't hide the broom closet.

Happy New Year from the bridge.

## pr 333 334 338 302 303 317 319 323 326 327 329 330 331 332 335 336 337 339 340 341 344 345 | merged | 2027-01-01T02:45Z | One more before midnight
= A host can now run BC Remastered's AI Deathmatch, where computer ships fight on both sides. Captains no longer come out of warp inside a starbase. And the server can run its first story mission, though not yet one of the original campaign.

AI Deathmatch is the mod's own mode: two teams, and each has ships that nobody flies. They go for the other team's ships first. Then they go for you. The host writes down which ships each side gets, and the mod's own script does the rest. We flew three rounds on the original server and three on ours, with two original games each time, and on both servers the computer ships turned on the enemy player in every first round. Like everything with mods it's experimental, and no people have played it yet.

One of our captains had a bad evening. It followed a player into warp, came out inside a starbase, and sat there with one percent of its hull left. It had aimed for the spot where the player used to be, and it had checked that spot for planets and rocks, but not for stations. Now it arrives near where you are, and looks out for hulls first. Our tests say so. We haven't flown it again yet.

And the campaign. The server can now load a mission with a story: goals, lines, cutscenes, ships in their places, an end that's won or lost. What has run so far is a small mission we made up ourselves, in our tests. The first original mission we tried stops while loading, because it asks for something our server doesn't have. So you can't play any of the campaign yet. But it has somewhere to run now.

Starbase 12 also got its real outline, measured on the original game. We drew 400 lines at it. The original's station is hit by 394 of them, and so is ours. The last six slip past the original and still hit ours, so there's a little left to shave off.

> For hosts of AI Deathmatch: play it in full screen. In a window, a fault in the mod's own menu can stop a player's game for good when a round ends. We saw that on the original server, too.

> On the original, a new round brings no new computer ships. On ours every round starts with all of them. We think that's what you'd want, but it isn't decided yet.

> The rest was a broom again: guide pages checked against the code, new test scenes, and records. Three more questions are answered, one of them by choice: during the results, a full server of ours tells a newcomer why they can't come in. That makes 89 of 347.

## pr 350 355 363 369 | merged | 2027-01-01T05:42Z | Nineteen lines and a fight
= The first mission of the original campaign gets going on our server: its opening plays and its ships fight. You still can't play it, because it stops after a few minutes.

Yesterday it stopped while loading. Today it waits for its first captain, puts its ships in place, and plays its opening: nineteen lines, and three looks through the camera. Then the shooting starts. For some minutes you could almost think we were done.

Then the mission asks for something our server doesn't know, and that's the end of it. We'd like a story to stop and say why, and not to carry on with half of the plot missing.

So far only a computer captain has sat in that chair, in our tests, and we had to tell the server to overlook a thing or two to get that far. The next big piece is warping. Skipping it would be quicker, but what's Star Trek without it?

> For hosts: the page about the campaign lists what the server lacks. Some things a mission can do without, and the log names each one once.

## pr 325 383 | merged | 2027-01-01T06:13Z | You're back already?
= If your connection drops and you're back within a few seconds, your points now come back too.

You drop out in the middle of a fight. You're back in ten seconds. The server hasn't noticed that you were gone, so your old self is still sitting in your chair. You get another one, a "1" behind your name, and no points.

The other chair is given up when it's been silent for long enough. That's when your points, kills and deaths now move over to you, on top of what you've made since. Your team too, if you haven't picked another.

Our tests cover it. Nobody has fallen out of a real game for it yet.

## pr 352 360 367 380 384 | merged | 2027-01-01T06:14Z | All twenty-one waves
= Wave Defense from BC Remastered runs to the end on our server, boss included. In AI Deathmatch, whoever comes to an empty server finds all the computer ships waiting. Both are experimental.

Twenty-one waves, and then the boss. Our test pilots went through all of it three times out of three. We helped them along, though: the waves were ended by order, so this says nothing yet about how hard they are.

On the original server, we didn't get past wave 17 in four tries. Lose your ship in the pause between two waves, and the mod's script starts the next wave twice, trips over itself, and the server stops for good. On ours the script trips in the same place. The server writes it down, and the game goes on.

AI Deathmatch had another problem. With nobody there, the computer ships went on fighting, and they only come back with a new round. So the first guest found a few leftovers, or nobody at all. Now the round begins again when somebody comes to an empty server.

> Going on where the original stops is a difference, and it isn't decided yet whether we keep it.

> AI Deathmatch again: play it in full screen. In a window, your game can stand still at the end of a round.

## pr 373 378 386 389 394 398 | merged | 2027-01-01T08:26Z | Caught in the web
= For people who play the Orion Delta mod: its special weapons now do on our server what they do on the original's. Experimental, and the host has to turn the mod's scripts on.

Some weapons don't just make a hole. The Tholian web weakens your engines, torpedoes and cannons, and lets you go after 25 seconds. A plasma cannon slows you down for 20. The Breen torpedo takes half of your reactor for a while, unless you're Klingon. Klingons shrug it off.

Our server could do the hole. It couldn't do "for a while", so most of this was lost. Now it keeps the time, and it knows that Klingons don't care.

We fired seven of these weapons on both servers, three times at each target. Shields came out within half a point of each other, and the web and the plasma let go at the same second.

And in the mod's oldest era, Romulan torpedoes hit something again. They used to vanish the moment they were fired. The mod's file gives them a life of a hundredth of a second, but the game never uses that number. We did.

> For hosts: if you've already made Orion Delta's data with our tool, make it again. That's where the Romulan torpedoes were lost.

> Not tried: two ships caught within the same few seconds, and most other ships as shooter or target.

## pr 349 368 371 382 399 | merged | 2027-01-01T08:26Z | Look where you're going
= Computer captains fly around a starbase now instead of into it. Their wrecks stop when they hit something. And after a warp, you see every ship that's there.

In fifty minutes of fighting around Starbase 12, our captains hit the station 24 times. Ten of them didn't walk away. They knew exactly where it was. They just started to brake too late, and then turned away from one arm and into the next.

Now they look ahead, fly no faster than they can stop, and turn to the side that's free. In the next fifty minutes: no hits at all.

Dead captains had a habit, too. Their wrecks flew straight on, through ships. If one drifted through yours, it hit you again and again, and in two of three tries that was the end of you. Now a captain's wreck behaves like a player's: you take one hit, and it stops or bounces off.

And if you warped to a place where a ship had been made before you came, that ship could stand still on your screen, and you could fly right through it. That's mended.

> The braking was tried at Starbase 12 only. Asteroids are as dangerous to captains as ever.

## pr 343 321 346 347 348 351 353 354 356 357 358 359 361 362 364 365 366 370 372 374 375 376 377 379 385 387 388 390 391 393 395 396 397 400 402 403 404 405 | merged | 2027-01-01T10:25Z | Lower decks
= Thirty-eight changes you won't see in the game: more questions answered, more of the guide put right, and a test lab that tests itself.

Most of the night belonged to the people who ask "and is that the same on the original?". Ten more of our questions are answered, which makes 99 of 347. A game with another version number is turned away with the same words on both servers. If your game stands still for 44 seconds, both servers keep your seat. After 46 seconds, both have given it up. And if you land on a planet very, very slowly, you explode all the same.

Dozens of pages about how the server works were read again beside the code, and mended where the code had moved on. And when a change goes through its checks, the lab's own tests can now run there too.

One of our tools got hungry. It works out which of our answers still hold, and last night it ate more than ten gigabytes of memory doing that. Now it takes about a third of one.

> We're still not done with the other 248.

## pr 411 412 | merged | 2027-01-01T12:26Z | I'm right here
= After a round restart, our server shows your ship where it is. The original sends it drifting off on other people's screens.

The round starts over. You get a new ship, you sit still, you have a look around. On the original, everybody else sees you leave.

You haven't moved. Your own game knows that. But on the other player's screen, and on the host's, your ship flies off by itself. We flew it six times on the original, and it happened every single time. In six flights on ours, it never did.

We found it because our comparison said that our server had put a ship in the wrong place. It hadn't. The ship was where its captain was sitting. It was the original that was wrong, and our tools now know that this can happen.

> We're keeping it our way. We watched for 28 seconds, so we can't say how long the original goes on like that, or whether you could hit a ship that isn't there.

## pr 413 414 | merged | 2027-01-01T12:47Z | Hold your fire
= Our server no longer passes on orders to fire at or from a ship in warp. Our test pilots did that, and it took their games down.

Two games fell over in the same second, in the middle of a long match, in the middle of a warp. And not only once.

It was us. When you go to warp, your controls are off until you arrive. Our test pilots never got that memo. They had an order to attack, so they went on attacking, in a place where the game isn't made for it.

They now keep their hands off the trigger until they're out. And our server asks for calm as well: it passes on no order to fire from a ship in warp, or at one. In 20 flights without that, four lost a game. In 20 flights with it, none did.

> Could it happen to you? We made 101 trips through the tunnel in the ways a person could try it: fire button held, let go, autopilot, the officer told to attack. No phaser came on and no game went down. We found no way for a player to do it.

## pr 407 408 416 417 418 | merged | 2027-01-01T13:52Z | Everything's fine, he said
= You won't see these in the game. Our test lab now tells us when a flight only looks as if it went well.

Seventeen flights came home and reported that all was well. In each of them, a game had frozen halfway through and never said another word.

The lab had only asked whether its own program got to the end. It did. So now this page looks at what really happened: the game froze, something crashed, or the flight never got around to what it was for. In another seven of the same sixty flights, the ship it was all about never turned up.

We also flew fifteen ships and thirteen kinds of projectile again, beside the original. The torpedoes fly, turn and hurt as they should. Some of the ships' shields and parts still come out differently, so none of those questions is answered yet.

> You can see it for yourself under Tests. It isn't flattering.

## pr 406 409 410 415 419 | merged | 2027-01-01T13:54Z | The other mod's waves
= For people who play the Orion Delta mod: its AI Deathmatch and Wave Defense run on our server. Experimental, and the host has to turn the mod's scripts on.

BC Remastered's waves were done. Orion Delta has its own, in three eras, with its own ideas of how a computer ship should behave. Sixteen of those ships keep a server busy: between them they wait for some four thousand things to happen. We had room for a few less, so most of their orders simply never came.

There's room now. We sent test pilots through the waves of all three eras, four flights on each server. On ours, all four saw twenty waves, the boss and the next round. On the original, one got through the twenty. The other three stood still for good in wave 16 or 17. As last time, we ended the waves by order, so this says nothing about how hard they are.

Then we looked at how the computer ships shoot, and found three things that were ours. Their cannons fired in bundles, where the original lets one bolt go every third of a second. And a Borg Cube could fire its beams in about a quarter more directions than it should. A Cube doesn't need the help.

Then again, it was also too polite. Its launchers don't have to be aimed, but ours waited for a good angle anyway, and fired about a third less than the original's. Now it doesn't wait.

> All three have been flown since. The bolts come one after the other, and the beams are mostly right. The Cube may now fire a little too often; three flights are too few to say. And in a fight of three ships, ours still does more damage than the original. The guns weren't all of it, and we haven't found the rest.

## pr 422 423 | merged | 2027-01-01T14:57Z | You can't die in there
= A ship in warp can't be destroyed, and now that holds for the whole trip. Just like on the original.

You press Warp with almost nothing left of your hull. Somebody is still shooting at you. On the original there's a moment, about a second after you've given the order, from which you're going to make it. Shots still land. They still hurt. But they stop at one percent.

We had that rule for the last two seconds of the trip, when you come out at the other end. The original has it from the first flash to the last. We went through its recordings to be sure: fourteen hits on a ship that had no business being alive, and it stayed alive.

So now ours does the same. In the first second you can still be caught. After that, sit back and enjoy the lights.

> And no, you can't blow yourself up in there either. On the original, it's the same.

## pr 428 | merged | 2027-01-01T15:59Z | Both of us came back
= When two players drop out and return at the same moment, each now sees the other's points.

If you come back to our server, your points come back with you. If two of you came back together, one saw everybody's score and the other saw a friend with nothing. The server had told everybody while one of them was still standing in the doorway.

Now it says it again once you're inside.

> The original keeps no points for people who leave. This is one of ours, so there was nothing to compare it with.

## milestone hundred | 2027-01-01T17:11Z | One hundred
= A hundred of our 347 questions about the original game now have an answer.

The hundredth was this one: when you're being shot at while you shoot, who decides what your ship looks like? You, the server, or whoever is watching? We hurt a ship in every way we could think of and read what each side told the others. It's the same on both servers.

On the evening of 27 December it was six.

The next two came the same day. Engines: whole, boosted, starved, damaged, dead, and with somebody's tractor beam on you, ours fly like the original's. And whoever joins late sees your ship as you see it, whether it's hurt, or already on its way somewhere else.

> An answer doesn't always mean "the same". Some of the hundred are differences we've decided to keep, and some are things we've decided not to do. They all say which.

## pr 426 432 436 442 444 447 449 | merged | 2027-01-01T20:31Z | Friend or foe?
= For people who play BC Remastered or Orion Delta: you can tell which side a computer ship is on, and you see it cloak. Experimental, and the host has to turn the mod's scripts on.

In BC Remastered's AI Deathmatch, every computer ship was grey. In the list, over the ship, everywhere. Which one is trying to kill you? You found out.

On the original, enemies are red and friends are blue. The mod tells the server which side each ship is on, and ours kept that to itself. Now it passes it on.

It also kept quiet about cloaking. A Bird of Prey would vanish for the server and for the other computer ships, and hang there in plain sight for you. You could shoot at it as much as you liked. Nothing happened. Now it fades away in front of you, and some seconds later it's back. Mind your stern.

Computer ships have also learned to look for the weak spot. Ours took the average of all six shields. The original goes by the weakest one.

And a server with these mods needs about 130 megabytes less memory, and doesn't ask for more while nobody is there.

> The weak spot is the original's rule, but it didn't make the big three-ship fight more alike. Ours still deals more damage there. We're still looking.

## pr 420 421 424 425 427 429 430 431 433 434 435 437 438 439 440 441 443 445 446 450 451 | merged | 2027-01-01T21:41Z | The rules come first
= Twenty-one changes you won't see in the game. Most of them are about asking better questions.

It's easy to look at a result and then decide what would have counted as good. So we don't. For each of today's questions, somebody wrote down the rule first, and only then did the ships take off. When a flight missed its rule, it stayed missed, even when we'd have liked it otherwise.

That's harder than it sounds. One of our scenes was meant to show a damaged ship and only ever scratched its shields. Another tested engines before the power had reached them. One wanted two ships to appear on the same spot, and our pilot politely moved one of them aside. All three were written again.

The fifteen ships flew once more as well, this time with a longer look at each. The big differences in their shields, which had worried us, were gone. Eleven of them now show nothing we couldn't also find on the original. Four still have something small. None is ticked off yet: the rule for that was written today, and it only counts for flights after it.

> The server also stands up a little better to nonsense.

## pr 455 457 462 | merged | 2027-01-01T23:38Z | What did you ask for?
= Mission control got clearer about what has been done. Ended jobs are shown by kind, results made with older code are marked, and what a test asked for stands beside what really happened.

Three small changes on the page you're reading this on.

Jobs that have ended now come in the same three kinds as the ones still waiting: with pictures, without, and faster than real time. The total is still there for everybody who only wants the one number.

Our own board at home now says which results are old. We change the server all day, and a comparison made in the morning may be about a server that no longer exists by the evening. It was true when we wrote it down. Now we can see when it was.

And a test flight now shows two columns. One is what we ordered, the other is what the ships did. You'd think those were the same thing. Anybody who has ever given an order knows better.

## pr 456 466 | merged | 2027-01-02T03:12Z | One second too early
= You can no longer dodge a torpedo by warping a moment before it lands. For the first 1.2 seconds of a warp, your ship can still be hit.

You press the button. Your ship turns, stretches, and leaves. On our server it was already gone the moment you pressed it: everything in flight went through the place where you were still very visibly sitting. A perfect dodge, every time.

On the original you're still there for a moment, so now you are here too. We found it by reading the code, wrote it on a page as a likely difference, and then measured it. Shot at while warping, the original's ship was hit by 21 torpedoes of 39 and ours by 25 of 38.

It took us three tries to get there. Our first rule for judging it was wrong. Then our ship stayed in reach for three and a half seconds, and hardly a torpedo missed. That's not a warp, that's a parking space.

> Still a little different: the original's last hit came after 2 seconds, ours after 1.2. We don't follow the ship along its way out, so a torpedo that chases you may find you there and not here.

## pr 452 460 477 488 521 523 | merged | 2027-01-02T03:21Z | This seat is taken
= If your router changes your connection in the middle of a match, you keep your seat. If a round ends while you're still loading, you're told. And the wreck of somebody who left stops torpedoes again.

Routers sometimes move your connection to another door without asking you. The original doesn't mind. Our server waited for you at the old door for 45 seconds, then gave up, and everybody else looked at a ship that didn't move. Now it makes sure that it's really you, and the match goes on.

Bad timing was our other subject. Join just as a round ends, and you were offered a ship and sent out to fight in a round that was already over. You'd have won every argument and no points. Now your game shows that the round has ended. In all nine joins we flew that way, it did.

Somebody leaves, and their ship burns for a while. We let everybody watch the fire, but torpedoes flew straight through it. On the original a wreck is a solid thing, so it's one here again. It gives no points. It's dead already.

Two small ones. When a ship is lost, everybody is told at once that its phasers have stopped; before, we left that to the ship, which had other things on its mind. And in the server list, maps 8 and 9 are called Albirea and Poseidon, like on the original, without a stray number behind them.

> The list works with a password too: the right word gets you in, and a wrong one gets you the original's own refusal.

> The new connection, the wreck and the phasers are covered by our tests. We haven't flown these three against the original since they were mended.

## pr 454 467 480 483 498 518 | merged | 2027-01-02T03:29Z | Meanwhile, in another system
= The story missions have more than one place now. Their ships can be made in another system, and can warp from one to another. You still can't play the campaign.

A story needs an elsewhere. The enemy flees to the next system, help arrives from the last one, and something is always going on where you aren't looking. Our server had one place, the one you were in. Whatever a mission put elsewhere was left out.

Now those places are real. In one mission of the original campaign, flown by one of our computer captains, the last two Galors broke off and warped away to Biranu, and they arrived there.

Then we wanted to see it with our own eyes, so two original games watched a ship warp, one where it left and one where it arrived. The first try showed us a dialog box. Somebody had to press OK, and we hadn't told our second pilot that they were allowed to. Now they are, and both saw the warp.

> What's missing next: a mission's ships don't act yet in a system you aren't in, and the mission doesn't follow you when you warp.

## pr 479 482 507 511 526 527 | merged | 2027-01-02T03:48Z | Solid objects
= With a mod's rules, computer ships now collide with each other, and planets, suns and nebulae hurt them. All of this is experimental, and the host has to turn the mod's scripts on.

One of the computer ships in our tests started its life inside a sun. It stayed there for 94 seconds and was perfectly happy. Players' ships burn in there. Nobody had told the others.

That was the pattern. Your own game reports when you hit something. Ships that nobody flies have nobody to report for them, so on our server they flew through each other like ghosts. In Orion Delta's AI Deathmatch a round can begin with a Warbird inside a Borg Cube. On the original, the Warbird is gone within a second. On ours it lived through it.

Not any more. We put the two nose to nose on both servers: the Warbird lost 33.5 and 33.3 percent of its hull there, and 33.5 and 33.6 here. BC Remastered does it its own way, where the mod's script decides what a collision costs. Now that script hears about it. Two of its ships that meet are both destroyed, as on the original.

They've also stopped firing in step. Ships made at the same moment all pulled the trigger at the same moment, for the whole fight. It looked like a firing squad. Now each begins when it likes.

> For hosts: leave map 7 out of BC Remastered's AI Deathmatch. The sun covers every place where the mod would start, and it looks for a free one for ever. The original's server doesn't start there either. Ours gives up and says why.

## pr 453 458 459 461 463 464 465 468 469 470 471 472 473 474 475 476 478 481 484 485 486 487 489 490 491 494 495 497 499 500 501 502 503 506 510 513 516 520 522 524 525 532 | merged | 2027-01-02T04:07Z | Read it again
= We read every page about the game's messages again beside today's code, and corrected what was wrong. 107 of 350 checks are closed.

A page is true on the day it's written. Then the code moves on, and the page stays where it was, looking just as sure of itself as before.

So we went through them: joining, chat, checksums, weapons, damage, the server list. One said that a certain message means a ship has died. It draws a hole. One called another message unknown, when the original's own source gives it a name, and it's about the least mysterious thing in the game: there are no more files to send.

There's a new page too, for people who aren't us. It says how we know that a check is true: the thing has to happen on the original first, and then the same on ours. If you've ever wondered whether we just make these numbers up, start there.

The test flights were hard on everybody. We froze one player's game for 20 seconds in the middle of a fight, while two ships died and somebody joined. Everybody came out of it with the same players, kills and deaths. Torpedoes fired singly, in twos and in fours, from a moving ship and at a passing one, came out the same on both servers. Flying in and out of a nebula costs the same.

And two checks went backwards. We'd called them done, and then looked closer. That's allowed. It's what the looking is for.

> The number of checks grew while we were at it. Every time we look closely, we find something else worth asking.

## pr 515 | merged | 2027-01-02T04:14Z | Room for four
= A server with fewer than eight seats now tells your game how many it really has.

A host sets up a table for four. Your game asks how many can sit there, and our server says eight, because that's what servers usually have. It always said eight or more, whatever the host had chosen.

Now it says four. We had never seen an original game being told anything but eight, in 461 recordings, so we couldn't just look it up. So we set the original's host to four with its own button, and two players joined, there and here. Their games took the number and thought nothing of it.

## pr 401 496 | merged | 2027-01-02T05:02Z | A hair short
= Torpedoes now meet a sloping hull where the original's do, and phasers keep the original's rhythm more closely.

A Galaxy took two torpedoes in the same spot. On the original her torpedo tubes came out of it unharmed. On our server the second one hurt them.

The reason was small. Our torpedo stopped a hair short of where the original's met the hull. For the first one that made no difference. For the second one, the tubes were just inside the blast instead of just outside. On a ship that size, that hair decided whether you could shoot back.

It came from the slopes. We know a hull as a great many small cells, and ours are wider than they're high, so on a slope we asked the wrong neighbours where the surface was. Now we ask the right ones. On 15 ships, half as many shots as before end noticeably off the real surface. It's better, not perfect, and about one shot in eleven still does.

Phasers got a smaller correction. Our server was looking at its guns at such regular moments that a short burst could sometimes fire again a little early. The original isn't that punctual. Now neither are we.

## pr 536 540 | merged | 2027-01-02T05:10Z | The last ship, counted twice
= If you play BC Remastered in a window, your game could stop when a round ended. Play it in full screen, or on a server that offers our small file for players. Mods are still experimental here.

The round is over. The winner is on the board. And then your game just stands there.

At the end of a round, the game clears its ships away while it's still counting them. With three ships or more, it reaches the last one twice. The second time there's no ship left, but it announces one anyway, and the mod's menu politely asks it for its name. In full screen the game shrugs and goes on. In a window it stops and waits for somebody to read the error.

The original's server does the same, so it isn't ours to mend. But we can keep the question from being asked. Our small file for players now does that, if the host offers it. With it, three games went through 36 round ends without a stop. Without it, all four games stopped at their first.

> Nothing in the mod is changed. You can say no to the file and still play.

## pr 528 530 533 535 537 538 539 541 | merged | 2027-01-02T05:44Z | It didn't crash. It just stopped.
= Our test lab now notices a game that stops answering and treats it as seriously as a crash.

A crash is honest. There's a bang, a message, and a file that says where it hurt. A game that simply stops says nothing at all, and for a while we said nothing either. The flight went down as a good one, because nobody had crashed.

That's over. A flight in which a game stopped no longer counts as a match. Every silent game gets looked into, not only the first, and if it's hiding behind an error box, we read the box. Our test pilot also writes its diary before it opens the post, so that we know what it had just been told when it went quiet.

Two sums in the server were made tidier, a few pages were brought up to date, and the log caught up with itself. You're reading the proof.

## pr 534 | merged | 2027-01-02T06:32Z | The mission comes along
= When the lead captain warps to another system, a story mission now notices and goes with them. You still can't play the campaign.

Not long ago we wrote that a mission doesn't follow you when you warp. You left, and it stayed behind, still waiting for you in the old system.

Now it hears that you've gone and where you've arrived. Ships it makes "where the players are" appear where the players are. That sounds like the least you could ask of it. It took a while.

One real mission has been flown this way, by our computer captains. They warped twelve times, and the mission went on. No person has flown it yet, and no original game. Captains who go somewhere else than the leader are still on their own.

## pr 546 547 550 551 | merged | 2027-01-02T07:00Z | Say what you mean
= For hosts: the server now refuses a misspelled friendly-fire setting, and it says so if it checks only some of a player's files.

Somebody types "warn" where the server knows "warning". Until now it nodded, and quietly turned the whole thing off. That's the worst kind of agreement. Now it stops at the start and tells you, as it already did with other wrong values.

The same goes for the list of files to compare with a player's. If the list leaves some folders out, the first lines used to say that checking was on. True, in a way. Now they say which folders nobody is looking at.

And two things you'd never notice. Join in the middle of a fight, and a pulse bolt already in the air now points where it's flying. After a kill in a team game, the two scores are sent in the original's order.

## pr 542 543 549 552 | merged | 2027-01-02T07:04Z | Now you see me
= We flew what was still open about cloaking, 42 times. It came out the same on both servers. 117 of 350 checks are closed.

Press the button, and for 5.29 seconds everybody can still see you go. That's the original. On our server it's 5.29 seconds.

We wanted to know the awkward things too. What if your connection drops for 20 seconds, just as you cloak? The others go on seeing you until it's back, and then you're gone within a second. What if somebody flies into you while you're invisible? It hurts, and by the same tenth of a hull. Can a captain who has only just joined aim at a ship that isn't there? No. Nice try.

One kind of torpedo is still being argued about: the one that leaves the tube at the very last moment, while its target is fading. We'll tell you how that ends.

These flights were made without a picture, and we don't close a check on those alone. So the cloaking checks are still open, and the flights with a picture are waiting for their turn.

## pr 564 | merged | 2027-01-02T08:48Z | Aim first
= With a mod's scripts turned on, computer ships aim their torpedoes again before they fire, as on the original. We had broken that the day before. Mods are still experimental here.

Many ships in BC Remastered come with a note that says their torpedoes needn't be aimed. On New Year's Day we taught our server to believe those notes. It sounded right. It's the mod's own file, after all.

The original doesn't believe them. As it puts a ship together, it crosses that line out and writes "aim" over it, whatever the file said. For cannons it leaves the note alone.

So for a day our computer captains were throwing torpedoes at anything roughly in front of them. On the original, 95 of 100 torpedoes left with the enemy nearly straight ahead. On ours it was 52. Now they take aim first, and it's 98. The cannons stay as they were.

> We found this by counting, not by watching. The fights looked perfectly lively.

## pr 561 569 573 575 | merged | 2027-01-02T10:18Z | Episode Three, take one
= Three missions of the campaign's third episode get further before they stop. They still don't begin properly, and you still can't play the campaign.

A story mission walks onto our server and starts asking for things. Where's my first officer? Where's the button for the warp drive? Could somebody put a lamp over there?

Most of it is for the eyes of a captain on a bridge, and our server hasn't got a bridge. So it nods, says "of course", and the mission goes on to what matters. Where the third episode plays, for instance: it asks for its systems by name, and now it gets them.

The server also tells a mission more of what happens. A ship has flown into a nebula. A ship is burning. A ship is about to warp. And when the script wants one of its own ships gone, it's gone, without a wreck. When it wants one cloaked, it cloaks.

Each of the three missions now stops a little later than it did the day before. That's how this goes. You mend the first thing that stops it, so that you can meet the second.

## pr 553 554 555 556 557 558 559 560 562 563 567 568 570 572 574 577 | merged | 2027-01-02T10:38Z | Trust, but look again
= 132 of 350 checks are closed. Two that we had called done are open again.

One of them asks what you see if you join at the very moment two ships explode. Six flights said that all was well. Then somebody looked at the clock. In all six, both ships had been dead for 10 to 20 seconds before the newcomer came through the door. They had joined a quiet place with some wreckage in it.

So that check is open again. Now the ships wait for the newcomer before they blow up, and a flight in which they don't isn't accepted. The other one we had closed on flights without a picture, which isn't enough by our own rules.

Our test lab also keeps more of what it learns. If a game crashes, its own report comes home with the flight. If a long flight is cut off, the readings up to then are still there. And we can switch a server off with people on it, on purpose, to see what they get to see.

We also found one more fault of the original. In BC Remastered's AI Deathmatch, its server can give a player's ship a number that a computer ship already has. That happened in 10 of 73 flights there, and in none of 128 on ours.
