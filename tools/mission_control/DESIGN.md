# Why the page looks as it does

## Who looks, when, with which question

| when | where | question | what must answer it |
|---|---|---|---|
| passing by | phone | must I do something? is it still running? | the headline, without scrolling |
| sitting down | wide screen, left open | what is everybody doing? are seats empty, and why? | the home view, one screen |
| after hours away | laptop | what happened? are we closer? | progress, the event list |
| something is odd | any | which session, flight, machine, branch? | the views behind, one click |
| deciding | phone or desk | what are my options, what is recommended? | the decision, with its buttons |

The questions asked most often before the page existed: are tests running; how deep is the
queue; why are seats empty; what does each session do now and next; is finished work pushed
and in a pull request.

## Rules

- **Dark cockpit.** Quiet greys when all is well. Colour means "differs", and never alone:
  a shape and a word go with it (◆ you, ▲ broken, ○ watch).
- **Few alarms, each actionable.** Three kinds only. A draft's red build, an idle machine with
  nothing queued, or a session with helpers at work is no alarm. Each alarm has a test that
  raises it and shows the same state without the trouble quiet.
- **Every number has an age.** A panel names how old its source is. A source that fails keeps
  its old numbers, says so, and is an alarm. A lost connection greys the page.
- **Empty capacity explains itself**, but "nothing is queued" is said once, not on every line.
- **Sessions are the centre.** What it does now in its own words, what it waits for, and a
  12-hour strip that shows at a glance who worked and who went quiet.
- **Plain words.** "Seen, not fixed", not a status code.

## Designs tried

Three different ones, each on live data at phone (390), laptop (1440) and wide (2560):

1. **Alarms first, number tiles.** The alarm list and one line per session worked. The tiles
   were numbers without meaning or trend and pushed things off the phone.
2. **Pipeline** (found, fixed, checked, in main; queue, seats, ended). Answered "how far" and
   "why empty" best. Titles cut to nonsense; no sessions, no alarms.
3. **Twelve-hour timeline.** Who worked and who stopped, at once. No meaning of the gaps, and
   nothing to act on.

The page takes the alarm list and session lines of 1, the counted stages and empty-seat reasons
of 2, and the strips of 3 beside each session.

## Second round: other ways of looking

| design | what it is | verdict |
|---|---|---|
| D, wiring diagram | sessions → coordinator → build → machines → main, in fixed places | dropped: says less than the home view, the lines carry no information, nothing fits on a phone |
| E, written briefing | sentences: what is yours, what is wrong, what happened in six hours | its "last six hours" is now a panel; the prose itself scans badly for thirteen sessions |
| G, one square per check | every validation check as a square, colour and shape for its state | now the Progress view: the gaps show at once, which percentages hid |

## The design that stayed

Eight designs stood side by side for a while. One was kept: the console of the USS Dauntless, in
three displays. It is the one for people who play the game and do not know the project. What it
settled:

- **A visitor first, the lab behind.** Five stations and a guide; everything of the lab is one step further, under Test lab.
- **A question before a code.** "Do the repair crews agree?", then the answer, then REPAIR-02 and the evidence.
- **A mark, a word and a colour** for every state, never a colour alone.
- **No number for decoration.** What stands on a station key is counted.
- **An example is called one.** The picture that explains the battle display says that it is no battle.
