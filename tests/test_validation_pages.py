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
    confirmed = {'A-1': {}}
    assert pages.state_of(check('Matched'), held('holds'), confirmed) == 'Final'
    assert pages.state_of(check('Matched'), held('differs'), confirmed) == 'Different'
    for state in ('ground', 'old', 'unknown'):
        assert pages.state_of(check('Matched'), held(state), {}) == 'To renew', state
    assert pages.state_of(check('Matched'), held('old'), confirmed) == 'To renew'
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


def test_an_undrawn_run_is_no_part_of_a_proof():
    def run(rid, screen, variant=''):
        return {'case_id': 'A-1', 'run_id': rid, 'status': 'Matched', 'screen': screen,
                'scene': 'handoff 1 x', 'variant': variant}
    drawn, unseen = [run('a', 'drawn')], run('b', 'undrawn', 'other')
    assert [r['run_id'] for r in pages.counted('A-1', drawn + [unseen])] == ['a']
    assert pages.claim(check('Matched'), drawn + [unseen]) == pages.claim(check('Matched'), drawn)
    assert 'docs/validation/proven-undrawn.txt' in pages.RESTS_ON


def test_a_page_says_what_was_seen_undrawn_only():
    def run(screen, scene):
        return {'screen': screen, 'scene': scene}
    proven, other = run('undrawn', 'controls 1 x'), run('undrawn', 'shieldgen 1 x')
    assert pages.undrawn_note([proven, run('drawn', 'shieldgen 1 x')]) == []
    assert 'Every run listed here (scene shieldgen)' in pages.undrawn_note([other])[0]
    assert '1 of the 2 runs listed here' in pages.undrawn_note([other, proven])[0]


def test_a_commit_alone_changes_nothing():
    old = [{'check': 'A-1', 'state': 'holds', 'commit': 'aaa', 'changes': '', 'date': '2027-01-02'}]
    new = [dict(old[0], commit='bbb')]
    assert pages.kept_commit(old, new) is old
    assert pages.kept_commit(old, [dict(new[0], state='old')])[0]['commit'] == 'bbb'
    assert pages.kept_commit([], new) is new


def test_release_rows():
    row = {'release': 'v1', 'date': '2027-01-02', 'commit': 'a' * 12, 'check': 'A-1', 'status': 'Matched',
           'claim': 'c' * 12, 'standing': 'holds', 'recorded_proof': 'r1'}
    checks = [check('Matched'), check('Proven', 'A-2')]
    assert validation.release_problems([row, dict(row, check='A-2', status='Proven')], checks) == []
    for bad in ({'check': 'Z-9'}, {'status': 'Open'}, {'standing': 'old'}, {'commit': 'abc'},
                {'date': 'today'}, {'recorded_proof': ''}, {'claim': ''}):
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


def test_alike_runs_keep_their_names():
    run = {'date': '2027-01-02', 'variant': 'v', 'scene': '', 'openbc_build': 'b', 'status': 'Matched', 'actual': 'same'}
    lines = pages.run_table([dict(run, run_id='k2-mates'), dict(run, run_id='k1-mates'), dict(run, run_id='k1-mates')])
    assert len(lines) == 3, lines
    for anchor in ('run-k1-mates"', 'run-k1-mates-2"', 'run-k2-mates"'):
        assert anchor in lines[2], anchor


def test_final_is_bound_to_the_claim():
    was = dict(check('Matched'), lane='Paired', action='a', grade='g', source='s', summary='x')
    run = {'case_id': 'A-1', 'run_id': 'r1', 'status': 'Matched', 'variant': 'v', 'tolerance': '1'}
    row = {'release': 'v1', 'check': 'A-1', 'claim': pages.claim(was, [run])}
    assert set(pages.confirmed([row], [was], [run], [])) == {'A-1'}
    # reworded summary, another run flown the same way: the same claim
    assert pages.confirmed([row], [dict(was, summary='y')], [dict(run, run_id='r2')], [])
    for changed in ({'status': 'Deviation'}, {'grade': 'less'}, {'action': 'b'}, {'lane': 'x'}, {'source': 't'}):
        assert not pages.confirmed([row], [dict(was, **changed)], [run], []), changed
    assert not pages.confirmed([row], [was], [dict(run, tolerance='2')], [])
    assert not pages.confirmed([row], [was], [run], [{'id': 'A-1', 'way': 'hand'}])


def test_the_same_records_make_the_same_pages():
    one = dict(check('Open'), group='G', summary='', action='a', grade='g', evidence='', finding='', note='',
               hook='', issue='', build='')
    assert pages.build([one], [], [], [], []) == pages.build([dict(one)], [], [], [], [])


def test_another_experiment_is_another_claim():
    was = check('Matched')
    run = {'case_id': 'A-1', 'run_id': 'r1', 'status': 'Matched', 'variant': 'v', 'tolerance': '', 'scene': 's 1 aaaa',
           'mission': 'Mission1', 'system': '1', 'ships': 'x', 'network': 'lan', 'inputs': 'i', 'expected': 'e'}
    before = pages.claim(was, [run])
    for key in ('scene', 'mission', 'system', 'ships', 'network'):
        assert pages.claim(was, [dict(run, **{key: 'other'})]) != before, key
    # with a scene, its inputs are the scene's; without one they are the run's own
    assert pages.claim(was, [dict(run, inputs='j', expected='f')]) == before
    bare = dict(run, scene='')
    for key in ('inputs', 'expected'):
        assert pages.claim(was, [dict(bare, **{key: 'other'})]) != pages.claim(was, [bare]), key


