# LAB-09: One command runs all the tool tests and the record check on Windows; Linux and macOS still to do.

[All checks](../README.md) > [Evidence and instrumentation](../categories/evidence-and-instrumentation.md) > LAB-09

> [!NOTE]
> **Prefinal**: this check is shown another way, and the result still holds. It is ready for the next release, which makes it final.

**How it is known:** By test.

## What is checked

**Do:** Run every Python test and the record check with one command, make test-lab

**It passes when:** A failing script fails the command, and a script that is not on its list is reported

## Proof

Shown by `test`: tests/test_lab_runner.py: a script that fails, crashes, runs nothing or has no cases fails the command; every .py file in tests is run, so there is no list to be left off. make test-lab ran 11 of 11 on Linux, the same script on Windows. Limits: not run on macOS, and no make on the Windows of the lab

make test-lab runs the five scripts and the record check, and fails when a script runs nothing. The script behind it ran on Windows; make itself on Linux and macOS still to do

**Note:** Astra's review of 6683ce6
