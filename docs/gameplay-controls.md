# Practice controls and presentation

The main menu has three choices: **Play** (Trickshot, Offline Match, LAN, Maps, Replays), **Customize** (Classes, Gunsmith, Camos) and **Settings** (Controls, Graphics). In a game, Escape / Start opens a pause screen with Resume, Customize, Settings and Main menu (or Leave match). On any page, Escape / B goes back one level and Q / E, Tab or LB / RB switch between that page's tabs. Arrows / D-pad select rows; Left / Right adjust values; Enter / A activates. There is no quit row: Escape at the main menu opens an "Exit to desktop?" popup, which starts on Cancel.

## Saved attempt position

Stand upright on supported ground, a platform, or a balcony. Use **Save position** in the Practice tab, K, or D-pad Right. The current location and view direction become the reset point for this map session. Use T / D-pad Down or **Reset to saved position** to repeat attempts with weapons and targets reset. Saving in the air, while crouched, during replay playback, or while a successful replay is finishing is rejected. Map travel starts a fresh session.

## Controller input

Windows builds use the bundled GameInputWindows plugin, including connection/disconnection handling. Windows per-platform GameInput settings enable standard gamepad readings; XInputDevice is disabled to avoid duplicate gamepad events. Keyboard and mouse continue through the normal Windows input path. Controls remain Left stick move, Right stick look, A jump, L3 sprint, B crouch, RT fire, LT aim, X reload, Y switch weapon, and D-pad for practice actions.

Local validation confirmed GameInput 3.5.270.0 initialized and registered gamepad connection callbacks. Simulated physical-key input passed movement, look, ADS, saved-position reset, and menu navigation. No physical controller was connected during verification. The user's controller model/connection is still unspecified; generic HID devices that Steam translates into gamepad input may need a device-specific mapping after identification. A Steam-game result alone does not verify native GameInput support for that device.

## Controller look direction

Controls includes **Invert controller horizontal** and **Invert controller vertical**. Both default to Off, save independently in the local profile, and apply only to controller look. With both Off, right stick right turns right and pushing it up looks up. Each toggle reverses only its named axis, including while aiming. Mouse look and movement are unchanged.

The player controller reads MouseX/MouseY displacement and Gamepad_RightX/Gamepad_RightY held axes before legacy/Enhanced Input modifiers. Character ApplyLookInput combines both once per UpdateRotation; controller dead zone, sensitivity and independent inversion are applied there. Mouse displacement is consumed once, while a held stick integrates over time. WASD and left-stick movement remain Enhanced Input actions.

GameOnly mode with permanent capture including the first mouse-down is applied at startup and after closing the pause menu. Cursor/click flags are cleared before restoring capture. Opening the menu or losing focus flushes pending mouse and held stick state, so input does not accumulate into a surprise turn when play resumes.

## Camos

The Camos tab selects a weapon; click Original, Woodland, Desert, Red Tiger, or Arctic, or select a row with arrows/D-pad and press Enter/A. The active camo is marked Equipped. Each weapon remembers its own finish across resets, switches, map travel, and restarts. See docs/weapon-appearance.md for the model-replacement foundation and remaining art/progression work.

## Weapon hands

The animated HandGrip_R position is aligned with the weapon each frame after pose evaluation. The arms share weapon ADS, recoil, and reload transforms. Reload keeps the idle alignment reference so free-hand animation is retained. Dedicated masked material copies in /Game/Crosshair/Player/Arms hide the full mannequin's torso/head/legs using reference-pose vertex positions; original mannequin assets/materials are unchanged. The material passes reference positions through a vertex interpolator before its pixel-stage opacity mask.

Scripts/create_first_person_arm_materials.py creates/configures these dedicated materials through Unreal APIs. Scripts/repair_nuketown_spawn.py moves only the playable Nuketown PlayerStart; setup_nuketown.py uses the same position for a fresh import.

## Local verification (2026-10-01)

- Project_CrosshairEditor Win64 Development: build succeeded.
- Crosshair automation suite: all five tests passed.
- -game -CrosshairSmoke -CrosshairPolishSmoke -NullRHI: CROSSHAIR_POLISH_SMOKE_OK. Verified controller stick movement/look, Start/bumper/D-pad menus, sensitivity adjustment, mouse category/save-button callbacks, three elevated resets preserving view direction, D-pad reset, trigger ADS, and aligned animated grip.
- -game -CrosshairSmoke -CrosshairQuitSmoke -NullRHI: normal menu quit, exit 0, after WASD/damage/weapon-menu regression checks.
- -game -CrosshairSmoke -CrosshairMapSmoke -CrosshairMapVisual -RenderOffscreen: CROSSHAIR_MAP_SMOKE_OK. Verified central spawn, ground, walking, firing, target placement, reset, settings persistence, and map/layout isolation.
- -game -CrosshairSmoke -CrosshairVisual -UnattendedInput -RenderOffscreen: CROSSHAIR_VISUAL_OK. Reviewed final hip/scope/iron-sight/crouch/menu screenshots. Visual tests wait for shaders before capture.
- Rendered tests used 1280x720 and t.MaxFPS 60. Logs/screenshots are generated under Saved. No packaged build or physical wireless hot-plug test was performed.