def test_no_release_from_records_that_fail_their_check():
    kept = pages.sound, pages.table, pages.save
    saved = []
    pages.sound, pages.table, pages.save = lambda: False, lambda name: [], lambda *a: saved.append(a)
    try:
        pages.release('v1')
    except SystemExit as stop:
        assert 'validation.py check' in str(stop)
    else:
        raise AssertionError('released')
    finally:
        pages.sound, pages.table, pages.save = kept
    assert not saved


def test_no_release_with_a_changed_test():
    kept = pages.sound, pages.table, pages.subprocess.run
    asked = []

    def run(command, **how):
        asked.append(command)
        return type('Done', (), {'stdout': ' M tests/test_x.c\n'})()
    pages.sound, pages.table, pages.subprocess.run = lambda: True, lambda name: [], run
    try:
        pages.release('v1')
    except SystemExit as stop:
        assert 'uncommitted' in str(stop)
    else:
        raise AssertionError('released')
    finally:
        pages.sound, pages.table, pages.subprocess.run = kept
    assert 'tests' in asked[0]


def test_a_newer_scene_does_not_renew_the_recorded_proof():
    got = {'id': 'A-1', 'state': 'holds', 'variants': [{'scene': 's 1 aaaa'}], 'renewed': [{'scene': 's 2 bbbb'}]}
    row = pages.standing_row(got, 'c' * 12, '2027-01-02')
    assert row['state'] == 'old' and 's 2 bbbb' in row['changes'], row
    assert pages.state_of(check('Matched'), {'A-1': row}, {'A-1': {}}) == 'To renew'
    same = dict(got, renewed=[{'scene': 's 1 aaaa'}])
    assert pages.standing_row(same, 'c' * 12, '2027-01-02')['state'] == 'holds'


def test_a_run_of_ours_alone_is_not_a_paired_one():
    one = dict(check('Inconclusive'), group='G', summary='', action='a', grade='g', evidence='', finding='', note='',
               hook='', issue='', build='')
    run = {'case_id': 'A-1', 'run_id': 'r1', 'date': '2027-01-02', 'variant': '', 'scene': '', 'openbc_build': 'b',
           'status': 'Inconclusive', 'actual': 'x', 'reference_build': 'none: ours only'}
    text = pages.build([one], [run], [], [], [])['checks/A-1.md']
    assert 'Paired runs' not in text and 'paired games' not in text and 'Runs with no comparison' in text
    for build in ('81d884e1922c', 'original 1.1 dedicated server', 'original 1.1 dedicated server 81d884e1922c'):
        text = pages.build([one], [dict(run, reference_build=build)], [], [], [])['checks/A-1.md']
        assert '## Paired runs' in text and 'paired games' in text and 'no comparison' not in text, build
    for build in ('recorded three-player game', ''):
        assert not pages.paired(dict(run, reference_build=build)), build


def test_a_run_of_the_original_alone_is_not_a_paired_one():
    one = dict(check('Inconclusive'), group='G', summary='', action='a', grade='g', evidence='', finding='', note='',
               hook='', issue='', build='')
    run = {'case_id': 'A-1', 'run_id': 'r1', 'date': '2027-01-02', 'variant': '', 'scene': '',
           'status': 'Inconclusive', 'actual': 'x', 'reference_build': 'original 1.1 dedicated server'}
    for build in ('not applicable', 'none, original only', 'none: the original on both sides', ''):
        text = pages.build([one], [dict(run, openbc_build=build)], [], [], [])['checks/A-1.md']
        assert '## Runs of the original alone' in text and 'Seen in the original alone' in text, build
        assert 'Paired runs' not in text and 'paired games' not in text, build


def test_another_number_of_peers_is_another_claim():
    was = check('Matched')
    run = {'case_id': 'A-1', 'status': 'Matched', 'peers': '2'}
    assert pages.claim(was, [run]) != pages.claim(was, [dict(run, peers='3')])


def test_a_release_with_nothing_ready_is_refused():
    kept = pages.sound, pages.table, pages.save, pages.refresh, pages.subprocess.run
    saved = []
    pages.sound, pages.table, pages.save = lambda: True, lambda name: [], lambda *a: saved.append(a)
    pages.refresh = lambda target: True
    pages.subprocess.run = lambda command, **how: type('Done', (), {'stdout': ''})()
    try:
        pages.release('v1')
    except SystemExit as stop:
        assert 'nothing recorded' in str(stop)
    else:
        raise AssertionError('released')
    finally:
        pages.sound, pages.table, pages.save, pages.refresh, pages.subprocess.run = kept
    assert not saved


if __name__ == '__main__':
    test_states()
    test_release_gate()
    test_an_undrawn_run_is_no_part_of_a_proof()
    test_a_page_says_what_was_seen_undrawn_only()
    test_pages_hide_disk_paths_and_say_how_known()
    test_a_commit_alone_changes_nothing()
    test_release_rows()
    test_missing_lab()
    test_release_names_the_commit_it_was_asked_about()
    test_alike_runs_keep_their_names()
    test_final_is_bound_to_the_claim()
    test_the_same_records_make_the_same_pages()
    test_another_experiment_is_another_claim()
    test_no_release_from_records_that_fail_their_check()
    test_no_release_with_a_changed_test()
    test_a_newer_scene_does_not_renew_the_recorded_proof()
    test_a_run_of_ours_alone_is_not_a_paired_one()
    test_a_run_of_the_original_alone_is_not_a_paired_one()
    test_another_number_of_peers_is_another_claim()
    test_a_release_with_nothing_ready_is_refused()
    print('20/20 passed')
