## The controller's reticles, focus halos and button glyph. The set drawn here is OpenBFME's own: SVG text rasterized on first use, so a clean checkout
## has all of it and no image file is needed. A local res://controller_art/<name>.tga (ignored by git: retail-extracted strips) takes a name's place.
## An animated name is one horizontal strip of square frames, in both sets.
extends RefCounted

const LOCAL := "res://controller_art/%s.tga"
const SIDE := 64                 # the square frames' drawing size
const RASTER_SCALE := 2.0        # 128 px frames: the reticle is 48 px at 720 lines, 144 px at 2160
const OPEN_FRAMES := 12          # shortcut_xbox_00 .. 11, the palette's opening
const FRAMES := {"reticle_ability": 16, "reticle_ring": 16, "select_ring": 16, "select_ring_good": 16} # the others are still

const INK := "#14181c"
const GREEN := "#5fd068"
const GOLD := "#f2c14e"
const RED := "#ef5350"
const BLUE := "#5aa9f0"
const PALE := "#eef2ea"
const VIOLET := "#b794f6"

static var use_local := true     # tests turn it off to check the set drawn here
static var _cache: Dictionary = {}
static var _frames: Dictionary = {}

static func clear_cache() -> void:
	_cache.clear()
	_frames.clear()

static func texture(name: String) -> Texture2D:
	if not _cache.has(name):
		var path := LOCAL % name
		_cache[name] = load(path) if use_local and ResourceLoader.exists(path) else _draw(name)
	return _cache[name]

static func frame(name: String, fps: float = 30.0) -> Texture2D:
	var strip := texture(name)
	if strip == null:
		return null
	var side := strip.get_height()
	var count := maxi(1, strip.get_width() / side)
	var index := int(Time.get_ticks_msec() * fps / 1000.0) % count
	var key := "%s:%d" % [name, index]
	if _frames.has(key):
		return _frames[key]
	var atlas := AtlasTexture.new()
	atlas.atlas = strip
	atlas.region = Rect2(index * side, 0, side, side)
	_frames[key] = atlas
	return atlas

static func _draw(name: String) -> Texture2D:
	var svg := svg_text(name)
	if svg.is_empty():
		push_error("Unknown controller artwork: " + name)
		return null
	var image := Image.new()
	var result := image.load_svg_from_string(svg, RASTER_SCALE)
	if result != OK:
		push_error("Controller artwork %s: %s" % [name, error_string(result)])
		return null
	image.generate_mipmaps() # the ground marker is seen from far away
	return ImageTexture.create_from_image(image)

## the drawing of a name, "" for a name that is not in the set
static func svg_text(name: String) -> String:
	if name.begins_with("shortcut_xbox_"):
		var index := name.trim_prefix("shortcut_xbox_")
		if not index.is_valid_int() or int(index) < 0 or int(index) >= OPEN_FRAMES:
			return ""
		return _document(320, 200, _shortcut_hint(float(int(index) + 1) / OPEN_FRAMES))
	var count: int = FRAMES.get(name, 1)
	var body := ""
	for i in count:
		var art := _picture(name, float(i) / count)
		if art.is_empty():
			return ""
		body += "<g transform=\"translate(%d 0)\">%s</g>" % [i * SIDE, art]
	return _document(SIDE * count, SIDE, body)

static func _document(width: int, height: int, body: String) -> String:
	return "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%d\" height=\"%d\" viewBox=\"0 0 %d %d\" fill=\"none\" stroke-linecap=\"round\" stroke-linejoin=\"round\">%s</svg>" % [width, height, width, height, body]

## one frame, drawn around (32, 32); phase runs 0 .. 1 over the strip and joins up at its ends
static func _picture(name: String, phase: float) -> String:
	match name:
		"reticle": return _brackets(PALE) + _dot(PALE)
		"reticle_yellow": return _brackets(GOLD) + _dot(GOLD)
		"reticle_a": return _brackets(GREEN) + _dot(GREEN) + _badge(GREEN, _letter_a(49, 49, 5.2, INK, 2.2))
		"reticle_attack": return _brackets(RED) + _dot(RED) + _badge(RED, _line("M45.5 45.5 52.5 52.5M52.5 45.5 45.5 52.5", INK, 2.4))
		"reticle_capture": return _brackets(BLUE) + _dot(BLUE) + _badge(BLUE, _line("M46.5 53.5V44.5L52.5 47 46.5 49.5", INK, 2.0))
		"reticle_garrison": return _brackets(GOLD) + _badge(GOLD, _line("M45.5 53V48.5A3.5 3.5 0 0 1 52.5 48.5V53", INK, 2.2)) + _outlined("M32 25V38M26.5 33 32 38.5 37.5 33", GOLD, 3.0)
		"reticle_invalid": return _outlined("M32 14A18 18 0 1 1 31.9 14ZM19.5 19.5 44.5 44.5", RED, 4.0)
		"reticle_ability":
			var marks := ""
			for i in 6: # six marks closing in and out, turning one place over the strip
				marks += _ray(TAU * (i + phase) / 6.0, 15.0 + 3.0 * cos(TAU * phase), 25.0 + 2.0 * cos(TAU * phase))
			return _outlined(marks, VIOLET, 3.4) + _dot(VIOLET)
		"reticle_ring":
			var at := Vector2(32, 32) + Vector2.from_angle(TAU * phase) * 19.0
			return _ring(19.0, INK, 9.0) + _ring(19.0, "#c98a1b", 6.0) + _ring(20.0, "#ffe08a", 1.6) + "<circle cx=\"%.2f\" cy=\"%.2f\" r=\"3\" fill=\"#fff7d6\"/>" % [at.x, at.y]
		"select_ring": return _halo("#ff6a2b", "#ffc46b", phase)
		"select_ring_good": return _halo("#4fb3ff", "#d7f0ff", phase)
		"a_button": return "<circle cx=\"32\" cy=\"32\" r=\"28\" fill=\"%s\" stroke=\"%s\" stroke-width=\"4\"/>" % ["#2f9e44", INK] + _letter_a(32, 32, 13.0, "#ffffff", 5.5)
		"buy_powers": # fills the square: the command button cuts its circle
			return "<rect width=\"64\" height=\"64\" fill=\"#24405f\"/>" + _ring(22.0, "#5b86b8", 1.6) + _outlined("M32 18V46M18 32H46", GOLD, 6.0)
		"ground_attack_good", "ground_attack_evil":
			var color := GOLD if name.ends_with("good") else RED
			return _outlined("M32 7A25 25 0 1 1 31.9 7Z", color, 2.6) + _outlined("M20 20 44 44M44 20 20 44M20 38 26 44M44 38 38 44", color, 3.6)
	return ""

