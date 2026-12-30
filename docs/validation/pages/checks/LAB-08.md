# LAB-08: Results only add up when every run was made under the same conditions, and our tests check that.

[All checks](../README.md) > [Evidence and instrumentation](../categories/evidence-and-instrumentation.md) > LAB-08

> [!NOTE]
> **Prefinal**: this check is shown another way, and the result still holds. It is ready for the next release, which makes it final.

**How it is known:** By test.

## What is checked

**Do:** Tie every verdict to one pair of runs: check, variant, builds, data, pilot and clock helper, with inputs, expected result and tolerance from a scene file

**It passes when:** Three pairs of the same variant and build close a check. Mixed variants or builds do not, and one row never stands for three pairs

## Proof

Shown by `test`: tests/test_validation.py: mixed variants, builds, data, pilot, helper, maps or missions never add up, one row never stands for three pairs, and a row without its digests or ages closes nothing

Pairs add up only if alike in variant, builds, original server and client, mission, map, ships, players, network, scene, data, pilot, helper and records, and none like them differs. END-16 is closed by three such pairs and opens again when one is swapped for an older pair or one of another client, server, build or map (tests/test_validation.py)

**Note:** Astra's review of 6683ce6

**Test or tool:** tools/validation.py
