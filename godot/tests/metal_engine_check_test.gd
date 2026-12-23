## scripts/metal_engine_check.gd: which engines get the Metal copy-queue report.
extends SceneTree

const Check := preload("res://scripts/metal_engine_check.gd")


func _initialize() -> void:
	var failures := 0
	var cases := [
		# driver, version hex, ios, reported
		["metal", 0x040700, false, true], # the stock 4.7.0 editor that crashed
		["metal", 0x040701, false, true],
		["metal", 0x040702, false, false], # upstream's fix
		["metal", 0x040800, false, false],
		["metal", 0x040700, true, false], # the iOS build carries the patch
		["vulkan", 0x040700, false, false],
		["opengl3", 0x040700, false, false],
	]
	for c in cases:
		var text: String = Check.problem(c[0], c[1], "x", c[2])
		if text.is_empty() == c[3]:
			printerr("METAL CHECK FAIL: %s %x ios %s gave '%s'" % [c[0], c[1], str(c[2]), text])
			failures += 1
	if not Check.problem("metal", 0x040700, "4.7.stable", false).contains("4.7.2"):
		printerr("METAL CHECK FAIL: the report does not name the version to use")
		failures += 1
	print("METAL CHECK %s" % ("PASS" if failures == 0 else "FAIL"))
	quit(0 if failures == 0 else 1)
