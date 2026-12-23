# Controller design (proposal)

Status: steps 1 and 2 of the order of work are implemented. The rest is a
proposal unless marked **exists**. "What is missing" describes the state before
step 1.
[CONTROLLER.md](CONTROLLER.md) describes what ships today. This is an OpenBFME
addition, not RotWK 2.01 behaviour.

## Goal

A player can start the game, set up a match, play it to the score screen and
leave without touching a mouse or keyboard, at a pace that holds up against the
AI on Hard.

Three rules follow from the existing code and stay fixed:

1. **The reticle is the screen centre.** The left stick moves the world under it.
2. **Hold a trigger to change what the buttons do; let go to be back in the
   battle.** By default no mode survives releasing the trigger.
3. **Orders use the retail message stream.** The controller layer never writes
   simulation state, so replays and lockstep games are unaffected.

## What is missing today

| Gap | Where it shows |
|---|---|
| No control groups; Favorites holds one group | `controller_ui.gd` `_favorites` |
| No Stop: the action exists, no gameplay button resolves to it | `01_controller_keybinds.lua` `game` |
| Attack-move only as a double tap, after a first plain move | `controller_input.gd` `_input` |
| No binding for Objectives / Diplomacy, and controller mode hides the minimap buttons | `01_controller_keybinds.lua`, CONTROLLER.md |
| No minimap travel in the classic HUD, and no ping wheel, beacon or chat | no binding |
| No quick route to production buildings | `get_controller_objects` has heroes, builders, units |
| The palette is one row stepped left/right, and drops hidden commands, so a command's place shifts | `controller_ui.gd` `_refresh`, `_layout` |
| With the HUD mode set to *hidden*, RT opens nothing | `adaptive_hud.gd` `_palette`, `controller_ui.gd` `_toggle` |
| Prompts are Xbox-only; no vibration; rebinding means editing Lua | |
| War of the Ring, Create-a-Hero and the caster HUD scripts have no controller code | `wotr.gd`, `create_a_hero_view.gd`, `caster_hud.gd` |

Spare inputs: **LT** (used only while placing a building), **D-pad Right**,
**View/Back**, and **LB/RB**, whose zoom duplicates the right stick.

## Battle layer (nothing held)

Bold marks a change.

| Input | Action |
|---|---|
| Left stick / click | Pan / home base |
| Right stick / click | Rotate and zoom / reset camera |
| A | Select, or the contextual order |
| A twice | On a unit: select that type. On ground: attack-move |
| A held | Grow the selection circle |
| A+B held | Formation preview |
| B | Deselect, cancel targeting or placement |
| X | Centre on the selection |
| Y | Go to the last alert |
| D-pad Up / Down / Left | Next hero / next builder / whole army |
| **D-pad Right** | **Next production building** |
| **LB / RB** | **Previous / next non-empty control group** (was zoom) |
| **View** | **War map** |
| Menu | Pause menu |

## Orders layer (hold LT)

| Input | Action |
|---|---|
| LT + A | Attack-move to the reticle, in one press |
| LT + B | Stop |
| LT + X | Next stance: Aggressive, Battle, Hold Ground |
| LT + Y held | Ping wheel at the reticle; left stick picks, release places, B cancels |
| LT + D-pad, tap | Recall group 1 (Up), 2 (Right), 3 (Down), 4 (Left) |
| LT + D-pad, double tap | Recall and centre the camera |
| LT + D-pad, hold 0.4 s | Save the selection to that group |

Groups are the game's own teams (`CREATE_TEAM1`, `SELECT_TEAM1`, ...), so the
keyboard's Ctrl+1 and the pad see the same groups. LB/RB reaches all ten.

While a building is being placed LT keeps its present meaning, grid snap, and
the orders layer is off until LT is released: the B after the one that cancels
the building must not become Stop.

Recall acts when the button is released before 0.4 s, because the same button
saves when held. The other orders act on press.

## Command ring (hold RT)

The row becomes a ring around the reticle, using the same circular retail
artwork as now.

| Input | Action |
|---|---|
| Left stick | Point at a command (camera pan is already locked while RT is held) |
| D-pad Left / Right | Step around the ring |
| A | Use it |
| B | Cancel one queued item |
| **X** | **Queue five** |
| Y | Back to the unit's commands |
| **LB / RB** | **Section: Commands, Powers, Heroes, Builders, Groups** |
| D-pad Up / Down | Next / previous page when a section has more than eight entries |

- **Places are fixed.** An entry sits at its command-set position, and an
  unavailable command is dimmed in place. Muscle memory needs this.
- **The stick selects and never activates.** Returning it to neutral keeps the
  last choice, so A can be pressed with the left thumb at rest.
