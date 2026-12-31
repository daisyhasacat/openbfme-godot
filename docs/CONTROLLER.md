# Controller controls

**backslash (`\`)** toggles forced controller layout without a gamepad. During gameplay, hold **Tab** to imitate RT and open the palette; release Tab to close it. While held: arrows navigate, Enter selects, Backspace cancels queued production, X saves Favorites, and Y returns to commands. During gameplay the cursor stays at the viewport centre. Backslash again restores normal keyboard controls. The FPS counter shortcut is now **F10**. Menus retain their shared arrow-key navigation.

The first controller used owns input until disconnected. Godot's standard controller mapping supplies Xbox names (A/B/X correspond to PlayStation Cross/Circle/Square).

| Control | Menus | Gameplay |
|---|---|---|
| D-pad | Directional menu focus | Up: cycle heroes; Down: cycle builders; Left: select your units; Right: cycle the buildings that recruit |
| Left stick | Pointer movement | Analog camera pan: proportional speed, full diagonal direction |
| Right stick | Directional focus with repeat | Rotate horizontally; zoom vertically |
| A / Cross | Activate focused button | Select, place, or issue the native contextual order (move, attack, enter, repair) |
| B / Circle | Back / Escape | Remove the object under the reticle from selection; empty ground clears selection; cancel targeting/placement |
| LB / RB | Previous / next focus | Previous / next control group (zoom out / in while placing a building) |
| X / Square | Main menu: open Skirmish; skirmish setup: Start Game | Centre camera on selection |
| Y / Triangle | — | Go to the latest minimap alert |
| Left-stick click / L3 | — | Go to home base |
| Right-stick click / R3 | — | Reset camera angle |
| Start / Options | Escape | Pause/options menu |
| Hold A+B | — | Preview a formation; left stick aims and sets width, release either button to deploy |
| Hold RT | — | Open command palette |
| Hold LT | — | Orders and control groups, below; grid snap while placing a building |

### Orders and control groups (hold LT)

| Control | Order |
|---|---|
| A / Cross | Attack-move to the reticle, in one press |
| B / Circle | Stop |
| X / Square | Next stance: Aggressive, Battle, Hold Ground |
| Y / Triangle, held | Ping wheel at the reticle: the left stick picks, letting go of Y places, B cancels |
| D-pad, tapped | Recall group 1 (Up), 2 (Right), 3 (Down) or 4 (Left); a second tap centres the camera on it |
| D-pad, held 0.4 s | Save the selection to that group |

The groups are the game's own: Ctrl+1 on a keyboard and LT + D-pad Up held make the same group 1, and either device recalls it. LB / RB step through all ten in the order of the number row (1 to 9, then 0), skipping the empty ones; with a single group, a second press centres on it. Unlike the keys, recalling an empty group or saving an empty selection does nothing. A short line under the reticle names the group or stance.

The ping wheel follows its option and stays off in network games, as with its key. LT keeps its placement meaning until it is released: after cancelling a building with LT held, B is still Deselect, not Stop. RT wins when both triggers are held.

Main-menu arrow keys and D-pad use the same reference order: Tutorials → Solo Play → Multiplayer → Options → My Heroes → Quit, wrapping at either end. Up moves through the selected group's items in reference order; Down reverses it. Enter/Space and A activate the selection. Moving the mouse returns to pointer navigation.

While holding RT, Left/Right select commands across the full command row. Up enters the four shortcuts above the left Palantir and climbs through Powers, Heroes, Builders, and Favorites; Down descends and returns to commands. A opens a shortcut or activates the selected entry. B cancels queued production on a command. Y returns to the selected unit's commands. X saves the current selection to Favorites; A on its entry recalls surviving, selectable units you own. Favorites last for the current match.

The four Palantir shortcuts keep their names beside the icons, and the palette line names the highlighted shortcut. While the power store is open, a prompt line names D-pad, A and B. The palette uses native circular RadialBorder/RadialOver/RadialPush artwork and circular hit areas. Its command images preserve the same opaque RGB backgrounds as native recruitment buttons. All commands appear together in a single row, with smaller circles that shrink to fit the available width beside the Palantir. The bottom command row uses native mapped icons, live availability, costs and queue counts. Native HUD handlers perform activation, production cancellation and spell targeting. Heroes and Builders list your selectable units. Powers lists your assigned spellbook slots and a Buy powers entry. Its purchase list uses the native spell store; B returns, and releasing RT closes the store and applies purchases. Unavailable commands remain visible and use the native availability checks.

Highlighting a building or a targeted ability previews it. The preview ends when the highlight moves to another command or to the shortcuts, and when the selection changes to other objects; releasing RT keeps it, so the building can be placed. While a fortress submenu is open, the fortress construction list is left out of the row and returns with Back.

Held input releases on context changes, focus loss and disconnect. The palette closes when RT is released or gameplay ends. Controller state does not affect saved games.

Double-press **A / Cross** within 300 ms with a friendly unit under the cursor to select your selectable units of that type across the map, subject to the normal selection limit. Enemy units and structures are excluded. Double A over ground retains attack-move. Placement, targeted abilities and disabled gameplay input keep their existing behavior.

## Lua adaptation and interfaces

`godot/dev/00_controller_config.lua` through `04_controller.lua` adapt the local BFME2Lua repository's `controller.lua`, `lib/keybinds.lua`, and `lib/controller/{config,controls,palantir}.lua`. These modules use `package.preload` because the companion VM has no filesystem module loader. Numeric filename prefixes define reload order. The game loads them at startup; **Ctrl+Shift+F5** or `bfme.console.reload()` reloads them during play.

`controller.action(button, context)` looks a button up in its context's table: `menu`, `game`, `orders` (LT held), `ring` (RT held) or `placement` (a building is being placed; it starts with the `game` bindings, and keeps zoom on LB/RB). `team1` to `team9` and `team0` bind a button to a control group. An unknown context is an error. `controller_input.gd`'s `context()` picks the context when a button goes down, and the release keeps that action, whatever has changed since. A press cancelled by a menu, focus loss or the palette takes its release with it. `controller.ui.navigate(action,count)` owns command selection, command focus, shortcut focus and submenu selection. Edit `lib.keybinds` for bindings and arc coordinates. Lua config controls radial left-stick deadzone, analog pan speed (`cameraPanSpeed`), pointer speed and stick menu repeat; the host reads it at startup and when RT opens.

`controller_input.gd` handles devices and axes; `controller_ui.gd` renders the palette and adapts Lua actions to the live HUD. Added native `InGameHud` interfaces:

- `activate_command(slot,in_palantir,cancel=false)`: reevaluates availability and uses the normal command/message handlers.
- `get_command_icon(name)`: resolves mapped retail artwork as an atlas texture.
- `get_controller_objects(role)`: lists selectable local heroes, builders, units, or `production` (finished buildings whose command set has a unit button).
- `controller_cancel_pending()`: ends a building placement or an ability waiting for its target, at once and without a click.
- `controller_team(action,group)` and `get_controller_teams()`: save or recall a control group through the keyboard's own messages; list the groups with someone in them.
- `controller_stop()` and `controller_next_stance()`: the Stop and stance hotkeys' messages.
- `select_controller_group(ids)`: validates ownership/liveness and synchronizes client and logic selection through the normal message stream.
- `get_command_buttons()` also exposes `image`, `label`, and `timer`.

This implements the command palette and core controller play flow. Reference features such as touchpad gestures, modifier combinations and specialized controller editors for every lobby gadget are not included. Physical-controller testing remains necessary; automated Lua, input, UI and live-game checks cover the host interfaces.

Controller mode matches the reference visibility policy: hide native portrait commands, the builder-list shortcut, the assigned powers bar and floating building-command bubbles (including their hit areas). The minimap, portrait, resources and hero entries remain. The three minimap buttons (Options, Objectives and Player Magic) are hidden and cannot receive pointer clicks in controller mode. Native visibility is restored when keyboard-controller mode is disabled or the pad disconnects.

Controller command focus and mouse hover use the native InGameHelpBox provider, delay, command composition and APT tooltip movie. Hero/builder entries use native unit help; assigned powers use native spell command help. No custom tooltip panel is drawn.

Like the reference Palantir controller, focusing an enabled builder construction command readies its native placement preview. Targeted portrait commands also arm on focus. Trigger release preserves placement; A/Enter while the palette is open confirms the current world target. Production and purchases never execute merely from focus.

Hold comma/period (`<` / `>`, with or without Shift) during gameplay to rotate the camera left/right. The reloadable Lua game and palantir bindings map `Comma`/`Period` to `rotateLeft`/`rotateRight`. Releasing the key, opening a menu/console, or losing focus stops rotation.

The reticles, focus halos, A glyph and attack marker are drawn by `godot/scripts/controller_art.gd` from SVG text, so a clean checkout has them all. A local `godot/controller_art/<name>.tga` takes a name's place when present: that ignored folder holds copies of BFME2Lua `dev/cursors`, which contain retail-extracted Xbox/PC art and must not be committed. Local exports include it. Selected command circles use the 30 fps good/evil halo and A glyph; active controller mode replaces the pointer with the contextual reticles. During controller gameplay the pointer stays at the viewport centre, including while targeting from the palette. The left stick pans; the right stick rotates and zooms. Controller camera bounds let the centre reach the map border; leaving controller mode restores normal camera margins. A evaluates the object under the reticle: applicable actions such as attack, garrison, capture and repair take precedence; otherwise it selects that object, or orders movement over ground. (A mouse order over a selectable object with nothing better to do is a move; A selects it.) Its release always uses the same button as its press.

While a construction preview is active, hold A to anchor it and aim the left stick to rotate the building. Release A to confirm, or press B to cancel. Camera movement stays locked during the hold, then waits 300 ms and for the left stick to return to its deadzone before resuming. The cursor stays on the anchor.

The console’s **Controller** tab sets **Selection assistance radius** (0–200 screen pixels at 720p, scaled with viewport height; default 48). With no direct object under the reticle, A selects the nearest eligible friendly, unselected unit in that radius. Direct hits, placement, ability targeting and GUI controls keep their normal behavior. Set 0 to disable. The setting is saved in `user://controller_options.cfg`; its live Lua option is `controller.config.selectionAssistRadius`. Hidden palantir controls also remove their parent backgrounds (`CommandBackground` and `PalantirButtons`).

Controller targeting previews the same direct or assisted target that A uses. A selectable unit or building displays the green A reticle and its native health bar before selection; moving outside the assistance radius clears that hover. Attack and garrison actions retain their contextual reticles.

Double-tap A within 300 ms while issuing orders with units selected to attack-move to the reticle. The second tap sends the native attack-move order and replaces the move star with the Xbox gold axe ground marker. Selection, construction and menu taps retain their normal behavior.

Hold **LT** or **Shift** during building placement to snap positions to a world-aligned map grid and rotations to 45° steps. A terrain-following grid appears around the preview while held. Set **Placement grid spacing** in the console’s Controller options (10–200 map units; default 50). The saved Lua option is `controller.config.placementGridSpacing`. Press **G** while placing a building to turn the grid 45° (press again to return it to the map's axes); the angle is kept for the rest of the game. While the grid shows, every player's building near the cursor gets the same footprint square as the preview. After a successful placement while Shift or LT is held, the same building stays selected with its final rotation, ready for another site. Release the modifier to return to free placement; a placement without the modifier ends the preview. Right-click, B or Escape cancels. Buildings with static production exit coordinates show a green arrow from the unit creation point toward their natural exit path, including while rotating. Bone-driven spawn exits have no static direction marker. Repeated placement retains existing construction orders: ordinary dozers can interrupt their current job rather than queue construction tasks.

Hold A for at least 250 ms to grow a gold selection circle around the cursor. Release to select friendly selectable units within its map radius (buildings excluded). The radius grows up to 600 map units; camera movement pauses during the hold. B cancels. Short taps keep contextual selection/orders and double-tap attack-move; construction holds still rotate buildings.

With selected mobile units, hold both mouse buttons on the terrain to preview a formation. Drag to choose its facing and width; release either button to deploy. Green ground rings mark each unit or battalion destination and arrows show its final facing. Escape or focus loss cancels. Formation placement preserves the selection and suppresses selection drags and camera drag scrolling.

A+B formation aiming pauses both camera sticks. Releasing the formation leaves a short delay and waits for the left stick to return to neutral before camera panning resumes. Holding A alone still grows the selection circle. B alone deselects on release so either A+B press order works. Opening the palette, leaving gameplay, or disconnecting cancels the preview.

Attack move: the selected units' Attack Move button (A in English) arms the
retail AttackMove cursor. Left-clicking a destination submits the command; the
alternate mouse setup also accepts the usual right-click movement command. The
right release preserves this pending command until context input submits it,
instead of cancelling it and sending an ordinary move. Units acquire enemy units
and buildings along the way, then resume toward the original destination.

Attack targeting shares a nearby-enemy area with mouse input: 32 pixels at 720p,
scaled with viewport height. With combat units selected, hovering near an enemy
unit shows the red attack cursor or controller reticle, and clicking or pressing A
orders an attack on that same target. Direct model hits keep priority; nearby
attack assistance does not affect building placement or targeted abilities. This
is an OpenBFME input improvement independent of wall rebalance and weapon range.

## Skirmish lobby

Start starts the game from the skirmish lobby through its normal start checks.
LB/RB switches between Maps and Rules. The D-pad moves between controls,
favoring controls aligned with the current row or column. Map lists use Up/Down
to browse maps. For a closed dropdown, directions move focus without changing
the setting. Press A to open it, Up/Down to preview a choice, then A to confirm.
B cancels the preview. Changing tabs also cancels an unconfirmed dropdown.
This includes the player-color image dropdowns.

In the skirmish lobby, LT cycles Bottom Bar → Players → Maps/Rules; RT cycles backward.
Thin corner accents in the native menu palette mark the active area.
D-pad/left-stick navigation stays within it; triggers cancel an unconfirmed
dropdown before changing area. Mouse movement and real keyboard input leave
section mode, retaining their existing navigation. Modal profile dialogs remain
fully navigable. LB/RB still changes Maps/Rules, and Start still starts the game.

Keyboard shortcut: **Shift+Q** immediately closes the game, including during a
match, without the quit confirmation.

Menu input must not consume gameplay events: when no menu is active, trigger
motion and A releases go to the gameplay controller. Only releases belonging to
an earlier menu press are retained across a menu-to-game transition. The real
scene-dispatch regression in `godot/tests/controller_routing_test.gd` checks RT
palette open/close, A selection completion, resumed camera panning and release
ownership. The Lua binding table remains the gameplay action source.
D-pad/right-stick navigation stays within it; triggers cancel an unconfirmed
dropdown before changing area. Mouse movement and real keyboard input leave
section mode, retaining their existing navigation. Modal profile dialogs remain
fully navigable. LB/RB still changes Maps/Rules.

A controller is claimed by a button press or axis input beyond the dead zone.
Drift and releases from unused controllers cannot claim it. A button press on
another controller safely releases the old controller's held menu input before
handoff.

Menu input leaves gameplay events available when no menu is active. Releases
belonging to an earlier menu press stay consumed across a menu-to-game transition.

Network and online staging lobbies use the same LT/RT section cycle. LB/RB
cycles Maps, Rules and Chat within the shared panel. Native Escape-menu
navigation uses the same D-pad/right-stick, A and B mapping.
