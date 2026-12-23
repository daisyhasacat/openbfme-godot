## The Godot version the Metal renderer needs (desktop macOS).
##
## Godot 4.7.0 / 4.7.1's Metal driver checks its 64 KiB copy-queue scratch buffer for space before it aligns the write offset
## (drivers/metal/rendering_device_driver_metal.h, _copy_queue_buffer_consume): the offset can pass the buffer's end, the unsigned space left
## wraps, and the next uniform set's argument buffer is memcpy'd out of bounds. Many uniform sets in one frame (the end of a
## map load, the model preload waves) crash in _platform_memmove under force_draw / the scene's setup, with no message. Upstream
## fixed it in 4.7.2, the version the project pins (tools/test_gdscript.py, .github/workflows/release-package.yml). The iOS build is
## 4.7.0 with the same fix patched in (tools/release/godot_ios_metal_copy_queue.patch, docs/IOS.md), so it is not checked here.
extends RefCounted

const FIXED_VERSION := 0x040702 # 4.7.2


## The problem to report for this engine, or "" when there is none.
static func problem(driver: String, version_hex: int, version_text: String, ios: bool) -> String:
	if driver != "metal" or ios or version_hex >= FIXED_VERSION:
		return ""
	return ("Godot %s's Metal renderer writes past its copy-queue buffer when a map loads many materials in one frame, which crashes "
		+ "the game without a message. Run OpenBFME with Godot 4.7.2 (the version the project pins).") % version_text


## The problem for the running engine, or "".
static func current_problem() -> String:
	var info := Engine.get_version_info()
	return problem(RenderingServer.get_current_rendering_driver_name(), int(info.hex), str(info.string), OS.has_feature("ios"))
