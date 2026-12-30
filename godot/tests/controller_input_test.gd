extends SceneTree
func _initialize() -> void:
	call_deferred("_run")
func _run() -> void:
	var controller = preload("res://scripts/controller_input.gd").new()
	var playing := {"value": false}
	controller.gameplay = func() -> bool: return playing.value
	var generated: Array = []
	controller.input_generated.connect(func(event: InputEvent) -> void: generated.append(event))
	root.add_child(controller)
	controller.set_process(false)
	var button := InputEventJoypadButton.new()
	button.device = 0
	button.button_index = JOY_BUTTON_DPAD_RIGHT
	button.pressed = true
	controller._input(button)
	assert(generated.size() == 2)
	assert(generated[0].keycode == KEY_RIGHT and generated[0].pressed and not generated[1].pressed)
	generated.clear()
	button.button_index = JOY_BUTTON_LEFT_SHOULDER
	controller._input(button)
	assert(generated[0].keycode == KEY_TAB and generated[0].shift_pressed)
	generated.clear()
	playing.value = true
	for binding in [[JOY_BUTTON_Y, KEY_SPACE], [JOY_BUTTON_LEFT_STICK, KEY_H], [JOY_BUTTON_RIGHT_STICK, KEY_KP_5]]:
		generated.clear()
		button.button_index = binding[0]
		controller._input(button)
		assert(generated.size() == 2 and generated[0].keycode == binding[1] and generated[0].pressed and not generated[1].pressed)
		generated.clear()
		button.pressed = false
		controller._input(button)
		assert(generated.is_empty())
		button.pressed = true
	button.button_index = JOY_BUTTON_A
	controller._input(button)
	assert(generated.back() is InputEventMouseButton and generated.back().button_index == MOUSE_BUTTON_LEFT and generated.back().pressed)
	assert(generated[0] is InputEventMouseMotion and generated[0].position == root.get_visible_rect().get_center())
	# The click lands where the preview is drawn, wherever the system left its own pointer (headless, a warp moves nothing).
	assert(root.get_mouse_position() != root.get_visible_rect().get_center(), "the system pointer must be elsewhere for this check")
	assert(generated.back().position == root.get_visible_rect().get_center(), "A must click at the preview, not at %s" % generated.back().position)

	button.pressed = false
	controller._input(button)
	assert(generated.back() is InputEventMouseButton and not generated.back().pressed and generated.back().position == root.get_visible_rect().get_center())
	_check_sticky_palette(controller, playing)
	generated.clear()
	controller._release_all()
	var type_selects := {"count": 0}
	controller.select_type = func() -> bool:
		type_selects.count += 1
		return true
	generated.clear()
	button.pressed = true
	controller._input(button)
	button.pressed = false
	controller._input(button)
	assert(type_selects.count == 0)
	generated.clear()
	button.pressed = true
	controller._input(button)
	button.pressed = false
	controller._input(button)
	assert(type_selects.count == 1)
	assert(not generated.any(func(e): return e is InputEventMouseButton))
	controller.select_type = Callable()
	controller._release_all()
	button.pressed = true

	# The shell's MenuPad owns analog menu input; the gameplay bridge must not
	# also move its old right-stick mouse or send left-stick arrow taps.
	playing.value = false
	controller.menu_navigation_active = func() -> bool: return true
	controller._release_all()
	controller._was_gameplay = false
	controller._menu_direction = Vector2i.RIGHT
	generated.clear()
	controller._process(0.01)
	assert(controller._menu_direction == Vector2i.ZERO and generated.is_empty())
	controller.menu_navigation_active = Callable()
	playing.value = true
	controller._input(button)
	var trigger := InputEventJoypadMotion.new()
	trigger.device = 0
	trigger.axis = JOY_AXIS_TRIGGER_RIGHT
	trigger.axis_value = 1.0
	controller._input(trigger)
	assert(controller.palette_open)
	assert(not generated.back().pressed) # opening RT releases the held drag
	controller.resolve_action = func(_button: String, _context: String) -> String: return "pressCommand"
	var commands: Array = []
	controller.command_action.connect(func(action: String) -> void: commands.append(action))
	controller._input(button)
	assert(commands == ["pressCommand"])
	controller._connection(0, false)
	var mouse_events = generated.filter(func(event): return event is InputEventMouseButton)
	assert(mouse_events.size() == 2 and not mouse_events[1].pressed)
	assert(controller.device == -1 and controller._held_mouse.is_empty() and not controller.palette_open)
	controller._input(trigger)
	controller._input(button)
	assert(controller.device == -1 and not controller.palette_open, "queued pad events cannot reactivate a disconnected controller")
	controller._connection(0, true)
	var key := InputEventKey.new()
	key.keycode = KEY_BACKSLASH
	key.pressed = true
	controller._input(key)
	assert(controller.keyboard_mode and not controller.palette_open and controller.device == -1)
	key.keycode = KEY_TAB
	controller._input(key)
	assert(controller.palette_open)
	key.keycode = KEY_RIGHT
	controller._input(key)
	assert(commands.back() == "nextCommand")
	playing.value = false
	controller._process(0.01)
	assert(not controller.palette_open and not Engine.get_meta("controller_keyboard_active"))
	playing.value = true
	controller._process(0.01)
	assert(not controller.palette_open)
	key.keycode = KEY_TAB
	controller._input(key)
	assert(controller.palette_open)
	key.pressed = false
	controller._input(key)
	assert(not controller.palette_open)
	key.pressed = true
	key.keycode = KEY_BACKSLASH
	controller._input(key)
	assert(not controller.keyboard_mode and not controller.palette_open)
	controller.resolve_action = func(button_name: String, _context: String) -> String: return "rotateLeft" if button_name == "Comma" else "rotateRight"
	var rotations: Array = []
	controller.camera_rotation.connect(func(value: float) -> void: rotations.append(value))
	key.keycode = KEY_COMMA
	controller._input(key)
	controller._process(0.1)
	assert(rotations.back() < 0)
	key.pressed = false
	controller._input(key)
	var total := rotations.size()
	controller._process(0.1)
	assert(rotations.size() == total)
	controller.resolve_action = func(_button: String, _context: String) -> String: return "contextPrimary"
	controller.primary_button = func() -> int: return MOUSE_BUTTON_RIGHT
	button.pressed = true
	controller._input(button)
	assert(generated.back().button_index == MOUSE_BUTTON_RIGHT and generated.back().pressed)
	controller.primary_button = func() -> int: return MOUSE_BUTTON_LEFT
	button.pressed = false
	controller._input(button)
	assert(generated.back().button_index == MOUSE_BUTTON_RIGHT and not generated.back().pressed)
	var zooms: Array = []
	controller.camera_zoom.connect(func(amount: float) -> void: zooms.append(amount))
	controller._camera_stick(Vector2(0.5, -0.5), 0.1)
	assert(rotations.back() > 0 and zooms.back() < 0)
	var pans: Array[Vector2] = []
	controller.camera_pan.connect(func(amount: Vector2) -> void: pans.append(amount))
	assert(controller._analog_stick(Vector2(0.1, 0.1)) == Vector2.ZERO)
	var partial: Vector2 = controller._analog_stick(Vector2(0.625, 0))
	assert(partial.is_equal_approx(Vector2(0.5, 0)))
	var diagonal: Vector2 = controller._analog_stick(Vector2(0.6, 0.8))
	assert(diagonal.is_equal_approx(Vector2(0.6, 0.8)))
	controller._pan_stick(partial, 0.1)
	controller._pan_stick(Vector2.RIGHT, 0.1)
	assert(pans[0].is_equal_approx(pans[1] * 0.5))
	controller._pan_stick(diagonal, 0.05)
	assert(pans.back().is_equal_approx(diagonal * controller.camera_pan_speed * 0.05))
	total = pans.size()
	controller.palette_open = true
	controller._pan_stick(Vector2.ONE, 0.1)
	controller.palette_open = false
	controller._suspended = true
	controller._pan_stick(Vector2.ONE, 0.1)
	controller._suspended = false
	playing.value = false
	controller._pan_stick(Vector2.ONE, 0.1)
	assert(pans.size() == total and controller._held_keys.is_empty())
	playing.value = true
	var placing := {"value":true}
	controller.placement_active = func() -> bool: return placing.value
	controller.resolve_action = func(_name: String, _context: String) -> String: return "pressCommand"
	controller.palette_open = true
	var aims: Array[Vector2] = []
	controller.placement_aim.connect(func(direction: Vector2) -> void: aims.append(direction))
	button.pressed = true
	controller._input(button)
	assert(controller._construction_held and generated.back().pressed)
	controller._pan_stick(Vector2(0.6,0.8), 0.1)
	assert(aims.back().is_equal_approx(Vector2(0.6,0.8)) and pans.size() == total)
	var rotation_count := rotations.size()
	controller._camera_stick(Vector2.ONE, 0.1)
	assert(rotations.size() == rotation_count)
	trigger.axis_value = 1.0
	controller._input(trigger)
	trigger.axis_value = 0.0
	controller._input(trigger)
	assert(controller._construction_held and controller._held_mouse.has(MOUSE_BUTTON_LEFT))
	button.pressed = false
	controller._input(button)
	assert(not controller._construction_held and not generated.back().pressed)
	controller.palette_open = false
	placing.value = false
	controller._pan_stick(Vector2.RIGHT, 0.5)
	controller._pan_stick(Vector2.RIGHT, 0.5)
	assert(pans.size() == total) # elapsed delay alone cannot resume a held stick
	controller._pan_stick(Vector2.ZERO, 0.01)
	controller._pan_stick(Vector2.RIGHT, 0.01)
	assert(pans.size() == total + 1)
	controller.resolve_action = func(_name: String, _context: String) -> String: return "contextPrimary"
	controller.primary_button = func() -> int: return 0
	generated.clear()
	button.pressed = true
	controller._input(button)
	button.pressed = false
	controller._input(button)
	assert(generated.filter(func(event): return event is InputEventMouseButton).is_empty())
	var lt := InputEventJoypadMotion.new()
	lt.device = 0
	lt.axis = JOY_AXIS_TRIGGER_LEFT
	lt.axis_value = 1
	controller._input(lt)
	assert(controller._left_trigger)
	lt.axis_value = 0
	controller._input(lt)
	assert(not controller._left_trigger)
	var attacks := {"count":0}
	controller.primary_button = func() -> int: return MOUSE_BUTTON_RIGHT
	controller.attack_move = func() -> bool:
		attacks.count += 1
		return true
	controller._last_primary_at = -1000
	for i in 2:
		button.pressed = true
		controller._input(button)
		button.pressed = false
		controller._input(button)
	assert(attacks.count == 1)
	assert(controller._held_mouse.is_empty())
	var area_calls: Array = []
	controller.area_selection = func(radius: float, commit: bool) -> bool:
		area_calls.append([radius, commit])
		return true
	generated.clear()
	button.pressed = true
	controller._input(button)
	assert(controller._area_pending)
	controller._process(0.75)
	assert(controller._area_radius > 40)
	button.pressed = false
	controller._input(button)
	assert(area_calls.back()[1] and not controller._area_pending)
	assert(generated.filter(func(event): return event is InputEventMouseButton).is_empty())
	# A short tap still follows the ordinary native primary-button path.
	controller.primary_button = func() -> int: return MOUSE_BUTTON_LEFT
	button.pressed = true
	controller._input(button)
	button.pressed = false
	controller._input(button)
	assert(generated.filter(func(event): return event is InputEventMouseButton).size() == 2)
	# The buttons' binding table follows the game's state; an open palette wins over a placement.
	controller._release_all()
	controller.area_selection = Callable()
	var now_placing := {"value":false}
	controller.placement_active = func() -> bool: return now_placing.value
	assert(controller.context() == "game")
	now_placing.value = true
	assert(controller.context() == "placement")
	controller.palette_open = true
	assert(controller.context() == "ring")
	playing.value = false
	assert(controller.context() == "menu")
	playing.value = true
	controller.palette_open = false
	now_placing.value = false
	# A release belongs to its press: what the button means by then does not matter.
	var asked: Array = []
	var table := {"action":"pointerRight"}
	controller.resolve_action = func(_button: String, context_name: String) -> String:
		asked.append(context_name)
		return table.action
	generated.clear()
	button.pressed = true
	controller._input(button)
	table.action = "pressCommand"
	button.pressed = false
	controller._input(button)
	var clicks_only: Array = generated.filter(func(event): return event is InputEventMouseButton)
	assert(clicks_only.size() == 2 and clicks_only[1].button_index == MOUSE_BUTTON_RIGHT and not clicks_only[1].pressed)
	assert(asked == ["game"], "a release resolves nothing: " + str(asked))
	assert(controller._held_mouse.is_empty() and controller._presses.is_empty())
	# A command pressed in the palette, with RT let go before A: nothing reaches the battle.
	trigger.axis_value = 1.0
	controller._input(trigger)
	asked.clear()
	generated.clear()
	button.pressed = true
	controller._input(button)
	assert(asked == ["ring"] and commands.back() == "pressCommand")
	trigger.axis_value = 0.0
	controller._input(trigger)
	table.action = "contextPrimary"
	button.pressed = false
	controller._input(button)
	assert(generated.filter(func(event): return event is InputEventMouseButton).is_empty(), "the palette's A must not click the map")
	# A cancelled press takes its release with it.
	table.action = "pointerLeft"
	button.pressed = true
	controller._input(button)
	controller._release_all()
	generated.clear()
	button.pressed = false
	controller._input(button)
	assert(generated.is_empty())
	assert(_orders_layer(controller, playing), "the orders layer ran to its end") # a failed assert only leaves the function it is in
	# iOS placement stays active without holding A; a press confirms immediately.
	controller._release_all()
	controller.placement_requires_hold = false
	controller.placement_active = func() -> bool: return true
	controller.resolve_action = func(_button: String, _context: String) -> String: return "contextPrimary"
	var aim_calls: Array = []
	controller.placement_aim.connect(func(direction: Vector2) -> void: aim_calls.append(direction))
	controller._pan_stick(Vector2.RIGHT, 0.016)
	assert(aim_calls == [Vector2.RIGHT])
	generated.clear()
	button.pressed = true
	controller._input(button)
	assert(not controller._construction_held)
	var clicks = generated.filter(func(event): return event is InputEventMouseButton)
	assert(clicks.size() == 2 and clicks[0].pressed and not clicks[1].pressed)
	button.pressed = false
	controller._input(button)
	assert(generated.filter(func(event): return event is InputEventMouseButton).size() == 2)
	controller.queue_free()
	await process_frame
	print("CONTROLLER INPUT PASS")
	quit()

