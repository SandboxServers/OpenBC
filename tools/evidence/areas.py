"""Which code a verdict rests on: the areas of behaviour, the functions and data that make
each, and the areas each group of checks judges.

This map is a judgment, not a measurement. It errs to the side of "touched": a function no
line here names counts as shared code, and test_evidence.py fails until somebody says what
it is."""
import fnmatch
import re

# What no stock verdict rests on: logs, telemetry, mods, the bot, the client of our own.
NOTHING = 'nothing'
# Code that every game runs through and that serves no behaviour of its own.
SHARED = 'shared'

# Files whose every function is in these areas, unless FUNCTIONS names the function.
FILES = {
    'src/bot/*': [NOTHING],
    'src/client/*': [NOTHING],
    'src/toml/*': [NOTHING],
    'src/server/event_bus.c': [NOTHING],
    'src/server/module_loader.c': [NOTHING],
    'src/server/log.c': [NOTHING],
    'src/server/server_track.c': [NOTHING],
    'src/server/server_stats.c': [NOTHING],
    'src/shared/game/track.c': [NOTHING],
    'src/shared/protocol/client_transport.c': [NOTHING],
    'src/server/config.c': ['settings'],
    'src/server/main.c': [SHARED],
    'src/server/server_door.c': ['join'],
    'src/server/server_gunnery.c': ['weapons', 'ai'],
    'src/server/server_handshake.c': ['join'],
    'src/server/server_send.c': ['transport'],
    'src/server/server_ships.c': ['ai'],
    'src/server/server_updates.c': ['updates'],
    'src/server/network/access.c': ['join'],
    'src/server/network/gamespy.c': ['browser'],
    'src/server/network/master.c': ['browser'],
    'src/server/network/*': ['transport'],
    'src/shared/checksum/*': ['join'],
    'src/shared/game/collision.c': ['collision'],
    'src/shared/game/hull.c': ['hits', 'collision'],
    'src/shared/game/movement.c': ['movement'],
    'src/shared/game/ship_data.c': ['shipdata'],
    'src/shared/game/ship_power.c': ['power'],
    'src/shared/game/ship_state.c': ['ships'],
    'src/shared/game/torpedo_tracker.c': ['torpedo'],
    'src/shared/game/tractor.c': ['tractor'],
    'src/shared/game/viewer_update.c': ['updates'],
    'src/shared/game/world.c': ['world'],
    'src/shared/json/*': [SHARED],
    'src/shared/protocol/cipher.c': ['transport'],
    'src/shared/protocol/buffer.c': ['transport'],
    'src/shared/protocol/game_builders.c': ['messages'],
    'src/shared/protocol/game_events.c': ['messages'],
    'src/shared/protocol/handshake.c': ['join'],
    'src/shared/protocol/opcodes.c': [NOTHING],
}

# By name, over the file's own areas. The first line that matches counts.
FUNCTIONS = [(re.compile(p), a.split()) for p, a in [
    # server_dispatch.c, which does everything
    (r'bc_handle_payload|bc_handle_packet|handle_game_message|peer_name|object_owner_name|find_peer_by_object', SHARED),
    (r'send_answer|bc_handle_gamespy', 'browser'),
    (r'may_join|name_taken|make_name_unique|bc_mission_init_total_slots|host_slot', 'join'),
    (r'.*cloak.*', 'cloak'),
    (r'.*tractor.*', 'tractor'),
    (r'.*repair.*', 'repair'),
    (r'generate_damage_events|total_shields', 'damage repair messages'),
    (r'same_team_slots|class_damage_modifier|.*ledger.*|sync_peer_score_slot|check_limit_after_kill|seat_of_name|credit_the_gone|'
     r'tell_score|process_ship_kill|broadcast_team_scores|bc_mission_limit_rules|bc_ff_.*', 'scoring'),
    (r'end_game_locked|bc_check_time_limit|bc_end_round|reset_round_for_restart|start_new_round|bc_next_round_tick|'
     r'bc_keep_empty_server_open', 'round'),
    (r'send_team_chat', 'chat'),
    (r'.*wreck.*|.*removals?|note_ship_number|bc_note_ship_held|bc_forget_ship_numbers|forget_owed|.*late_repairs?|lose_ship', 'wrecks'),
    (r'peer_torpedo|bc_torpedo_.*|nearest_ship', 'torpedo weapons'),
    (r'square_axes|hull_point|apply_weapon_damage|seen_from_ship|beam_meets', 'hits damage'),
    (r'launch_pulse', 'torpedo weapons'),
    (r'numbers_known|note_numbers|is_weapon|names_no_weapon', 'weapons updates'),
    (r'.*phaser.*|note_start_firing|note_stop_firing|show_who_fires', 'weapons'),
    (r'scuttle|bc_lose_leaving_ship|bc_world_step', 'world wrecks'),
    (r'apply_collision.*|handle_collision_effect', 'collision damage'),
    (r'system_of_type|announce_switch|note_system_switch', 'power'),
    (r'handle_state_update_input|first_drop|creates_unreadably|names_anothers|a_ships_number|states_no_system|newer', 'updates ships'),
    # combat.c: beams, what flies, what a hit does, shields, cloak, the repair queue
    (r'.*shield.*|facing_holds|absorb_shields', 'shields'),
    (r'.*cloak.*', 'cloak'),
    (r'push_repair_event', 'repair messages'),
    (r'.*torpedo.*', 'torpedo weapons'),
    (r'.*phaser.*|.*bank.*|plant_feeds|beam_damage|beam_reaches|aim_from|in_arc|height_from_arc|world_to_ship|.*weapon.*|.*release.*', 'weapons'),
    (r'bc_combat_charge_tick', 'weapons power'),
    (r'bc_combat_find_hit_subsystems|in_reach|bc_combat_strike|bc_combat_apply_shot|bc_combat_ship_to_world', 'hits'),
    (r'lose_health|check_lost|hurt_ship|bc_combat_apply_.*|bc_combat_collision_.*', 'damage'),
    (r'generator_.*', 'shields power'),
    (r'bc_combat_beam_reaches', 'weapons'),
    (r'find_subsys_by_type|find_ser_entry_by_hp_index|condition', 'damage power'),
    (r'bc_holes_add', 'hits damage'),
    (r'bc_powered_efficiency', 'power'),
    (r'remove_old_ships', 'wrecks'),
    # ship_state.c and ship_power.c
    (r'bc_ship_start_dying|bc_ship_dying_tick', 'ships wrecks'),
    (r'bc_ship_set_hull_hp|bc_ship_own_part|bc_ship_part|add_slot|bc_ship_hit_order|assign_part', 'ships damage hits'),
    (r'bc_ship_engine_power', 'power movement'),
]]