## Follow-up verification (2026-10-01)

Local Editor Development build, all six Crosshair automation tests, -CrosshairFollowupSmoke, -CrosshairPolishSmoke, and the final -CrosshairFollowupVisual rendered run passed. The grass repair persisted across save/reload and all four types were nonblocking at runtime with solid ground. Both controller axes passed positive/negative physical-key injection under all four inversion combinations. Finish material, disk persistence, reset/switch/map travel, original restoration, and authored-model presentation were verified. Final screenshots show both starter camos, Weapons tab, and all eight Controls rows. Physical device, unlock progression, realistic replacement artwork, packaging, and full replay playback remain unverified or deferred as described above.

## Mouse/controller repair verification (2026-10-01)

After the reported mouse/controller regression, look handling moved to independent native axis input in the player controller. Local build, six automation tests, expanded follow-up headless/rendered integration, polish regression, and keyboard/weapon quit regression passed. Tests cover stale legacy inversion, mouse/stick composition, menu clearing, and capture restoration. Final Camos tab screenshot shows direct choices and Equipped status. Physical controller direction and real-device capture still require confirmation with the user.

## Controller direction calibration and model update (2026-10-01)

If your controller still looks in the opposite direction with inversion Off, open Controls and activate **Calibrate controller direction**. Push the right stick RIGHT, release it to center, push it UP, then release it again. The row shows the current instruction. Completing both directions saves the hardware correction and sets both optional inversion toggles Off. Closing the menu, changing tabs, losing focus, or activating the calibration row again cancels an incomplete calibration without changing the saved correction. Recalibrate when switching to a device/driver with a different axis convention.

Calibration corrects each device axis before the radial dead zone, sensitivity and optional user inversion. Mouse displacement is independent. Defaults remain standard right/up with both inversion switches Off. The calibration is local-profile-wide, not a per-device-ID catalog.

The actual user's saved horizontal and vertical flags were read as Off during validation, and Windows' targeted device inventory reported no matching connected controller. Simulated standard and reversed hardware axes passed the actual player-controller/camera path, calibration persistence/cancellation and independent mouse checks. Physical-controller confirmation remains outstanding; no device-specific root cause is claimed.

The Camos tab now applies realistic layered coatings to three distinct authored models; see docs/weapon-appearance.md for sources, regeneration and material-slot details.

## Mantling and jump forgiveness (2026-10-02)

Press Space / A while facing a reachable ledge or a broken window. Traversal checks the full capsule path and landing clearance, automatically crouches through sufficiently large low openings, and stands up afterwards when space permits. A blocked path cancels safely. Reset, opening the menu and input focus loss cancel active mantling. Glass shatters when shot; that bullet continues through the pane. Thin cover supports reduced-damage wallbangs; thick cover still stops shots. Resetting an attempt restores the glass.

Ordinary jump, sprint and crouch remain available. Jump has 100ms of coyote time after walking off an edge and a 120ms landing buffer while the button stays pressed. See [traversal and target setup](traversal-and-targets.md) for reusable map setup, tuning and local verification. Additional movement mechanics and cosmetic unlock progression remain in [the backlog](backlog.md).

## Hit feedback and wallbangs (2026-10-02)

Head hits show a larger gold marker and HEADSHOT text; body/limb hits show the ordinary white marker. Penetrated hits add WALLBANG text. The HUD now uses compact session/ammo/help panels, larger type and clearer menu rows; ammo remains visible when scoped. Three authored practice targets are upright and face the player. All 82 decorative Nuketown flower meshes have no collision, preserving the bed/ground and source assets.

Wallbangs allow up to two vertical thin cover surfaces and 40cm total thickness, retaining 75% damage per layer. Glass consumes neither budget nor damage. See [hit feedback and wallbang tuning](hit-feedback-and-wallbangs.md).

## Lethal throwables (2026-10-02)

Hold G / RB to prepare the selected lethal; release to throw. Hold a frag to cook its three-second fuse. F / LB cycles Frag grenade and Tomahawk / battle axe during play. Choose **Lethal** in the Practice tab to save your selection. Bumpers still change tabs while the menu is open. The HUD shows the selected type, supply, and remaining fuse while cooking.

Each attempt has two shared lethal charges, independent of firearm ammo. Reset restores supply and removes thrown items. Frags bounce and deal distance-based blast damage; solid cover blocks the blast. Tomahawks spin and damage targets on direct impact, then stick. Both break shootable glass. Successful lethal target hits use the existing trickshot recording and replay flow. See [lethal setup and tuning](lethal-throwables.md).

## Home, classes, map imports and sandbox (2026-10-05)

Home now offers Play, Weapon classes, Maps / Import and Settings. Five saved classes choose a primary, a distinct secondary, and a lethal. Classes is also available in the pause menu. Equip this class applies the selection; Play uses the active class. Number-row 1/2 selects a slot; wheel, Q and Y / Triangle switches between the two chosen guns.

