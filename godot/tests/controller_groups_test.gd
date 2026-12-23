## Live test of the controller's LT orders layer and control groups: pad events through the real binding table and controller UI into the native HUD.
## The groups are the game's own, so one saved on the pad answers the keyboard's 1 .. 0 and one made with Ctrl + a digit answers the pad.
##
##   godot --headless --path godot --script res://tests/controller_groups_test.gd
##
## Needs ROTWK_INSTALL and BFME2_INSTALL. Exit codes: 0 pass, 1 fail.
extends SceneTree

const DIK_LCONTROL := 0x1D
const DIK_1 := 0x02
const DIK_3 := 0x04
const DIK_5 := 0x06

var _failures := 0
var _world: Node
var _hud: Node
var _bridge: Node
var _gameplay := true


func _initialize() -> void:
	_run.call_deferred()


func _check(ok: bool, what: String) -> void:
	print("  ", "ok   " if ok else "FAIL ", what)
	if not ok:
		_failures += 1


func _button(index: JoyButton, down: bool) -> void:
	var event := InputEventJoypadButton.new()
	event.device = 0
	event.button_index = index
	event.pressed = down
	_bridge._input(event)


func _tap(index: JoyButton) -> void:
	_button(index, true)
	_button(index, false)


func _left_trigger(down: bool) -> void:
	var event := InputEventJoypadMotion.new()
	event.device = 0
	event.axis = JOY_AXIS_TRIGGER_LEFT
	event.axis_value = 1.0 if down else 0.0
	_bridge._input(event)


func _digit(code: int, ctrl := false) -> void:
	if ctrl:
		_hud.inject_key(DIK_LCONTROL, true)
	_hud.inject_key(code, true)
	_hud.inject_key(code, false)
	if ctrl:
		_hud.inject_key(DIK_LCONTROL, false)


## the queued messages reach the logic, and the retail double press window (5 logic frames) has gone by
func _settle() -> void:
	for i in 3:
		await process_frame
		_world.advance(0.5)
	await process_frame


func _select(ids: Array) -> void:
	_hud.select_controller_group(PackedInt64Array(ids))
	await _settle()


func _is_selected(ids: Array) -> bool:
	var now := Array(_hud.get_selection())
	now.sort()
	var want := ids.duplicate()
	want.sort()
	return now == want


func _log_count(what: String) -> int:
	return str(_hud.get_message_log()).count(what)