## four corner brackets: the middle stays clear, so the target under the reticle can be seen
static func _brackets(color: String) -> String:
	return _outlined("M13 22V13H22M42 13H51V22M51 42V51H42M22 51H13V42", color, 3.4)

static func _dot(color: String) -> String:
	return "<circle cx=\"32\" cy=\"32\" r=\"2.6\" fill=\"%s\" stroke=\"%s\" stroke-width=\"1.6\"/>" % [color, INK]

## the round sign on the lower right bracket, so the reticles differ by shape and not by colour alone
static func _badge(color: String, art: String) -> String:
	return "<circle cx=\"49\" cy=\"49\" r=\"10.5\" fill=\"%s\" stroke=\"%s\" stroke-width=\"2\"/>" % [color, INK] + art

static func _letter_a(x: float, y: float, half: float, color: String, width: float) -> String:
	return _line("M%.2f %.2fL%.2f %.2fL%.2f %.2fM%.2f %.2fH%.2f" % [x - half * 0.8, y + half, x, y - half, x + half * 0.8, y + half, x - half * 0.48, y + half * 0.3, x + half * 0.48], color, width)

static func _line(path: String, color: String, width: float) -> String:
	return "<path d=\"%s\" stroke=\"%s\" stroke-width=\"%.2f\"/>" % [path, color, width]

## a line with a dark edge: it stays readable on snow, grass and fire
static func _outlined(path: String, color: String, width: float) -> String:
	return _line(path, INK, width + 2.6) + _line(path, color, width)

static func _ring(radius: float, color: String, width: float, opacity := 1.0) -> String:
	return "<circle cx=\"32\" cy=\"32\" r=\"%.2f\" stroke=\"%s\" stroke-width=\"%.2f\" stroke-opacity=\"%.2f\"/>" % [radius, color, width, opacity]

static func _ray(angle: float, from: float, to: float) -> String:
	var way := Vector2.from_angle(angle)
	var a := Vector2(32, 32) + way * from
	var b := Vector2(32, 32) + way * to
	return "M%.2f %.2fL%.2f %.2f" % [a.x, a.y, b.x, b.y]

## the focused command's halo. Its rectangle is 1.5 times the button (controller_command_button.gd), so the button's rim is at radius 21.3
static func _halo(color: String, light: String, phase: float) -> String:
	var pulse := 0.5 + 0.5 * cos(TAU * phase)
	var sparks := ""
	for i in 4:
		var start := TAU * (i + phase) / 4.0
		var a := Vector2(32, 32) + Vector2.from_angle(start) * 23.5
		var b := Vector2(32, 32) + Vector2.from_angle(start + 0.7) * 23.5
		sparks += "M%.2f %.2fA23.5 23.5 0 0 1 %.2f %.2f" % [a.x, a.y, b.x, b.y]
	return _ring(25.0, color, 8.0, 0.14 + 0.10 * pulse) + _ring(24.0, color, 4.0, 0.45 + 0.2 * pulse) + _ring(23.0, light, 1.6, 0.9) + _line(sparks, light, 3.0)

## beside the palette's shortcuts: a D-pad with up and down lit, growing in as the palette opens
static func _shortcut_hint(open: float) -> String:
	var cross := "M-8 -24H8V-8H24V8H8V24H-8V8H-24V-8H-8Z"
	return "<g transform=\"translate(58 106) scale(%.3f)\" opacity=\"%.3f\"><path d=\"%s\" fill=\"%s\" stroke=\"%s\" stroke-width=\"3\"/><path d=\"M0 -19 5 -12H-5ZM0 19 5 12H-5Z\" fill=\"%s\"/></g>" % [0.6 + 0.4 * open, minf(1.0, 0.35 + 0.65 * open), cross, INK, "#c4b48a", GOLD]
