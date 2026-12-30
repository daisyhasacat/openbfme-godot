## The game on an Apple TV (NOT RETAIL; docs/MACOS.md, "Playing on an Apple TV"): starts the extension's TvStream when openbfme-display.cfg has
## tv_stream = true or the command line has --tv-stream. A child of the autoload `Release`, so that the menus stream too.
extends RefCounted

const DisplaySettings := preload("res://scripts/display_settings.gd")


static func wanted(from_command_line: bool) -> bool:
	if from_command_line:
		return true
	var settings := DisplaySettings.new()
	settings.load_file(DisplaySettings.default_path()) # the game reports the file's errors
	return settings.tv_stream


static func install(parent: Node, from_command_line: bool) -> void:
	if not wanted(from_command_line):
		return
	if not ClassDB.class_exists("TvStream"):
		push_error("TV STREAM not started: the openbfme extension is not loaded")
		return
	var node: Node = ClassDB.instantiate("TvStream")
	node.name = "TvStream"
	parent.add_child(node)
	var error: String = node.start(String(ProjectSettings.get_setting("application/config/name", "OpenBFME")))
	if error.is_empty():
		print("TV STREAM ready: choose this Mac on the TV")
	else:
		push_error("TV STREAM not started: " + error)
		node.queue_free()


## Moves the system's pointer, but leaves it alone while the game is on a TV only: someone else may be using it.
static func warp_mouse(position: Vector2) -> void:
	if not (ClassDB.class_exists("TvStream") and ClassDB.class_call_static("TvStream", "is_window_hidden")):
		Input.warp_mouse(position)