func _pad(controller: Node, index: JoyButton, down: bool) -> void:
	var event := InputEventJoypadButton.new()
	event.device = 0
	event.button_index = index
	event.pressed = down
	controller._input(event)

func _lt(controller: Node, down: bool) -> void:
	var event := InputEventJoypadMotion.new()
	event.device = 0
	event.axis = JOY_AXIS_TRIGGER_LEFT
	event.axis_value = 1.0 if down else 0.0
	controller._input(event)

# LT held: orders, groups and the ping wheel.
func _orders_layer(controller: Node, playing: Dictionary) -> bool:
	controller._release_all()
	var tables := {
		"game":{"A":"contextPrimary", "B":"deselect", "Y":"VIEW_LAST_RADAR_EVENT"},
		"orders":{"A":"attackMove", "B":"stop", "Y":"pingWheel", "DpadUp":"team1", "DpadRight":"team2"},
		"placement":{"A":"contextPrimary", "B":"deselect"}, "ring":{"A":"pressCommand"}, "menu":{}}
	controller.resolve_action = func(name: String, context_name: String) -> String: return tables[context_name].get(name, "")
	var placing := {"value":false}
	controller.placement_active = func() -> bool: return placing.value
	var seen: Array = []
	var record := func(action: String) -> void: seen.append(action)
	controller.command_action.connect(record)
	var attacks := {"count":0}
	controller.attack_move = func() -> bool:
		attacks.count += 1
		return true
	var formations: Array = []
	controller.formation = func(operation: String, _direction: Vector2) -> bool:
		formations.append(operation)
		return true
	var circles: Array = []
	controller.area_selection = func(radius: float, _commit: bool) -> bool:
		circles.append(radius)
		return true
	# LT + A and LT + B act on the press; together they are no formation, and A grows no circle.
	_lt(controller, true)
	assert(controller.context() == "orders")
	_pad(controller, JOY_BUTTON_A, true)
	assert(attacks.count == 1)
	_pad(controller, JOY_BUTTON_B, true)
	assert(seen == ["stop"] and formations.is_empty() and circles.is_empty())
	# LT let go first: the releases still belong to the orders.
	_lt(controller, false)
	_pad(controller, JOY_BUTTON_B, false)
	_pad(controller, JOY_BUTTON_A, false)
	assert(seen == ["stop"] and attacks.count == 1 and formations.is_empty(), str(seen))
	# An A still down from LT + A is no half of a formation once LT is up.
	_lt(controller, true)
	_pad(controller, JOY_BUTTON_A, true)
	_lt(controller, false)
	_pad(controller, JOY_BUTTON_B, true)
	assert(formations.is_empty(), str(formations))
	_pad(controller, JOY_BUTTON_B, false)
	_pad(controller, JOY_BUTTON_A, false)
	# B that went down before LT is still Deselect.
	seen.clear()
	_pad(controller, JOY_BUTTON_B, true)
	_lt(controller, true)
	_pad(controller, JOY_BUTTON_B, false)
	assert(seen == ["deselect"], str(seen))
	# A tap recalls on the release, a hold saves once, at 0.4 s.
	seen.clear()
	_pad(controller, JOY_BUTTON_DPAD_UP, true)
	controller._process(0.3)
	assert(seen.is_empty())
	_pad(controller, JOY_BUTTON_DPAD_UP, false)
	assert(seen == ["recallTeam1"], str(seen))
	seen.clear()
	_pad(controller, JOY_BUTTON_DPAD_RIGHT, true)
	controller._process(0.3)
	controller._process(0.2)
	controller._process(0.5)
	_pad(controller, JOY_BUTTON_DPAD_RIGHT, false)
	assert(seen == ["saveTeam2"], str(seen))
	# A menu coming up meanwhile neither saves nor recalls.
	seen.clear()
	_pad(controller, JOY_BUTTON_DPAD_UP, true)
	playing.value = false
	controller._process(0.5)
	_pad(controller, JOY_BUTTON_DPAD_UP, false)
	playing.value = true
	controller._process(0.01)
	assert(seen.is_empty(), str(seen))
	# RT wins over LT.
	_lt(controller, true)
	controller.palette_open = true
	assert(controller.context() == "ring")
	controller.palette_open = false
	assert(controller.context() == "orders")
	# LT as grid snap stays grid snap until it is let go: the B after the one that cancels the building is no Stop.
	placing.value = true
	assert(controller.context() == "placement")
	_pad(controller, JOY_BUTTON_B, true)
	_pad(controller, JOY_BUTTON_B, false)
	placing.value = false
	assert(controller._left_trigger and controller.context() == "game")
	seen.clear()
	_pad(controller, JOY_BUTTON_B, true)
	_pad(controller, JOY_BUTTON_B, false)
	assert(seen == ["deselect"], str(seen))
	_lt(controller, false)
	_lt(controller, true)
	assert(controller.context() == "orders")
	# The ping wheel: the left stick points it, both sticks leave the camera alone, Y's release places.
	var pings: Array = []
	controller.ping = func(operation: String, direction: Vector2) -> bool:
		pings.append([operation, direction])
		return true
	var moved: Array = []
	var on_pan := func(amount: Vector2) -> void: moved.append(amount)
	var on_turn := func(amount: float) -> void: moved.append(amount)
	controller.camera_pan.connect(on_pan)
	controller.camera_rotation.connect(on_turn)
	controller._pan_resume_remaining = 0
	controller._wait_stick_neutral = false
	_pad(controller, JOY_BUTTON_Y, true)
	controller._pan_stick(Vector2.UP, 0.1)
	controller._camera_stick(Vector2.ONE, 0.1)
	_lt(controller, false)
	_pad(controller, JOY_BUTTON_Y, false)
	assert(pings == [["open", Vector2.ZERO], ["aim", Vector2.UP], ["place", Vector2.ZERO]], str(pings))
	controller._pan_stick(Vector2.UP, 1.0)
	assert(moved.is_empty(), "the stick that aimed does not then pan: " + str(moved))
	# B cancels; neither its release nor Y's does anything more.
	_lt(controller, true)
	pings.clear()
	seen.clear()
	_pad(controller, JOY_BUTTON_Y, true)
	_pad(controller, JOY_BUTTON_B, true)
	_pad(controller, JOY_BUTTON_B, false)
	_pad(controller, JOY_BUTTON_Y, false)
	assert(pings == [["open", Vector2.ZERO], ["cancel", Vector2.ZERO]] and seen.is_empty(), str([pings, seen]))
	# A selection circle still growing ends when the wheel opens.
	_lt(controller, false)
	_pad(controller, JOY_BUTTON_A, true)
	assert(controller._area_pending)
	_lt(controller, true)
	_pad(controller, JOY_BUTTON_Y, true)
	assert(controller._ping_held and not controller._area_pending and circles.back() == -1.0)
	_pad(controller, JOY_BUTTON_A, false)
	# Losing the window cancels the wheel.
	pings.clear()
	controller._release_all()
	assert(pings == [["cancel", Vector2.ZERO]] and not controller._ping_held)
	# No wheel to open (a network game): Y does nothing, and nothing is left held.
	controller.ping = func(_operation: String, _direction: Vector2) -> bool: return false
	_lt(controller, true)
	_pad(controller, JOY_BUTTON_Y, true)
	assert(not controller._ping_held)
	_pad(controller, JOY_BUTTON_Y, false)
	controller.command_action.disconnect(record)
	controller.camera_pan.disconnect(on_pan)
	controller.camera_rotation.disconnect(on_turn)
	controller.ping = Callable()
	controller.formation = Callable()
	controller.area_selection = Callable()
	controller._release_all()
	return true

