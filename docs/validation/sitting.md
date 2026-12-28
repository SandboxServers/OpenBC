# One sitting for LAB-04 and LAB-06

About 20 minutes, of which you are needed for some 12. In this order, since LAB-04 wants a
freshly started PC and nothing else running.

## Before

1. Tell the coordinating Claude session that you are about to start, so that no fights or
   builds run until you say you are done.
2. Restart the PC. Do the rest within a few hours.

## Part 1: LAB-04, a person at the controls (6 minutes, you for the first)

3. In a PowerShell window:

   ```
   pwsh -File C:\Users\Steve\source\projects\OBC-wt-lab\build-win\shared\lab04.ps1
   ```

4. Press Enter, click Alpha's window, and do what the terminal says when it says NOW.
5. Then leave the PC alone until it prints `Done` (five more runs, unattended).

## Part 2: LAB-06, the host's menus and the end of a round (10 minutes)

What the scripts offer is already listed in [stock-menus.md](stock-menus.md), and the way
in as a client is recorded. Missing is what a host sees. Use your own installation, and
press **Win+PrtScn** at every *Photo* (the pictures land in Pictures\Screenshots).

6. Start the game, Multiplayer, Host.
   - *Photo 1:* the first page as it comes, nothing changed.
   - Choose LAN. Open the list of games. *Photo 2.*
   - Tick Dedicated server, *Photo 3* (what goes away or greys out), then untick it.
   - Pick the first game (Mission1) and go on.
7. The page before the round.
   - *Photo 4:* as it comes.
   - Open each list and photograph it open: time limit, score limit, player limit, star
     system (*Photos 5 to 8*).
   - Choose score limit **1**, any star system, a Sovereign. *Photo 9:* the ship page.
   - Start.
8. In a second PowerShell window, give the game somebody to shoot at:

   ```
   cd C:\Users\Steve\source\projects\OBC-wt-m0
   $bin = 'C:\Users\Steve\source\projects\OBC-wt-lab\build-win\m0-bin-quiet'
   & "$bin\openbc-bot.exe" --join 127.0.0.1:22101 --from 127.0.0.2 --name Bot `
       --data "$bin\data\vanilla-1.1" --answers manifests\vanilla-1.1-answers.txt `
       --behavior idle --weapons none --respawn 15
   ```

9. In the game open the options window (Esc).
   - *Photo 10:* the player list with its scores and whatever buttons stand by the bot's
     name (boot, ban).
10. Close it and destroy the bot until the round ends.
    - *Photo 11:* the screen the round ends with, as it comes.
    - Use its button for the next round. *Photo 12:* what you are asked then.
11. Quit the game, and stop the bot with Ctrl+C.
12. Say that you are done, and add anything that struck you: a greyed option, a value that
    was not remembered, something that needed another choice first.

No password is needed. If you set one out of curiosity, clear it again: the game keeps it.
