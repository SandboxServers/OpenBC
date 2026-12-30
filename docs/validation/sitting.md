# One sitting for LAB-04 and LAB-06

About 30 minutes, of which you are needed for some 12. In this order, since LAB-04 wants a
freshly started PC and nothing else running. Both parts are one script each,
[tools/lab04.ps1](../../tools/lab04.ps1) and [tools/lab06.ps1](../../tools/lab06.ps1). Run from a
frozen checkout inside the lab folder (`build-win\sitting\tree`), they use that checkout's tools
and the programs in `build-win\sitting\bin`, and do not touch your own game installations.
The commands below are for the lab PC. Elsewhere, `-Lab` names the lab folder, `-Bin` the
programs, and `-DryRun` prints what a script would start without starting it.

## Before

1. Tell the coordinating Claude session that you are about to start, so that no fights,
   builds or public games run until you say you are done.
2. Restart the PC. Do the rest within a few hours.

## Part 1: LAB-04, a person at the controls (6 minutes, you for the first)

3. In a PowerShell window:

   ```
   pwsh -File $HOME\source\projects\OBC-wt-lab\build-win\sitting\tree\tools\lab04.ps1
   ```

4. Press Enter. Two game windows open side by side: click the one titled **Player Alpha**.
   The terminal names each action five seconds ahead and then says NOW:

   | The terminal says | You press |
   |---|---|
   | make Beta your target | **T** |
   | start your phasers and keep firing | hold **F** |
   | stop your phasers | let go of F |
   | start your torpedoes and keep firing | hold **X** |
   | stop your torpedoes | let go of X |
   | set your impulse to half | **5** |
   | set your impulse to zero | **0** |

5. Then leave the PC alone until it prints `Done` (five more runs, unattended).

## Part 2: LAB-06, the host's menus and the end of a round (10 minutes)

What the scripts offer is already listed in [stock-menus.md](stock-menus.md), and the way
in as a client is recorded. Missing is what a host sees. Press **Win+PrtScn** at every
*Photo*; the script collects the pictures.

6. In the same PowerShell window:

   ```
   pwsh -File $HOME\source\projects\OBC-wt-lab\build-win\sitting\tree\tools\lab06.ps1
   ```

   A private copy of the game starts in a window without a frame at the top left, with the
   settings of a first start. Keep it on screen; do not minimize it. Choose Multiplayer, Host.
   - *Photo 1:* the first page as it comes, nothing changed.
   - Choose LAN. Open the list of games. *Photo 2.*
   - Tick Dedicated server, *Photo 3* (what goes away or greys out), then untick it.
   - Pick the first game (Mission1) and go on.
7. The page before the round.
   - *Photo 4:* as it comes.
   - Open each list and photograph it open: time limit, score limit, player limit, star
     system (*Photos 5 to 8*).
   - Choose time limit **5**, score limit **1** (10,000 points), any star system, a
     Sovereign. *Photo 9:* the ship page.
   - Start.
8. Once your ship is flying, go to the PowerShell window (Alt+Tab) and press Enter. The
   script brings in a bot to shoot at and says when it is in, after a quarter of a minute.
9. Back in the game, open the options window (Esc).
   - *Photo 10:* the player list with its scores and whatever buttons stand by the bot's
     name (boot, ban).
10. Close it and destroy the bot (**T**, **F**, **X**) until the round ends: by the score,
    or at the latest after the five minutes.
    - *Photo 11:* the screen the round ends with, as it comes.
    - Use its button for the next round. *Photo 12:* what you are asked then.
11. Quit the game, then press Enter in the PowerShell window. It stops the bot and says how
    many photos it kept.
12. The script then times shots for LAB-11 on the quiet PC, about 10 minutes, unattended.
    When it prints `Done`, say that you are done, and add anything that struck you: a greyed option, a value that
    was not remembered, something that needed another choice first.

No password is needed.