## A sticky page (the powers) survives letting go of RT; any other page closes with it.
func _check_sticky_palette(controller: Node, playing: Dictionary) -> void:
	var sticky := {"value": false}
	controller.palette_sticky = func() -> bool: return sticky.value
	var rt := func(value: float) -> void:
		var motion := InputEventJoypadMotion.new()
		motion.device = 0
		motion.axis = JOY_AXIS_TRIGGER_RIGHT
		motion.axis_value = value
		controller._input(motion)
	rt.call(1.0)
	assert(controller.palette_open)
	rt.call(0.0)
	assert(not controller.palette_open, "an ordinary page closes with RT")
	rt.call(1.0)
	sticky.value = true
	rt.call(0.0)
	assert(controller.palette_open and controller.context() == "ring", "the powers must stay up without RT")
	rt.call(1.0)
	assert(not controller.palette_open, "the next RT press closes them")
	rt.call(0.8)
	assert(not controller.palette_open, "and the same hold must not open them again")
	rt.call(0.0)
	rt.call(1.0)
	assert(controller.palette_open, "a new press opens the palette")
	controller.close_palette() # a power was picked under a held RT
	rt.call(0.9)
	assert(not controller.palette_open)
	rt.call(0.0)
	assert(not controller.palette_open)
	rt.call(1.0)
	rt.call(0.0)
	assert(controller.palette_open)
	controller.close_palette() # B, with RT already up
	rt.call(1.0)
	assert(controller.palette_open, "the first RT press after B must open the palette")
	rt.call(0.0)
	assert(controller.palette_open)
	playing.value = false
	controller._update_keyboard_mode()
	assert(not controller.palette_open, "a menu closes them")
	playing.value = true
	controller._update_keyboard_mode()
	assert(not controller.palette_open)
	controller.palette_sticky = Callable()
	controller._release_all()
