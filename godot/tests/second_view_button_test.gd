## scripts/second_view.gd: the "Pop out view" button sits below AdaptiveHUD's top bar while that bar shows (at its fixed spot it covered the
## bar's "Battle controls" label), and returns to its own spot when the bar is hidden or there is no AdaptiveHUD.
extends SceneTree

var failures := 0


class FakeGame extends Node:
	enum State { PLAYING, MENU }
	var _state := State.PLAYING
	var _hud: Node
	var _world: Node
	var _control_bar_hidden := false


class FakeAdaptive extends Node:
	var rect := Rect2()
	func top_panel_rect() -> Rect2: return rect


func _initialize() -> void:
	call_deferred("run")


func check(ok: bool, message: String) -> void:
	if not ok:
		printerr("SECOND VIEW BUTTON FAIL: ", message)
		failures += 1


func run() -> void:
	# second_view.gd finds the bar through this method by name: a rename would put the button back over the label without an error
	var adaptive_script: GDScript = load("res://scripts/adaptive_hud.gd")
	check(adaptive_script.get_script_method_list().any(func(m: Dictionary) -> bool: return m.name == "top_panel_rect"),
		"adaptive_hud.gd has no top_panel_rect()")
	var game := FakeGame.new()
	root.add_child(game)
	game._hud = Node.new()
	game.add_child(game._hud)
	var view = load("res://scripts/second_view.gd").new()
	view.game = game
	game.add_child(view)
	await process_frame
	var home := Vector2(16, 48)

	view._process(0)
	check(view.button.position == home, "without AdaptiveHUD the button left its spot: %s" % view.button.position)

	var adaptive := FakeAdaptive.new()
	adaptive.name = "AdaptiveHUD"
	game.add_child(adaptive)
	adaptive.rect = Rect2(Vector2(12, 6), Vector2(600, 40))
	view._process(0)
	check(view.button.position == Vector2(12, 54), "below the shown bar: expected (12, 54), got %s" % view.button.position)
	check(not adaptive.rect.intersects(Rect2(view.button.position, view.button.size)), "the button overlaps the top bar")

	adaptive.rect = Rect2(Vector2(0, 0), Vector2(800, 120)) # a taller bar (a larger UI scale)
	view._process(0)
	check(view.button.position == Vector2(0, 128), "follows the bar's height: expected (0, 128), got %s" % view.button.position)

	adaptive.rect = Rect2() # the bar hidden (AdaptiveHUD mode 'hidden')
	view._process(0)
	check(view.button.position == home, "with the bar hidden the button did not return: %s" % view.button.position)

	game.queue_free()
	await process_frame
	print("SECOND VIEW BUTTON %s" % ("PASS" if failures == 0 else "FAIL"))
	quit(0 if failures == 0 else 1)