# Data the server reads. Everything else under data/ counts as shared.
DATA = [
    ('data/*/ships/*/hull.json', ['hits', 'collision', 'shipdata']),
    ('data/*/ships/*/power.json', ['power', 'shipdata']),
    ('data/*/ships/*/serialization.json', ['updates', 'ships']),
    ('data/*/ships/*', ['shipdata']),
    ('data/*/projectiles/*', ['torpedo']),
    ('data/*/maps/*', ['world']),
    ('data/*/gamemodes/*', ['round', 'scoring', 'settings']),
    ('data/*/manifest.json', ['join']),
    ('manifests/*', ['join']),
]

# Every fight needs these, whatever it judges.
IN_EVERY_FLIGHT = ['join', 'transport', 'messages', 'updates', 'ships', 'shipdata']

# The areas each group of checks in checks.csv judges.
GROUPS = {
    'Evidence and instrumentation': [],         # about our tools; see tools_of() in verdicts
    'Coverage reconciliation': [],
    'Headless launch and discovery': ['join', 'browser', 'settings'],
    'Admission and identity': ['join', 'transport', 'settings'],
    'World, lifecycle and recovery': ['join', 'wrecks', 'updates', 'ships', 'world'],
    'Helm and host simulation': ['movement', 'updates', 'power'],
    'What each observer receives': ['updates', 'messages'],
    'Reference dispatcher': ['messages', 'transport'],
    'OpenBC wire inventory': ['messages', 'transport'],
    'Sensors, tactical selection and automation': ['ai', 'world', 'weapons', 'power'],
    'Engineering and resource accounting': ['power', 'updates', 'shipdata'],
    'Damage control': ['repair', 'damage', 'updates', 'shipdata'],
    'Shields': ['shields', 'damage', 'hits', 'power', 'shipdata'],
    'Cloaking and visibility': ['cloak', 'shields', 'power', 'updates'],
    'Shared weapon controls': ['weapons', 'torpedo', 'messages'],
    'Phasers and bank behavior': ['weapons', 'damage', 'hits', 'power', 'shipdata'],
    'Torpedoes, pulse weapons and tracking': ['torpedo', 'weapons', 'damage', 'hits', 'shipdata'],
    'Tractor beams': ['tractor', 'movement', 'shields', 'power'],
    'Hit resolution and destructive geometry': ['hits', 'damage', 'shields', 'shipdata', 'scoring'],
    'Ramming and environments': ['collision', 'damage', 'world', 'movement'],
    'Ship roster': ['shipdata', 'weapons', 'damage', 'power', 'movement'],
    'Projectile inventory': ['torpedo', 'weapons', 'damage'],
    'Rules, social play and mission scripts': ['scoring', 'round', 'chat', 'settings'],
    'Death, scoring and next round': ['scoring', 'round', 'wrecks', 'damage'],
    'System inventory': ['world', 'join', 'round'],
    'Transport and endurance': ['transport', 'updates', 'join'],
    'Dedicated policies and deployment': ['settings', 'join', 'round', 'browser'],
    'Full match acceptance': ['*'],
    'Interactions': ['*'],
}


def of_function(name, path):
    """The areas of a function or declaration in a file, or None if nothing names it."""
    of_file = next((a for p, a in FILES.items() if fnmatch.fnmatch(path, p)), None)
    if of_file == [NOTHING]:
        return of_file
    for pattern, areas in FUNCTIONS:
        if pattern.fullmatch(name):
            return areas
    return of_file


def ship_of(path):
    """The ship a data file is about, else None."""
    m = re.match(r'data/[^/]+/ships/([^/]+)/', path)
    return m.group(1) if m else None


def of_data(path):
    return next((a for p, a in DATA if fnmatch.fnmatch(path, p)), [SHARED])
