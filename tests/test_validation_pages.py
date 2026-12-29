#!/usr/bin/env python3
"""What a check's page calls it: final only on a release, never while its proof is old."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))

import validation                   # noqa: E402
import validation_pages as pages    # noqa: E402


def check(status, cid='A-1'):
    return {'id': cid, 'status': status}


def held(state, cid='A-1'):
    return {cid: {'state': state}}


def test_states():
    assert pages.state_of(check('In progress'), held('holds'), {}) == 'In progress'
    assert pages.state_of(check('Matched'), held('holds'), {}) == 'Prefinal'
    assert pages.state_of(check('Matched'), held('holds'), {'A-1': {}}) == 'Final'
    assert pages.state_of(check('Matched'), held('differs'), {'A-1': {}}) == 'Different'
    for state in ('ground', 'old', 'unknown'):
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


def test_a_commit_alone_changes_nothing():
    old = [{'check': 'A-1', 'state': 'holds', 'commit': 'aaa', 'changes': '', 'date': '2027-01-02'}]
    new = [dict(old[0], commit='bbb')]
    assert pages.kept_commit(old, new) is old
    assert pages.kept_commit(old, [dict(new[0], state='old')])[0]['commit'] == 'bbb'
    assert pages.kept_commit([], new) is new


def test_release_rows():
    row = {'release': 'v1', 'date': '2027-01-02', 'commit': 'a' * 12, 'check': 'A-1', 'status': 'Matched',
           'standing': 'holds', 'recorded_proof': 'r1'}
    checks = [check('Matched'), check('Proven', 'A-2')]
    assert validation.release_problems([row, dict(row, check='A-2', status='Proven')], checks) == []
    for bad in ({'check': 'Z-9'}, {'status': 'Open'}, {'standing': 'old'}, {'commit': 'abc'},
                {'date': 'today'}, {'recorded_proof': ''}):
        assert len(validation.release_problems([dict(row, **bad)], checks)) == 1, bad
    assert len(validation.release_problems([row, row], checks)) == 1
    assert len(validation.release_problems([row, dict(row, check='A-2', commit='b' * 12)], checks)) == 1


def test_missing_lab(tmp=os.path.join(os.path.dirname(os.path.abspath(__file__)), 'no-such-root')):
    assert 'renewals.tsv' in pages.missing(tmp)


def test_release_names_the_commit_it_was_asked_about():
    held = {'A-1': {'state': 'holds', 'commit': 'old-snapshot'}}
    runs = [{'case_id': 'A-1', 'run_id': 'r1', 'status': 'Matched'}]
    rows = pages.release_rows('v1', 'b' * 12, '2027-01-02', [check('Matched'), check('Open', 'A-2')], runs, [], held)
    assert [(r['check'], r['commit'], r['recorded_proof']) for r in rows] == [('A-1', 'b' * 12, 'r1')]
    assert validation.release_problems(rows, [check('Matched')]) == []


if __name__ == '__main__':
    test_states()
    test_release_gate()
    test_pages_hide_disk_paths_and_say_how_known()
    test_a_commit_alone_changes_nothing()
    test_release_rows()
    test_missing_lab()
    test_release_names_the_commit_it_was_asked_about()
    print('7/7 passed')
