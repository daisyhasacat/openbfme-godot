extends SceneTree
## The RT palette against the installed game: a build or ability preview ends when the highlight leaves its command, and the fortress's
## build list stays out of its submenus. Needs ROTWK_INSTALL / BFME2_INSTALL.
var failures := 0
var hud
var ui

func _initialize() -> void:
	call_deferred("_run")

func check(ok: bool, what: String) -> bool:
	if not ok:
		failures += 1
		printerr("CONTROLLER PALETTE FAIL: ", what)
	return ok

func _run() -> void:
	root.size = Vector2i(1280, 720)
	var fs = ClassDB.instantiate("RetailFileSystem")
	var world = ClassDB.instantiate("GameWorld")
	root.add_child(world)
	if not check(fs.mount_retail().ok and world.setup(fs).ok, "no game data"):
		quit(1)
		return
	var slots: Array = []
	for i in 8: slots.append({"state":1,"name":"Closed","accepted":true,"color":-1,"start_pos":-1,"player_template":-1,"team":-1})
	slots[0] = {"state":6,"name":"Palette test","accepted":true,"color":0,"start_pos":0,"player_template":4,"team":0} # 4: Men
	slots[1] = {"state":3,"name":"Opponent","accepted":true,"color":1,"start_pos":1,"player_template":4,"team":1}
	var map := "maps/map mp fall back 4p/map mp fall back 4p.map"
	var prepared: Dictionary = world.prepare_new_game({"mode":"skirmish","difficulty":1,"rank_points":0,"map_crc":0,"map_size":0,"map_mask":0,"map":map,"seed":4330,"starting_cash":100000,"fortress_construction":true,"slots":slots})
	if not check(prepared.ok and world.start_new_game({"logic_thread":false}).ok, str(prepared)):
		quit(1)
		return
	assert(world.execute_lua("bfme.console.reload()").ok)
	var camera := Camera3D.new()
	root.add_child(camera)
	hud = ClassDB.instantiate("InGameHudNode")
	root.add_child(hud)
	assert(hud.setup(fs, world, camera, "Player_1", {"camera_start":Vector3(1800,0,-1800),"alternate_mouse":true}).ok)
	var fortress := {}
	for id in world.get_object_ids():
		var object: Dictionary = world.get_object(id)
		if object.get("template", "") == "MenFortressCitadel" and object.get("owner", "") == "Player_1": fortress = object.merged({"id": id})
	if not check(not fortress.is_empty(), "no fortress"):
		quit(1)
		return
	var owner := int(world.execute_lua("return bfme.players.localPlayer.id").output)
	var porter: int = world.create_object("MenPorter", owner, fortress.x + 300, fortress.y, 0)
	hud.camera_look_at(Vector2(fortress.x, fortress.y))
	var bridge = load("res://scripts/controller_input.gd").new()
	root.add_child(bridge)
	bridge.set_process(false)
	bridge.keyboard_mode = true
	ui = load("res://scripts/controller_ui.gd").new()
	ui.bridge = bridge
	ui.execute = func(code: String) -> Dictionary: return world.execute_lua(code)
	ui.hud = func() -> Node: return hud
	root.add_child(ui)
	ui.set_process(false)

	await _select(world, fortress.id)
	ui._toggle(true)
	var first: Dictionary = _highlighted()
	check(first.get("command", "") != "DOZER_CONSTRUCT", "the fortress row starts with its own commands")
	await _highlight(func(entry): return entry.get("command", "") == "DOZER_CONSTRUCT")
	var picked: Dictionary = _highlighted()
	check(hud.get_placement().placing and hud.get_placement().template == picked.template, "highlighting a building previews it: %s" % hud.get_placement())
	# Letting go of RT keeps the picked building for placing; reopening on the same command keeps it too.
	ui._toggle(false)
	await _frames(2)
	check(hud.get_placement().placing, "the preview must survive closing the palette")
	ui._toggle(true)
	await _frames(2)
	check(hud.get_placement().placing, "the preview must survive reopening the palette on its command")
	await _highlight(func(entry): return entry.get("command", "") == "PUSH_VISIBLE_COMMAND_RANGE")
	check(not hud.get_placement().placing, "leaving a building must end its preview: %s" % hud.get_placement())
	check(not hud.get_placement_ghost_state().template == picked.template or hud.get_placement_ghost_state().icons.is_empty(), "the ghost is still drawn")
	ui.action("pressCommand")
	await _frames(4)
	ui._refresh()
	var kinds := _commands()
	check("POP_VISIBLE_COMMAND_RANGE" in kinds, "the submenu must open after a building was highlighted: %s" % [kinds])
	check(not "DOZER_CONSTRUCT" in kinds, "the build list must stay out of the submenu: %s" % [kinds])
	await _highlight(func(entry): return entry.get("command", "") == "POP_VISIBLE_COMMAND_RANGE")
	ui.action("pressCommand")
	await _frames(4)
	ui._refresh()
	check("DOZER_CONSTRUCT" in _commands(), "the build list must come back: %s" % [_commands()])
	# The four shortcuts are not commands: going up to them ends the preview as well.
	await _highlight(func(entry): return entry.get("command", "") == "DOZER_CONSTRUCT")
	check(hud.get_placement().placing, "previews again")
	ui.action("shortcutUp")
	await _frames(2)
	check(not hud.get_placement().placing, "moving to the shortcuts must end the preview")
	ui._toggle(false)

	await _select(world, porter)
	ui._toggle(true)
	var is_area := func(entry): return entry.get("preview_on_focus", false) and entry.get("command", "") != "DOZER_CONSTRUCT" and int(entry.state) == 1
	if check(await _highlight(is_area), "the porter has a targeted ability: %s" % [ui._entries.map(func(entry): return entry.name)]):
		check(hud.get_state().gui_command, "highlighting the ability arms it")
		await _highlight(func(entry): return entry.get("command", "") == "DOZER_CONSTRUCT")
		check(not hud.get_state().gui_command, "the ability must end when a building is highlighted")
		check(not hud.get_spellbook_state().radius_cursor.active, "its area preview must go: %s" % hud.get_spellbook_state().radius_cursor)
		check(hud.get_placement().placing, "and the building is previewed")
		# Selecting something else ends the ability too.
		await _highlight(is_area)
		check(hud.get_state().gui_command, "armed again")
		ui._toggle(false)
		await _select(world, fortress.id)
		ui._sync_selection(hud)
		await _frames(2)
		check(not hud.get_state().gui_command and not hud.get_spellbook_state().radius_cursor.active, "the porter's ability must not follow to the fortress")
	# The same through the native buttons alone, as the mouse does it: a building replaces the waiting ability.
	await _select(world, porter)
	var ability := {}
	var building := {}
	for entry in hud.get_command_buttons():
		if is_area.call(entry): ability = entry
		elif entry.command == "DOZER_CONSTRUCT" and int(entry.state) == 1: building = entry
	if check(not ability.is_empty() and not building.is_empty(), "the porter's buttons"):
		hud.activate_command(ability.slot, ability.in_palantir, false)
		check(hud.get_state().gui_command, "the ability waits")
		hud.activate_command(building.slot, building.in_palantir, false)
		check(hud.get_placement().placing and not hud.get_state().gui_command, "the building replaces it")
	# A builds where the preview stood, with the system's pointer somewhere else (headless, a warp moves nothing).
	hud.controller_cancel_pending()
	await _select(world, porter)
	hud.camera_look_at(Vector2(fortress.x + 500, fortress.y))
	bridge.gameplay = func() -> bool: return true
	bridge.device = 0
	bridge.input_generated.connect(func(event: InputEvent) -> void: root.push_input(event))
	ui._toggle(true)
	if check(await _highlight(func(entry): return entry.get("command", "") == "DOZER_CONSTRUCT" and int(entry.state) == 1), "a building to place"):
		ui._toggle(false)
		var preview: Dictionary = {}
		for way in 24: # the first free spot around the fortress
			hud.camera_look_at(Vector2(fortress.x, fortress.y) + Vector2.from_angle(TAU * way / 8.0) * (600 + 150 * int(way / 8.0)))
			bridge._pin_cursor()
			await _frames(4)
			preview = hud.get_placement()
			if int(preview.legal) == 0: break
		check(int(preview.legal) == 0, "no free spot: %s" % preview)
		var press := InputEventJoypadButton.new()
		press.device = 0
		press.button_index = JOY_BUTTON_A
		press.pressed = true
		bridge._input(press)
		await _frames(2)
		check(hud.get_placement().placing, "still placing while A is held")
		press.pressed = false
		bridge._input(press)
		await _frames(4)
		world.advance(0.4)
		var site := {}
		for id in world.get_object_ids():
			var object: Dictionary = world.get_object(id)
			if object.get("owner", "") == "Player_1" and object.get("template", "") == preview.template: site = object
		if check(not site.is_empty(), "the building was not placed: %s" % str(hud.get_message_log()).right(300)):
			var off := Vector2(site.x, site.y).distance_to(Vector2(preview.x, preview.y))
			check(off < 1.0, "%s built %.0f away from its preview" % [preview.template, off])
	await _select(world, fortress.id)
	# The powers have their own pictures: a page of plain dark circles was unreadable.
	ui._state[0] = "commands"
	ui._toggle(true)
	ui.action("shortcutUp")
	ui.action("pressCommand")
	check(ui._state[0] == "powers", "the powers page opens")
	check(ui._commands.get_child(0).artwork != null, "Buy powers has a picture")
	ui.action("pressCommand")
	# They are bought in the store's own pyramid, whose buttons fade in one after another.
	for i in 400:
		await _frames(1)
		ui._refresh()
		if ui._pyramid.size() > 2 and ui._pyramid.back().key == "Accept": break
	check(ui._owns_store and ui._pyramid.size() > 7 and ui._pyramid.back().key == "Accept" and not ui._bottom.visible, "the pyramid: %s" % [ui._pyramid])
	check(ui._pyramid_key == "0", "it starts on the first power for sale, not %s" % ui._pyramid_key)
	var reached := {}
	for way in ["nextCommand", "nextCommand", "previousCommand", "previousCommand", "shortcutDown", "previousCommand", "nextCommand", "nextCommand", "nextCommand", "shortcutDown", "previousCommand", "previousCommand", "shortcutDown", "nextCommand", "shortcutDown", "previousCommand", "nextCommand"]:
		ui.action(way)
		reached[ui._pyramid_key] = true
	check(reached.size() == ui._pyramid.size(), "the D-pad reaches every button: %s" % [reached.keys()])
	check(ui._pyramid_key == "Accept", "ending on Accept, not %s" % ui._pyramid_key)
	for i in 8: ui.action("shortcutUp")
	check(ui._pyramid.any(func(button) -> bool: return button.key == ui._pyramid_key and int(button.entry.get("state", 0)) == 1), "back up on a power for sale")
	var points := int(hud.get_spellbook_state().store.points)
	bridge._pin_cursor()
	await _frames(10)
	ui.action("pressCommand")
	await _frames(4)
	check(int(hud.get_spellbook_state().store.points) == points - 5, "A buys the highlighted power")
	for i in 5: ui.action("shortcutDown")
	if ui._pyramid_key == "Accept": ui.action("previousCommand")
	check(ui._pyramid_key == "Reset", "on Reset, not %s" % ui._pyramid_key)
	await ui.action("pressCommand")
	for i in 400: # the movie answers when its button's press animation ends
		await _frames(1)
		if int(hud.get_spellbook_state().store.points) == points: break
	check(int(hud.get_spellbook_state().store.points) == points, "Reset gives the points back")
	for i in 5: ui.action("shortcutUp")
	ui.action("pressCommand")
	for i in 5: ui.action("shortcutDown")
	if ui._pyramid_key == "Reset": ui.action("nextCommand")
	ui.action("pressCommand")
	await _frames(4)
	check(not ui._owns_store and ui._bottom.visible and "MSG_PURCHASE_SCIENCE" in str(hud.get_message_log()), "Accept buys and returns to the powers")
	ui._toggle(false)
	print("CONTROLLER PALETTE ", "PASS" if failures == 0 else "FAIL")
	quit(0 if failures == 0 else 1)

func _frames(count: int) -> void:
	for i in count: await process_frame

func _select(world, id: int) -> void:
	hud.select_controller_group(PackedInt64Array([id]))
	await _frames(2)
	world.advance(0.2)
	await _frames(4)

func _highlighted() -> Dictionary:
	return ui._entries[int(ui._state[2]) - 1]

func _commands() -> Array:
	return ui._entries.map(func(entry): return entry.get("command", ""))

## Steps right, as a player does, until the highlighted command matches.
func _highlight(wanted: Callable) -> bool:
	for i in ui._entries.size() + 1:
		if ui._state[1] == "commands" and wanted.call(_highlighted()):
			await _frames(3)
			return true
		ui.action("nextCommand")
		await _frames(1)
	return false