- **Previews wait.** Focusing a build command readies its ghost today. On a ring
  the stick sweeps past entries, so the ghost readies after 150 ms of rest.
- The middle of the ring shows name, cost, queue count and, when unavailable,
  the reason. Resources and command points sit under it.
- The ring is the one controller command UI in the *classic*, *modern* and
  *hidden* HUD modes. `adaptive_hud.gd`'s own pad path goes away.
- Groups replaces Favorites.

## War map (View)

A large minimap with its own cursor. The game keeps running.

| Input | Action |
|---|---|
| Left stick | Move the cursor |
| A | Send the camera there and close |
| X | Send the selection there and stay open |
| Y | Ping there |
| LB / RB | Map / the native Objectives and Diplomacy screen |
| B or View | Close |

Built on `get_adaptive_minimap()` and `adaptive_minimap_click(uv, order)`, which
**exist**.

## Menus

`menu_pad.gd` stays: D-pad and right stick move focus, left stick is a pointer,
A/B accept and go back, LB/RB change tabs, LT/RT change lobby section. To add:

- **Prompt bar** along the bottom with the actions valid now.
- **On-screen keyboard** for profile, save, hero and chat text. Steam's own
  keyboard is not assumed.
- **War of the Ring:** left stick pans, D-pad steps between territories, A
  selects or moves an army, X ends the turn after a confirmation.
- **Create-a-Hero:** right stick turns the model, LB/RB change category.

## Prompts, feedback and settings

- **Glyphs** in Xbox, PlayStation, Nintendo and Steam Deck sets, chosen from the
  device name, with an override. Nintendo keeps physical positions, so the
  bottom button is always "accept". `controller_art.gd` **exists** and draws the
  reticles and the Xbox A; the other sets join it in step 5. Local retail strips
  remain an optional override.
- **Prompts in battle** show for the held layer only. The battle layer shows
  none after the first few matches.
- **The last device used decides the UI.** Touching the mouse returns the
  pointer and mouse HUD at once; any pad input brings the reticle back.
- **Vibration:** short for an illegal placement, medium when the base is
  attacked, long when a hero falls. Never for routine orders. Off switch.
- **Options > Controller** replaces the console tab: stick sensitivity, dead
  zones, inverted zoom, vibration, glyph set, assist radius, swapped sticks,
  *hold or toggle* for LT and RT, hold time, and rebinding with conflict checks.
- Text and ring size follow `OpenBFMEUIScale`.

## Not offered

| Feature | Why |
|---|---|
| Queued waypoints | The orders queue is not ported (stop S-281) |
| Force attack | Not in retail; awaiting a decision (stop S-1675) |
| Previous / next unit | Retail's metas do nothing; heroes, builders and groups cover it |
| Camera bookmarks | War map, home base, groups and alerts cover it; kept for rebinding |

## How it is built

- **Contexts.** `resolve_action` passes Lua one context name. `menu`, `game`,
  `orders`, `ring` and `placement` **exist**; `map` arrives with the war map. Lua keeps the binding table. RT wins if both triggers are held.
- **A release belongs to its press** (**exists**). The context is fixed when a button goes
  down, so letting go of LT before A cannot turn the release into another
  action.
- **Native methods** on `InGameHudNode`: `controller_team(action, group)`,
  `get_controller_teams()`, `controller_stop()`, `controller_next_stance()` and a
  `production` role for `get_controller_objects` **exist**. Step 3 adds
  the command-set position for hidden entries in `get_command_buttons`.
- **Ping wheel:** `open_pad`, `aim` and `close` **exist**, beside its key and
  mouse handling. It is off in network games, where allies would not see the
  pings; the war map's Y follows that.
- `controller_ui.gd` splits into the ring, the prompt bar and the war map.

## Order of work

Each step ships alone and extends the matching `godot/tests/controller_*` test.

| # | Step | Done when |
|---|---|---|
| 1 (done) | Contexts, press ownership, our own reticle and A glyph art | A clean checkout shows a reticle; existing controller tests pass |
| 2 (done) | Orders layer with its ping wheel, control groups, LB/RB, D-pad Right | Groups made on the pad recall from the keyboard, and the reverse |
| 3 | Command ring in all three HUD modes | Any command on a page takes one stick push and A |
| 4 | War map | Objectives and Diplomacy open from the pad |
| 5 | Options page, rebinding, vibration, prompt bar, the other glyph sets | Every setting is reachable by pad and survives a restart |
| 6 | On-screen keyboard, War of the Ring, Create-a-Hero | A full session with no mouse or keyboard |

Automated tests cannot judge feel. Steps 2 and 3 each need a played match on a
physical controller before their timings (0.4 s, 150 ms) are settled.
