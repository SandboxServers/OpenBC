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
    'src/bot/replay.c': [NOTHING],              # openbc-replay, another program
    'src/bot/*': ['bot'],                       # judged only for results flown with a bot in it
    'src/client/*': [NOTHING],
    'src/toml/*': [NOTHING],
    'src/shared/telemetry/*': [NOTHING],        # off unless asked for; that off does nothing
    'src/server/server_tel.c': [NOTHING],       # is for a test to show
    'src/server/event_bus.c': [NOTHING],
    'src/server/module_loader.c': [NOTHING],
    'src/server/log.c': [NOTHING],
    'src/server/script/*': [NOTHING],           # runs a mod's scripts; none in a stock game
    'src/server/server_mode.c': ['scoring', 'round', 'ai', 'join'],
    'src/server/server_lab.c': [NOTHING],       # only with --lab-orders
    'src/server/server_console.c': [NOTHING],   # only with --console
    'src/server/server_admin.c': [NOTHING],     # what an owner types; the original has nothing like it
    'src/server/server_rcon.c': [NOTHING],      # only with --rcon
    'src/server/server_random.c': [NOTHING],
    'src/server/server_rebind.c': ['join'],      # a player whose port changes
    'src/server/shot_record.c': [NOTHING],      # our own counting; the original has none
    'src/server/server_rotation.c': [NOTHING],  # only with --maps, but for bc_rotation_name_map
    'src/server/server_scripts.c': [NOTHING],   # only with --scripts
    'src/server/server_script_game.c': [NOTHING],       # the same
    'src/server/server_script_mission.c': [NOTHING],    # the same, and for no mission of the original's
    'src/server/server_script_later.c': [NOTHING],      # what it puts off
    'src/server/server_script_math.c': [NOTHING],       # their points and matrices
    'src/server/server_script_events.c': [NOTHING],     # who hears of what in them
    'src/server/server_script_parts.c': [NOTHING],      # the ships' systems
    'src/server/server_script_helm.c': [NOTHING],       # flying them
    'src/server/server_script_native.c': [NOTHING],     # whom they attack, what they steer clear of
    'src/server/server_script_guns.c': [NOTHING],       # their weapons
    'src/server/server_script_orders.c': [NOTHING],     # their orders
    'src/server/server_script_story.c': [NOTHING],      # a story's sequences: no multiplayer of the original's
    'src/server/server_script_ship.c': [NOTHING],       # their ships and groups
    'src/server/server_captains.c': [NOTHING],  # only with --captains; what they do is the bot's
    'src/server/server_tel.c': [NOTHING],       # telemetry: told, never asked
    'src/shared/telemetry/*': [NOTHING],
    'src/server/server_track.c': [NOTHING],
    'src/shared/log/writer.c': [NOTHING],
    'src/shared/log/flood.c': [NOTHING],        # off unless asked for (--log-flood-cap)
    'src/shared/net/token_bucket.c': ['weapons', 'torpedo'],  # which bolts are taken from a player
    'src/server/server_stats.c': [NOTHING],
    'src/shared/game/track.c': [NOTHING],
    'src/shared/protocol/client_transport.c': [NOTHING],
    'src/server/config.c': ['settings'],
    'src/server/main.c': [SHARED],
    'src/server/server_dock.c': ['repair'],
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
    'src/shared/game/hull_model.c': ['hits'],
    'src/shared/game/movement.c': ['movement'],
    'src/shared/game/helm.c': ['movement'],
    'src/shared/game/ship_data.c': ['shipdata'],
    'src/shared/game/script_order.c': ['join'],
    'src/shared/game/ship_power.c': ['power'],
    'src/shared/game/ship_state.c': ['ships'],
    'src/shared/game/torpedo_tracker.c': ['torpedo'],
    'src/shared/game/tractor.c': ['tractor'],
    'src/shared/game/viewer_update.c': ['updates'],
    'src/shared/game/world.c': ['world'],
    'src/shared/json/*': [SHARED],
    'src/shared/text/*': [NOTHING],             # "did you mean", for a mistyped option
    'src/shared/protocol/cipher.c': ['transport'],
    'src/shared/protocol/buffer.c': ['transport'],
    'src/shared/protocol/game_builders.c': ['messages'],
    'src/shared/protocol/game_events.c': ['messages'],
    'src/shared/protocol/client_fix.c': ['join'],
    'src/shared/protocol/handshake.c': ['join'],
    'src/shared/protocol/opcodes.c': [NOTHING],
}

