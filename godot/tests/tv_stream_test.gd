extends SceneTree
## Playing on an Apple TV (scripts/tv_stream.gd, TvStream of the extension) as far as it goes without a window: the class, the setting, and that a start
## that cannot work says why. The picture, the sound and the controllers need a window and a TV (docs/MACOS.md).
##   godot --headless --path godot --script res://tests/tv_stream_test.gd   ->  "TV STREAM OK" and exit 0, else "TV STREAM FAIL ..." and exit 1

const DisplaySettings := preload("res://scripts/display_settings.gd")
const TvStreaming := preload("res://scripts/tv_stream.gd")

var _failed := false


func _check(what: String, ok: bool) -> void:
	if not ok:
		_failed = true
		printerr("TV STREAM FAIL ", what)


func _init() -> void:
	_run.call_deferred()


func _run() -> void:
	_check("the extension has the class", ClassDB.class_exists("TvStream"))
	_check("nobody watches", not ClassDB.class_call_static("TvStream", "is_watching"))
	_check("the window is not hidden", not ClassDB.class_call_static("TvStream", "is_window_hidden"))
	_check("no controllers", not ClassDB.class_call_static("TvStream", "has_controllers"))
	var node: Node = ClassDB.instantiate("TvStream")
	if ClassDB.class_call_static("TvStream", "is_available"):
		_check("outside the tree it says so", node.start("test") == "the node is not in the tree")
		root.add_child(node)
		_check("without a window it says so", node.start("test") == "there is no window to stream")
	else:
		_check("a build without it says so", String(node.start("test")).begins_with("this build has no TV streaming"))
	_check("a start that failed adds no effect", AudioServer.get_bus_effect_count(0) == 0)
	node.free()
	var settings := DisplaySettings.new()
	_check("off by default", not settings.tv_stream)
	settings.from_dict({"tv_stream": true})
	_check("the setting is read", settings.tv_stream and settings.errors.is_empty() and settings.copy().tv_stream)
	settings.from_dict({"tv_stream": "yes"})
	_check("another value is an error and changes nothing", settings.tv_stream and settings.errors.size() == 1)
	_check("the command line turns it on", TvStreaming.wanted(true))
	if not _failed:
		print("TV STREAM OK")
	quit(1 if _failed else 0)