Controller default yaw/pitch are 720/540 degrees per second, with higher adjustable limits of 2160/1440. Old default speeds migrate once while custom speeds remain. Left-stick click latches sprint while moving. Settings > Controls > Sandbox target editing enables dummy placement/removal/clear controls; it ships Off and is also accessible in Targets. Mouse wheel navigates long menus.

Maps / Import accepts local OBJ geometry or a map.json package with scale/spawn and one optional PNG/JPG atlas. Imports keep a local copy, create collision and participate in replay playback. See [home, classes and map import](home-classes-and-map-import.md) for steps, supported formats, limits and implementation.


## Startup preparation (2026-10-20)

Launch now displays PREPARING GAME while map dependencies, equipment, shaders and graphics pipelines warm up. Play and map switching unlock after completion; the asset cache persists across map changes. See [startup preparation](startup-preparation.md) for behavior, local verification and remaining map/streaming costs.


## Grid practice map (2026-10-20)

Maps now offers Testing Map, Nuketown, Grid and Space Station, followed by local imports. Choose Grid and press Enter / A. The Maps tab credits PIPO with source and CC BY 4.0 links. See [Grid integration and attribution](grid-map.md).

## Offline matches and LAN (2026-10-21)

Main menu > Offline match vs bots, or Escape / Start > Offline Match, starts Free-for-all or Team Deathmatch against bots on Nuketown, Grid or Space Station (not the Testing map or imports). Every kill you land is saved to Replays with a label (mid-air, 360, no-scope, wallbang, headshot, long shot). In a match, hold Tab / Back (View) for the scoreboard; Escape / Start pauses an offline match and offers Leave match. Practice keys (P, K, T and target editing) do nothing in matches. Same-network LAN hosting and joining are on the LAN tab. See [offline matches and LAN](offline-match-and-lan.md).

## Sprint, slide, prone and dive (2026-11-09)

| Action | Keyboard | Controller | Needs |
| --- | --- | --- | --- |
| Sprint | Hold Left Shift | Click left stick | Moving within 60 degrees of where you look |
| Slide | C | B | Sprinting |
| Lie down / get up | Left Ctrl | Click right stick | On the ground, not sprinting |
| Dive | Left Ctrl | Click right stick | Sprinting |

- **Sprint** builds to full speed over 0.25 s, adds a small field-of-view kick and head bob, and swings the gun low. It no longer works backwards or sideways, and it stops at once when you aim or fire. Bots are exempt from the direction limit.
- **Slide** is feet first like a baseball slide: up to 950 cm/s, easing down over 0.85 s, then you pop back up to standing (or as soon as there is headroom). Jump during a slide to stand and jump straight out of it.
- **Dive** is head first, launching you forward and slightly upward, then landing you in a crawl. You can shoot during a dive.
- **Prone** crawls at 110 cm/s. Left Ctrl gets up if there is room, or comes up to a crouch if there is only room for that. C comes up to a crouch; Jump also gets up. Resetting an attempt or dying always stands you back up.

### Hit boxes

Two things change with each stance. Both apply on every machine, and in replays and killcams:

- **Movement capsule** (half-height): standing 96, crouch 58, slide 44, dive 42, prone 34.
- **Shootable body**: shots hit the physics bodies that follow the third-person skeleton, so `UCrosshairLocomotionAnimInstance` poses the skeleton for each stance, with a code-driven animation for the dive, the slide and a knee-by-knee crawl (`CrosshairLocomotion::LayFor`). A shot at standing chest height passes over a prone or sliding soldier, and one along the floor still hits a prone one.

A prone body is longer than the capsule, so its head and feet slide away from nearby walls instead of poking through them.

Tuning is on `UCrosshairStanceComponent` (speeds and durations) and `CrosshairLocomotion::LayFor` (body layout). Verify with `-game -CrosshairSmoke -CrosshairMovementSmoke -NullRHI`.

## Weapon classes (2026-11-09)

- **Primary:** sniper, assault rifle or SMG. **Secondary:** SMG or the new pistol, and never the same gun twice, so a sniper and AR can no longer be carried together.
- Saved classes that break the rule are repaired on load, keeping the primary. Bots follow the same rule, and the host enforces it for joined LAN players (`CrosshairLoadoutRules`, applied in `ApplyLoadout`).
- **Pistol:** semi-automatic, 12 rounds. 30 damage to 12 m falling to 20 at 30 m, so four body shots up close. To regenerate it: `CROSSHAIR_WEAPON_MODELS=Pistol` with `Scripts/create_weapon_models.py`, then `Scripts/create_weapon_finishes.py`.

## Weapon models and Gunsmith (2026-11-30)

- Classes: Left / Right on **Primary** steps through every primary model (Intervention, DSR-50, M4A1, AK-47, MP5, UMP45); **Secondary** steps through the SMG and pistol models (MP5, UMP45, M9, Desert Eagle).
- **Primary attachments** / **Secondary attachments** open the Gunsmith. Left / Right changes a slot; up to three slots can differ from standard. **Editing** switches between the primary and the secondary, **Reset attachments** clears them, and Escape / B returns to the class.
- Aiming with a red dot shows the dot; a full scope on an AR or SMG shows the scope view. See [weapons and Gunsmith](weapons-and-gunsmith.md).