func _run() -> void:
	root.size = Vector2i(1280, 720)
	var fs = ClassDB.instantiate("RetailFileSystem")
	_check(fs.mount_retail().ok, "the games mount")
	_world = ClassDB.instantiate("GameWorld")
	root.add_child(_world)
	_check(_world.setup(fs).ok, "the object world is set up")
	_check(_world.load_map("map mp fall back 4p", {"slots": [
		{"player": "Player_1", "faction": "FactionMen", "human": true},
		{"player": "Player_2", "faction": "FactionMordor", "human": false}]}).ok, "the map loads")
	var owner := int(_world.execute_lua("for _,p in pairs(bfme.players) do if p.name=='Player_1' then return p.id end end").output)
	var foe := int(_world.execute_lua("for _,p in pairs(bfme.players) do if p.name=='Player_2' then return p.id end end").output)
	var first: int = _world.create_object("GondorFighterHorde", owner, 1800, 1800, 0)
	var second: int = _world.create_object("GondorArcherHorde", owner, 2600, 2400, 0)
	var third: int = _world.create_object("MenPorter", owner, 2200, 1800, 0)
	var barracks: int = _world.create_object("GondorBarracks", owner, 3000, 1800, 0)
	var archery: int = _world.create_object("GondorArcherRange", owner, 3000, 2400, 0)
	var farm: int = _world.create_object("GondorFarm", owner, 3400, 2400, 0)
	var enemy_building: int = _world.create_object("GondorBarracks", foe, 3400, 1800, 0)
	_check(mini(mini(mini(first, second), mini(third, barracks)), mini(mini(archery, farm), enemy_building)) > 0, "the objects are created")
	_world.advance(0.2)
	var camera := Camera3D.new()
	root.add_child(camera)
	_hud = ClassDB.instantiate("InGameHudNode")
	root.add_child(_hud)
	_check(_hud.setup(fs, _world, camera, "Player_1", {"camera_start": Vector3(1800, 0, -1800), "alternate_mouse": true}).ok, "the HUD is set up")
	_check(_world.execute_lua("bfme.console.reload()").ok, "the binding tables load")
	_bridge = preload("res://scripts/controller_input.gd").new()
	_bridge.gameplay = func() -> bool: return _gameplay
	_bridge.resolve_action = func(button: String, context: String) -> String:
		var result: Dictionary = _world.execute_lua("return controller.action(%s, %s)" % [JSON.stringify(button), JSON.stringify(context)])
		_check(result.ok, "binding %s in %s" % [button, context])
		return str(result.output).strip_edges()
	root.add_child(_bridge)
	_bridge.set_process(false)
	var ui := preload("res://scripts/controller_ui.gd").new()
	ui.bridge = _bridge
	ui.execute = func(code: String) -> Dictionary: return _world.execute_lua(code)
	ui.hud = func() -> Node: return _hud
	ui.object_info = func(id: int) -> Dictionary: return _world.get_object(id)
	root.add_child(ui)
	await _settle()

	# made on the pad, recalled on the keyboard
	_check(_hud.get_controller_teams().is_empty(), "a new match has no groups")
	await _select([first])
	_left_trigger(true)
	_check(_bridge.context() == "orders", "LT is the orders layer")
	_button(JOY_BUTTON_DPAD_UP, true)
	_bridge._process(0.2)
	_check(_hud.get_controller_teams().is_empty(), "0.2 s is not a hold yet")
	_bridge._process(0.25)
	_button(JOY_BUTTON_DPAD_UP, false)
	_left_trigger(false)
	await _settle()
	var teams: Array = _hud.get_controller_teams()
	_check(teams.size() == 1 and teams[0].group == 1 and Array(teams[0].ids) == [first] and teams[0].selected, "LT + D-pad Up held saves group 1: %s" % [teams])
	await _select([second])
	_digit(DIK_1)
	await _settle()
	_check(_is_selected([first]), "the keyboard's 1 recalls the pad's group: %s" % [_hud.get_selection()])

	# made on the keyboard, recalled on the pad
	await _select([second])
	_digit(DIK_3, true)
	await _settle()
	await _select([first])
	_left_trigger(true)
	_tap(JOY_BUTTON_DPAD_DOWN)
	_left_trigger(false)
	await _settle()
	_check(_is_selected([second]), "LT + D-pad Down recalls the keyboard's group 3: %s" % [_hud.get_selection()])
	_check(Array(_hud.get_logic_selection()) == [second], "the logic has the same selection: %s" % [_hud.get_logic_selection()])

	# a second tap within the retail window centres the camera
	await _select([first])
	_hud.camera_look_at(Vector2(1800, 1800))
	var away: Vector2 = _hud.get_camera().position
	_left_trigger(true)
	_tap(JOY_BUTTON_DPAD_DOWN)
	_check(_hud.get_camera().position == away, "one tap leaves the camera")
	_tap(JOY_BUTTON_DPAD_DOWN)
	_left_trigger(false)
	await process_frame
	_check(_hud.get_camera().position.distance_to(away) > 400, "a double tap goes to the group: %s from %s" % [_hud.get_camera().position, away])
	await _settle()

	# a slip of the thumb: an empty group keeps the selection, an empty selection keeps the group
	_left_trigger(true)
	_tap(JOY_BUTTON_DPAD_LEFT)
	_check(_is_selected([second]), "an empty group leaves the selection alone")
	_hud.deselect_all()
	await _settle()
	_button(JOY_BUTTON_DPAD_UP, true)
	_bridge._process(0.5)
	_button(JOY_BUTTON_DPAD_UP, false)
	_left_trigger(false)
	await _settle()
	_check(Array(_hud.get_controller_teams()[0].ids) == [first], "saving nothing keeps group 1")

	# LB / RB: every group that has someone in it, in the number row's order
	await _select([third])
	_digit(DIK_5, true)
	await _settle()
	var visited := []
	for button in [JOY_BUTTON_RIGHT_SHOULDER, JOY_BUTTON_RIGHT_SHOULDER, JOY_BUTTON_RIGHT_SHOULDER, JOY_BUTTON_LEFT_SHOULDER]:
		_tap(button)
		await _settle()
		visited.append(Array(_hud.get_selection()))
	_check(visited == [[first], [second], [third], [second]], "from 5: RB goes to 1, 3, 5 and LB back to 3: %s" % [visited])

	# D-pad Right: the player's own recruiting buildings only
	var made := []
	for i in 3:
		_tap(JOY_BUTTON_DPAD_RIGHT)
		await _settle()
		made.append_array(Array(_hud.get_selection()))
	_check(made.size() == 3 and made[0] == made[2] and barracks in made and archery in made, "D-pad Right steps through the barracks and the archery range: %s" % [made])

	# the orders
	await _select([first])
	_hud.camera_look_at(Vector2(2000, 2100))
	await process_frame
	_hud.inject_mouse_move(Vector2(640, 360))
	var moves := _log_count("MSG_DO_ATTACKMOVETO")
	_left_trigger(true)
	_tap(JOY_BUTTON_A)
	await process_frame
	_check(_log_count("MSG_DO_ATTACKMOVETO") == moves + 1, "LT + A attack-moves in one press")
	_world.advance(1.0)
	var stops := _log_count("MSG_DO_STOP")
	_tap(JOY_BUTTON_B)
	await process_frame
	_check(_log_count("MSG_DO_STOP") == stops + 1 and _is_selected([first]), "LT + B stops and keeps the selection")
	await _settle()
	var stances := []
	for i in 4:
		stances.append(_hud.controller_next_stance())
		if i != 1: # two of the presses fall into one logic frame
			await _settle()
	var start: int = ["aggressive", "battle", "hold_ground"].find(stances[0])
	_check(start >= 0 and stances == [0, 1, 2, 3].map(func(i: int) -> String: return ["aggressive", "battle", "hold_ground"][(start + i) % 3]), "the stances go round, also within one frame: %s" % [stances])
	var changes := _log_count("MSG_CHANGE_STANCE")
	_tap(JOY_BUTTON_X)
	await process_frame
	_check(_log_count("MSG_CHANGE_STANCE") == changes + 1 and ui._notice.visible, "LT + X orders the next stance and says which")
	await _select([barracks])
	_check(_hud.controller_next_stance() == "", "a building has no stance")
	_left_trigger(false)
	_hud.set_input_enabled(false)
	_check(not _hud.controller_team("recall", 1) and not _hud.controller_stop(), "no orders while the game takes no input")
	_hud.set_input_enabled(true)

	ui.queue_free()
	_bridge.queue_free()
	_hud.queue_free()
	camera.queue_free()
	await process_frame
	_world.queue_free()
	await process_frame
	print("CONTROLLER GROUPS %s" % ["PASS" if _failures == 0 else "FAIL"])
	quit(0 if _failures == 0 else 1)
