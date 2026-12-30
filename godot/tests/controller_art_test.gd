extends SceneTree
## The controller art drawn by scripts/controller_art.gd, with the local res://controller_art/ copies switched off: what a clean checkout shows.
## assert() only logs a SCRIPT ERROR and the run carries on, so every check goes through _check and _finish quits 1 when any failed.
const Art := preload("res://scripts/controller_art.gd")
const STILL := ["reticle", "reticle_yellow", "reticle_a", "reticle_attack", "reticle_capture", "reticle_garrison", "reticle_invalid", "a_button", "ground_attack_good", "ground_attack_evil"]
const MOVING := ["reticle_ability", "reticle_ring", "select_ring", "select_ring_good"]
var _failures: Array[String] = []

func _check(ok: bool, reason: String) -> void:
	if not ok:
		_failures.append(reason)
		printerr("FAIL: ", reason)

func _initialize() -> void:
	Art.use_local = false
	Art.clear_cache()
	var seen := {}
	for name_text: String in STILL + MOVING:
		var texture := Art.texture(name_text)
		_check(texture is ImageTexture, name_text + " is drawn here, not loaded from the local folder")
		if texture == null:
			continue
		var side := texture.get_height()
		var frames := texture.get_width() / side
		_check(texture.get_width() % side == 0, name_text + " is a strip of square frames")
		_check(frames == (16 if name_text in MOVING else 1), "%s has %d frames" % [name_text, frames])
		var image := texture.get_image()
		image.clear_mipmaps()
		image.convert(Image.FORMAT_RGBA8)
		_check(image.get_pixel(0, 0).a == 0.0, name_text + " has a transparent corner")
		_check(image.get_used_rect().has_area(), name_text + " is not empty")
		var digest := hash(image.get_data())
		_check(not seen.has(digest), "%s looks the same as %s" % [name_text, seen.get(digest, "")])
		seen[digest] = name_text
		if frames > 1:
			_check(image.get_region(Rect2i(0, 0, side, side)).get_data() != image.get_region(Rect2i(side, 0, side, side)).get_data(), name_text + " moves")
		var frame := Art.frame(name_text)
		_check(frame != null and frame.get_width() == frame.get_height(), name_text + " gives one square frame")
	var plus := Art.texture("buy_powers")
	_check(plus is ImageTexture and plus.get_image().get_pixel(0, 0).a == 1.0, "buy_powers fills its square: the button cuts the circle")
	for i in 12: # controller_ui.gd plays 0 .. 11 as the palette opens
		var hint := Art.texture("shortcut_xbox_%02d" % i)
		_check(hint != null and is_equal_approx(float(hint.get_width()) / hint.get_height(), 1.6), "shortcut hint %d keeps its 320 x 200 shape" % i)
	for wrong in ["", "reticle_nothing", "shortcut_xbox_12", "shortcut_xbox_x"]:
		_check(Art.svg_text(wrong).is_empty(), "an unknown name is refused: '%s'" % wrong)
	Art.use_local = true
	Art.clear_cache()
	if not _failures.is_empty():
		printerr(_failures.size(), " check(s) failed")
		quit(1)
		return
	print("CONTROLLER ART PASS")
	quit()