# By name, over the file's own areas. The first line that matches counts.
FUNCTIONS = [(re.compile(p), a.split()) for p, a in [
    # the cases of the dispatcher, by the message they take
    (r'(?:handle|do)_game_message: case .*CHAT.*', 'chat'),
    (r'(?:handle|do)_game_message: case .*TEAM_MESSAGE.*', 'chat scoring'),
    (r'(?:handle|do)_game_message: case .*(TORP|PULSE).*', 'torpedo weapons messages'),
    (r'(?:handle|do)_game_message: case .*(FIRING|PHASER).*', 'weapons messages'),
    (r'(?:handle|do)_game_message: case .*CLOAK.*', 'cloak messages'),
    (r'(?:handle|do)_game_message: case .*REPAIR.*', 'repair messages'),
    (r'(?:handle|do)_game_message: case .*COLLISION.*', 'collision messages'),
    (r'(?:handle|do)_game_message: case .*STATE_UPDATE.*', 'updates messages'),
    (r'(?:handle|do)_game_message: case .*(OBJ|ENTER_SET|WARP).*', 'ships messages'),
    (r'(?:handle|do)_game_message: case .*NEW_PLAYER.*', 'join messages'),
    (r'(?:handle|do)_game_message: case .*RESTART.*', 'round messages'),
    (r'(?:handle|do)_game_message: case .*', 'messages'),
    (r'(?:handle|do)_game_message', SHARED),
    # named by their owners (2026-12-28)
    (r'first_drop|creates_unreadably|names_anothers|a_ships_number|system_numbers|states_no_system',
     'messages updates ships'),
    (r'bc_relay_to_others|bc_send_to_all', 'messages transport'),
    (r'(?:bc_)?handle_packet', 'transport'),
    (r'bc_handle_connect|bc_handle_peer_disconnect|connect_rate_limited|tell_of_leaver', 'join transport'),
    (r'bc_wrecks_burn_out|bc_wrecks_tick|delete_wreck|bc_forget_seat_wrecks|bc_clear_seat_wreck|bc_seat_wreck_seconds|'
     r'clear_wreck_under|note_ship_number|bc_note_ship_held|remove_old_ships|send_old_removals|bc_forget_ship_numbers|'
     r'start_new_round|bc_game_clock_restarted', 'wrecks round ships updates'),
    (r'bc_people_present|bc_tick_game_clock|bc_restart_captains', 'join round'),
    (r'bc_seat_wait_tick', 'join ships updates'),
    (r'bc_send_ship_as_it_is', 'join transport ships updates'),
    (r'bc_server_ships_tell_all', 'ai ships updates'),
    (r'bc_ships_bounce|resting|push|take', 'collision movement updates'),
    (r'numbers_known|note_numbers|is_weapon|names_no_weapon|system_numbers', 'messages weapons torpedo'),
    (r'tell_switch|mend_first_switch|echo_early_switch', 'shields tractor repair'),
    (r'bc_combat_apply_shot', 'hits damage'),
    (r'shield_weapon', 'shields damage'),
    (r'bc_combat_release_past_shields|apply_phaser_hits|release_phasers', 'weapons damage'),
    (r'bc_torpedo_hit', 'torpedo weapons damage'),
    (r'load_hull|load_hull_model|load_runs|load_digits|load_points', 'hits collision shipdata'),
    (r'world_to_ship', 'weapons hits shields collision'),
    (r'find_reconnect_score_by_name|reserve_reconnect_score_slot|store_reconnect_score|bc_try_restore_reconnect_score|'
     r'name_taken|make_name_unique', 'join scoring'),
    (r'bc_server_ships_start|bc_server_ships_tick|bc_server_starbase_place', 'ai round'),
    (r'bc_combat_shield_tick|shield_level|absorb_shields|charge_lowered_shields|shields_up|bc_shields_switched_on|'
     r'bc_combat_shield_facing', 'shields power damage hits'),
    (r'part_disabled', 'power'),
    (r'bc_ship_sensor_range|bc_ship_sees_target|shows', 'ai world weapons'),
    (r'bc_ship_sees', 'tractor ai'),
    # server_dispatch.c, which does everything
    (r'bc_handle_payload|bc_handle_packet|handle_game_message|peer_name|object_owner_name|find_peer_by_object', SHARED),
    (r'send_answer|bc_handle_gamespy|bc_refresh_query_info', 'browser'),
    (r'may_join|name_taken|make_name_unique|bc_mission_init_total_slots|host_slot', 'join'),
    (r'.*cloak.*', 'cloak'),
    (r'.*tractor.*', 'tractor'),
    (r'.*repair.*', 'repair'),
    (r'generate_damage_events|(bc_)?announce_damage|total_shields', 'damage repair messages'),
    (r'same_team_slots|on_ships_team|record_gone_damage|class_damage_modifier|.*ledger.*|sync_peer_score_slot|check_limit_after_kill|bc_check_score_limit|heir_of|hand_score_on|seat_of_name|credit_the_gone|'
     r'tell_score|process_ship_kill|broadcast_team_scores|bc_mission_limit_rules|bc_ff_.*', 'scoring'),
    (r'end_game_locked|send_end_game|log_scoreboard|end_or_say_again|bc_check_time_limit|bc_end_round|reset_round_for_restart|bc_restart_round|start_new_round|bc_next_round_tick|'
     r'bc_keep_empty_server_open|in_the_game|somebody_warping|warp_settled|nobody_in_warp|watch_warps|tick_waiting_round|ask_not_to_warp|end_held_back|send_owed_end|send_end_game_to|owes_end', 'round'),
    (r'has_clock', 'round join'),             # who is sent the round's clock
    (r'send_(one_)?mission_init', 'round join'),        # every player who joins gets one
    (r'bc_rotation_name_map', 'join world ships'),       # at every start, with --maps or without
    # only with --captains
    (r'bc_captains_alone|bc_rounds_run_alone|bc_round_waits_for_people|bc_note_person_left|left_this_round|bc_hold_round_clock|bc_round_for_first_person|bc_round_for_accepted_person|ships_fought_alone', 'round join'),
    (r'bc_note_ship_number|bc_next_ship_number', 'join wrecks'),
    (r'bc_set_condition', NOTHING),              # only the lab's orders and a mod's script call it
    (r'send_team_chat', 'chat'),
    (r'hurtable|is_wreck|find_hit_ship|shot_ship|find_shot_ship', 'hits collision damage wrecks'),     # before .*wreck.*
    (r'.*wreck.*|.*removals?|note_ship_number|bc_note_ship_held|bc_forget_ship_numbers|forget_owed|.*late_repairs?|lose_ship', 'wrecks'),
    (r'peer_torpedo|bc_torpedo_.*|nearest_ship', 'torpedo weapons'),
    (r'square_axes|(bc_)?hull_point(_of)?|lie_at|read_lie|hull_about|trace_line|point_of|reach_cells|crosses_at|first_crossing|apply_weapon_damage|seen_from_ship|beam_meets|strike', 'hits damage'),
    (r'bc_server_fire_pulse', 'torpedo weapons'),   # a station's disruptors, an attacker's
    (r'bc_server_blast', 'hits damage'),       # a station's end
    (r'launch_pulse', 'torpedo weapons'),
    (r'numbers_known|note_numbers|is_weapon|names_no_weapon', 'weapons updates'),
    (r'.*phaser.*|bc_let_go_beams|note_start_firing|note_stop_firing|note_trying|stop_fire_of_lost|show_who_fires|fire_flood_drops', 'weapons'),
    (r'scuttle|bc_lose_leaving_ship|bc_world_step', 'world wrecks'),
    (r'apply_collision.*|handle_collision_effect|bc_ship_collided', 'collision damage'),
    (r'system_of_type|announce_switch|note_system_switch', 'power'),
    (r'note_warp|place_of_create|tell_arrival|still_coming_in|ship_warping|beam_may_go_on|stop_beams_of_warp|bc_server_beam|bc_server_warp_ship|bc_server_warp_step', 'movement'),
    (r'anybody_hit|tell_no_place|lost_its_place', 'movement wrecks'),
    (r'handle_state_update_input|first_drop|creates_unreadably|names_anothers|a_ships_number|system_numbers|states_no_system|newer', 'updates ships'),
    # combat.c: beams, what flies, what a hit does, shields, cloak, the repair queue
    (r'.*shield.*|facing_holds|absorb_shields', 'shields'),
    (r'.*cloak.*', 'cloak'),
    (r'push_repair_event', 'repair messages'),
    (r'.*torpedo.*|tube_refuses', 'torpedo weapons'),
    (r'.*phaser.*|.*bank.*|plant_feeds|beam_damage|falloff|beam_from|.*beam_start|beam_reaches|aim_from|in_arc|height_from_arc|is_askew|askew_angle|world_to_ship|.*weapon.*|.*release.*', 'weapons'),
    (r'bc_combat_charge_(own_)?tick|bc_combat_charge_step|charge_banks', 'weapons power'),
    (r'bc_combat_find_hit_subsystems|in_reach|bc_combat_strike|bc_combat_rough_hit|bc_combat_count_hit|bc_combat_apply_shot|bc_combat_ship_to_world', 'hits'),
    (r'lose_health|bc_combat_check_lost|hurt_ship|hurt_shapeless|bc_combat_apply_.*|bc_combat_collision_.*', 'damage'),
    (r'generator_.*', 'shields power'),
    (r'bc_combat_beam_reaches', 'weapons'),
    (r'find_subsys_by_type|find_ser_entry_by_hp_index|condition', 'damage power'),
    (r'bc_holes_add', 'hits damage'),
    (r'bc_powered_efficiency', 'power'),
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

# Single checks that judge more than their group: they compare points or kills that fire or a
# ram brought, and who gets how many turns on which hit did what (the mates score has two values
# by whether a torpedo or a phaser ends the warp core).
FIGHT = ['weapons', 'torpedo', 'hits', 'damage', 'shields', 'power', 'shipdata']
CHECKS = {check: FIGHT for check in (
    'HOST-08', 'JOIN-21', 'MODE-02', 'MODE-03', 'MODE-05', 'MODE-06', 'MODE-07', 'MODE-08', 'MODE-11',
    'END-04', 'END-06', 'END-07', 'END-08', 'END-10', 'END-11', 'END-13')}
CHECKS.update({check: FIGHT + ['collision'] for check in ('END-02', 'END-05')})


def of_function(name, path):
    """The areas of a function or declaration in a file, or None if nothing names it."""
    of_file = next((a for p, a in FILES.items() if fnmatch.fnmatch(path, p)), None)
    # the mission's own file: its helpers are named like others'
    if of_file in ([NOTHING], ['bot']) or path == 'src/server/server_mode.c':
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
