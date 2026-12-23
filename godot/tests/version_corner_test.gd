## scripts/release/release.gd style_corner: the version corner's lines stack without overlapping. The version label has a second line (the commit)
## that the Logs link covered while the stacking counted one line per label.
extends SceneTree

var failures := 0


func _initialize() -> void:
	call_deferred("run")


func check(ok: bool, message: String) -> void:
	if not ok:
		printerr("VERSION CORNER FAIL: ", message)
		failures += 1


func run() -> void:
	await process_frame # the Release autoload's _ready builds the corner
	var release: Node = root.get_node_or_null("Release")
	if release == null or release._watermark == null:
		printerr("VERSION CORNER FAIL: the Release autoload built no version corner (is the openbfme extension loaded?)")
		quit(1)
		return
	var version: Label = release._watermark.get_node("Version")
	var logs: Control = release._watermark.get_node("OpenLogs")
	var note: Label = release._update_note
	release.set_update_note("Checking for updates…")
	for lines in [1, 2, 3]:
		version.text = "\n".join(PackedStringArray(range(lines).map(func(i: int) -> String: return "version line %d" % i)))
		for size in [Vector2(1024, 768), Vector2(1920, 1080), Vector2(3840, 2160)]:
			var errors := []
			release.style_corner(null, size, errors)
			var what := "%d line(s) at %s" % [lines, size]
			var version_bottom: float = version.offset_top + version.get_combined_minimum_size().y
			var logs_bottom: float = logs.offset_top + logs.get_combined_minimum_size().y
			check(version.offset_top >= 0, what + ": the version starts above the window")
			check(logs.offset_top >= version_bottom - 0.5, "%s: the Logs link (top %.1f) covers the version (bottom %.1f)" % [what, logs.offset_top, version_bottom])
			check(logs.offset_top <= version_bottom + 2.0, "%s: a gap under the version (Logs at %.1f, version ends %.1f)" % [what, logs.offset_top, version_bottom])
			check(note.offset_top >= logs_bottom - 0.5, "%s: the update note (top %.1f) covers the Logs link (bottom %.1f)" % [what, note.offset_top, logs_bottom])
	release.set_update_note("")
	print("VERSION CORNER %s" % ("PASS" if failures == 0 else "FAIL"))
	quit(0 if failures == 0 else 1)
