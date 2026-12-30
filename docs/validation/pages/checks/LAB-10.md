# LAB-10: Tests leave no servers running behind, checked on Windows, Linux and macOS.

[All checks](../README.md) > [Evidence and instrumentation](../categories/evidence-and-instrumentation.md) > LAB-10

> [!NOTE]
> **Prefinal**: this check is shown another way, and the result still holds. It is ready for the next release, which makes it final.

**How it is known:** By test.

## What is checked

**Do:** Run all test programs, then look for servers still running and ports still taken

**It passes when:** None on any system, also after a test that fails

## Proof

Shown by `test`: tests/test_leftovers.c (a failing, a killed and a timed-out test: the server's process ends and its port is free; Windows, Linux, and macOS by the Azure build) and tests/test_leftovers.py for tools/leftovers.py, which runs with every full check

On the lab PC every game and server is gone and its port free after runs that succeed and after runs made to fail halfway, on either server (fights-20261227-m0b, x1). One game that does not close no longer keeps the others open. On Linux the smoke test stopped the shell and not the server it had started; that is fixed. To do: the test programs' own check on Windows and macOS. Before: a memory-checker run of 27 December left 20 servers running in WSL for almost three hours, its tests ended by timeout, which atexit does not see. Now tests/die_with_us.h takes what a test started with it (a job object on Windows, PR_SET_PDEATHSIG on Linux), and tests/test_leftovers.c kills a test, ends one by SIGTERM and lets one fail: 3 of 3 on Linux. tools/leftovers.py says what a run left running. macOS has neither: there a small process of each test waits for the end of the test or of what it started (kqueue) and kills the latter if the test goes first. The macOS build of pull request 228 (3f4b57d) ran test_leftovers, which now checks that the server's process has ended and not only that it is silent: passed. Windows, work/next2 0109693: 55 of 55 suites, test_leftovers 3 of 3, and leftovers.py after them and the staged fights found 0 programs left running; Linux 55 of 55

**Note:** Astra's review of 6683ce6

**Test or tool:** tests/test_smoke_modules.c
