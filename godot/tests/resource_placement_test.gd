extends SceneTree

func _initialize() -> void:
	call_deferred("_run")

func _run() -> void:
	root.size = Vector2i(1280, 720)
	var fs = ClassDB.instantiate("RetailFileSystem")
	assert(fs.mount_retail().ok)
	var world = ClassDB.instantiate("GameWorld")
	root.add_child(world)
	assert(world.setup(fs).ok)
	var loaded = world.load_map("map mp fall back 4p", {"slots": [
		{"player":"Player_1", "faction":"FactionMen", "human":true},
		{"player":"Player_2", "faction":"FactionMordor", "human":false}]})
	assert(loaded.ok, str(loaded))
	var player = world.execute_lua("for id,p in pairs(bfme.players) do if p.name=='Player_1' then return p.id end end")
	assert(player.ok and not player.output.is_empty(), str(player))
	var position := Vector2(1800, 1800)
	var id = world.create_object("MenPorter", int(player.output), position.x, position.y, 0)
	assert(id > 0)
	world.advance(0.2)
	var constructed=world.execute_lua("local p=bfme.players[%d]; p.money=100000; local site=assert(p:findBuildSite('GondorFarm',{x=2300,y=2000},1000)); ringFarm=p:construct('GondorFarm',site,100)" % int(player.output))
	assert(constructed.ok,str(constructed))
	world.update_lua()
	for i in 100: world.advance(.2)
	world.update_lua()
	var farm=world.execute_lua("assert(bfme.mutations.getStatus(ringFarm)=='complete'); return bfme.mutations.getBuilding(ringFarm).id")
	assert(farm.ok,str(farm))
	# A builder's farm is an inert phantom until the builder arrives: its ticket is building, then complete, never cancelled.
	var second = world.create_object("MenPorter", int(player.output), 1800, 1700, 0)
	world.advance(0.2)
	world.update_lua()
	var ordered=world.execute_lua("local b=bfme.unitInstances[%d]; local site=assert(bfme.players[%d]:findBuildSite('GondorFarm',{x=1500,y=1500},600,b)); walkFarm=b:construct('GondorFarm',site,100)" % [second, int(player.output)])
	assert(ordered.ok,str(ordered))
	world.update_lua()
	assert(world.execute_lua("return bfme.mutations.getStatus(walkFarm)").output.strip_edges() == "building")
	for i in 40:
		for step in 10: world.advance(.2)
		world.update_lua()
		if world.execute_lua("return bfme.mutations.getStatus(walkFarm)").output.strip_edges() != "building": break
	assert(world.execute_lua("return bfme.mutations.getStatus(walkFarm)").output.strip_edges() == "complete")
	var camera := Camera3D.new()
	root.add_child(camera)
	var hud = ClassDB.instantiate("InGameHudNode")
	root.add_child(hud)
	var setup = hud.setup(fs, world, camera, "Player_1", {"camera_start":Vector3(position.x,0,-position.y), "alternate_mouse":true})
	assert(setup.ok, str(setup))
	hud.set_controller_layout(true)
	hud.select_controller_group(PackedInt64Array([id]))
	await process_frame
	world.advance(0.2)
	await process_frame
	await process_frame
	var construction := {}
	for command in hud.get_command_buttons():
		if command.get("template", "") == "GondorFarm":
			construction = command
	assert(not construction.is_empty(), str(hud.get_command_buttons()))
	assert(hud.activate_command(construction.slot, construction.in_palantir, false))
	var at := Vector2(2800, 2000)
	hud.camera_look_at(at)
	await process_frame
	await process_frame
	hud.inject_mouse_move(hud.world_to_pixel(at))
	for i in 8: await process_frame
	var preview: Dictionary = hud.get_placement_ghost_state()
	var feedback: Dictionary = hud.get_spellbook_state().resource_feedback # the HUD draws the claim text
	assert(feedback.placement_active and feedback.text_drawn, str(feedback))
	var found=false
	for ring in preview.existing_resource_rings:
		if ring.object==int(farm.output):
			found=true
			assert(ring.radius==preview.resource_radius)
			assert(ring.color==Color(0,1,0) or ring.color==Color(1,1,0) or ring.color==Color(1,0,0) or ring.color==Color(0,0,0))
	assert(found,str(preview.existing_resource_rings))
	assert(preview.resource_radius > 0, str(preview))
	assert(preview.resource_share > 0 and preview.resource_share <= 1, str(preview))
	hud.camera_look_at(Vector2(1800,1800))
	await process_frame
	await process_frame
	hud.inject_mouse_move(hud.world_to_pixel(Vector2(1800,1800)))
	for i in 8: await process_frame
	preview = hud.get_placement_ghost_state()
	assert(hud.get_spellbook_state().resource_feedback.text_drawn and preview.resource_share >= 0 and preview.resource_share <= 1) # tolerance: a claim share is a fraction; the map tiles free at this spot set its value.
	hud.controller_deselect()
	for i in 4: await process_frame
	assert(not hud.get_spellbook_state().resource_feedback.placement_active and not hud.get_spellbook_state().resource_feedback.text_drawn)
	assert(hud.get_placement_ghost_state().existing_resource_rings.is_empty())
	print("resource placement preview: PASS")
	hud.queue_free()
	world.queue_free()
	camera.queue_free()
	await process_frame
	quit()
