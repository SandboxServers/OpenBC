#!/usr/bin/env python3
"""What a check's page calls it: final only on a release, never while its proof is old."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))

import validation_pages as pages    # noqa: E402


def check(status, cid='A-1'):
    return {'id': cid, 'status': status}


def held(state, cid='A-1'):
    return {cid: {'state': state}}


def test_states():
    assert pages.state_of(check('In progress'), held('holds'), {}) == 'In progress'
    assert pages.state_of(check('Matched'), held('holds'), {}) == 'Prefinal'
    assert pages.state_of(check('Matched'), held('holds'), {'A-1': {}}) == 'Final'
    for state in ('ground', 'old', 'differs', 'unknown'):
        assert pages.state_of(check('Matched'), held(state), {}) == 'To renew', state
    assert pages.state_of(check('Matched'), held('old'), {'A-1': {}}) == 'To renew'
    assert pages.state_of(check('Matched'), {}, {}) == 'To renew'


def test_release_gate():
    checks = [check('Matched', 'A-1'), check('Proven', 'A-2')]
    now = {**held('holds', 'A-1'), **held('old', 'A-2')}
    assert pages.lost_since(checks, now, {'A-1', 'A-2'}) == ['A-2']
    assert pages.lost_since(checks, now, {'A-1'}) == []


def test_pages_hide_disk_paths_and_say_how_known():
    one = {'id': 'A-1', 'status': 'In progress', 'group': 'G', 'summary': '', 'action': 'a', 'grade': 'g',
           'evidence': 'seen (B:/openbc/fights-x/tap)', 'finding': '', 'note': '', 'hook': '', 'issue': '',
           'build': ''}
    made = pages.build([one], [], [], [], [])
    assert set(made) == {'README.md', 'categories/g.md', 'checks/A-1.md'}
    assert 'B:/' not in made['checks/A-1.md'] and '(tap)' in made['checks/A-1.md']
    assert 'Recorded notes, no paired runs' in made['checks/A-1.md']
    assert 'not an all-clear' in made['README.md']


if __name__ == '__main__':
    test_states()
    test_release_gate()
    test_pages_hide_disk_paths_and_say_how_known()
    print('3/3 passed')
