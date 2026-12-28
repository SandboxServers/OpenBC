# Ships flown by the server

Asked for by the project owner on 2026-12-27. Work starts after the full match on both
servers (RUN-01), because the ships fight by the damage rules that are being corrected
until then.

## Goal

The server flies ships of its own, without a client or a seat for each. Players order
them about in the game's chat, so a stock client needs no mod.

## What there is

- The original can do it: a ship without a player has its own message (create object,
  not create player object) and player number 0. Its fourth mission has a starbase like
  that. No one has tried a flying one on stock clients.
- `src/bot/` flies, rams, fires phasers and torpedoes, and takes orders by chat.
- The game's single-player scripts (`scripts/AI`) show how its own ships fight.

## Steps

1. One such ship before two stock clients: do both see it, target it, hurt it, and see
   it die? Everything else depends on this.
2. Ships that are not tied to one of the nine connections in the server: damage, power,
   repair, collisions, position updates.
3. Players who join late, death and return of these ships.
4. Orders by chat, for one's own ships only: attack, defend, disable, help, stop.
5. Fighting: evade torpedoes, choose a side, manage power; easy, normal and hard.
   Compared with the original's own AI in the lab.

## To decide

- Points: the original's deathmatch gives none for a ship without a player, and does not
  list it on the scoreboard. Proposed: the same, with an option to count them.
- How many ships a player may command, and who may add them.
