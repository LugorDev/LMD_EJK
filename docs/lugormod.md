# Lugormod client support

[World Inspector and Logic](logic-inspector.md)

[Player menu guide](player-update.md)

[Builder workspace and player menu guide](workspace-update.md)

The native EJK client and cgame recognize Lugormod, the colored v3 gamename
and Lugormod X. The gameplay port draws on taysta/TaystJK at 3f9f0097a
(lugormod-prediction) and LugorDev/Lugormod-v3 at 50f42520c (develop).
Keep the engine executable and the cgame package together when installing.

- Force Sight and binoculars highlight pickups and marked stash entities.
- /help forwards to the server on Lugormod.
- Prediction includes scale, bounds, extended jumps, grip, grapple, emotes,
  jetpacks, kicks, saber styles, jump pads, pickups and weapon costs.
  Hook attachment is estimated from client traces because the server does
  not transmit the hook point.

## Snapshot compatibility

The normal GetSnapshot import and legacy VM syscall still carry 256 entities.
The new native GetSnapshotExtended import carries 512. The client advertises
lmdSnaps=512 in userinfo when a Lugormod cgame uses this import. A matching
LugorDev/OpenJK dedicated server can then send up to 512 visible entities
per snapshot. The first snapshot can still have 256. Message size, protocol,
server game DLL and the total map entity limit are unchanged.

Use cl_shownet 2 temporarily to see how many entities reached cgame. A line
with 512/512 indicates a full extended snapshot. The server may fall back to
256 if a large entity update cannot fit in a message.

## Verification

Run the standalone checks from the repository root.

    cmake -S tests/lugormod -B build/test-lugormod
    cmake --build build/test-lugormod --config Release
    ctest --test-dir build/test-lugormod -C Release --output-on-failure

For a live check, put more than 512 visible non-solid models in the same
visibility area as a fixed spawn on an isolated test server. Connect with
the paired binaries, then repeat with a pre-extension cgame. Expect 512 and
256 respectively. Check movement, scaled models, Force Sight and the HUD
with a logged-in character as a separate gameplay test.

## Player menu

On a compatible server, press **Esc** and choose **Lugormod** between
Profile and Controls. When Voice Chat or Add Bot uses that slot, look
immediately below the Profile slot. You can also use /lmdmenu or open a
specific page with /lmdmenu Settings or /lmdmenu Achievements.

The menu opens directly to Characters with the sidebar on the left.
Click a group heading to expand or collapse it. In the sidebar only one
group opens at a time. **Entity Modding** groups the brush browser,
entity editor, inspection tools, map entities, models, shaders and
favorites. Some tools require server permissions.

Under **Character / Skills**, select a skill and click **Raise skill** or
**Lower skill** twice to confirm. The same skill stays open while the server
updates the level, costs and available points. Wait for the buttons to turn
gold and blue again before making another change.

Under **Character**, **Inventory** shows general items followed by quest
items marked Q. Use Prev, Next, the mouse wheel or Page Up and Page Down
to browse. Select an item to see its details. General items offer Use
and Trade. Quest items link to the Journal. IDs are the server's original
inventory numbers and can appear out of order.

Back, Esc and right-click step back one screen. Resume returns to gameplay.
Achievements and the brush browser remember the page you opened them from.
The /funcs shortcut opens Brush browser under Entity Modding. When opened
directly with /ach, closing the achievement book returns to the game.
Sign in and select a character to view account achievements.

In **Settings**, click **Pinned goals** to cycle cg_achievementTracker.
Hidden (0) keeps pinned goals in the book. Compact (1, default) shows
one goal. Expanded (2) shows up to three when space permits. The tracker
starts below the upper-right HUD and hides during menus and the scoreboard.

## 3D builder

Open **Esc / Lugormod / Entity Modding / Builder mode**, or type `/builder`.
Aim at an object first, click one in the map, or use `/builder 40` for a known
ID. The server must support the Lugormod editor and allow SpawnString.
Placing props and brushes also requires Place permission.

Use **WASD** to move while the mouse controls the editor. Hold Shift to
switch between running and walking. This requires the updated LugormodJK
executable and client package. Movement and noclip follow the server's rules.

For normal mouse look, choose **Walk** or press Tab. Use `/builder` to return
to the same selection. You can bind a spare key with `/bind F6 builder`
to switch between the two views. This replaces any existing F6 binding.

- **Move (M)**, **Rotate (R)** or **Scale (V)** selects a tool. Drag a colored
  handle or use the wheel. Left and right change the axis. Up and down step
  along it. Movement starts at 1 unit. Rotation starts at 1°. Click the step size to cycle through 1°, 5°,
  15°, 45° and 90°. N snaps the origin to the grid.
  Model props support uniform scaling. Existing brushes rotate about their
  original pivot, which may be away from the visible center.
- **Grab (G)** follows the surface under the mouse. Press F to switch to free
  placement, adjust distance with the wheel and click to pin the preview.
  Press F again while grabbing to return to surface snapping.
  Use **Apply** or Enter to commit one property change. The gold outline is a
  local preview. Collision stays at the server position until the change lands.
  Esc or right-click cancels a preview. Use **Done** to return to the game.
- **Copy (C)** makes a stamp from a model prop or a loaded static brush.
  **MD3 (P)** opens the model search. Click a model and choose **Preview in
  builder**. **Brushes (B)** opens the brush browser. Select a loaded map,
  preview a brush and click **Grab**. An unloaded map is preview-only.
  Turn the wheel to rotate a stamp, click a surface, then **Place**. Repeat
  or press Esc to finish. For model stamps, toggle **Solid** or **Decor**.
  Copies preserve geometry without copying scripts, permissions or targets.
- **Keys (K)** opens the property editor for exact values or selection by ID.
  Use this for invisible logic entities. **Builder** returns to the 3D view.
- **Show lines** displays saved connections for the selection. **FROM**
  activates the selection and **TO** receives its signal. Hiding lines
  leaves the map unchanged.
- To make a button open a door, select the door and click **Set destination**
  (T). If it has no targetname, save a unique name in Keys and repeat.
  Select the button and click **Connect to #** (L). Review the direction
  at the top and the target change at the bottom. **Apply** replaces the
  button's target. All entities sharing that targetname can be activated.
  **Cancel** clears the preview and destination without undoing saved edits.
- **Undo** (Backspace) and **Redo** (Shift + Backspace) use server history for
  the selected entity. Changing selections can reset that history. To remove
  the last placement, use the server's `undoplace` action. Saving the map still
  follows the server's normal builder workflow.

### Create an entity

In the builder, press **E** or click **Create**. The first tab shown is
**Lugormod**. Select **All** to search every class by name. Scroll over the
list on the left to browse classes or over the right panel to browse keys.
Switching classes starts a new form. Back returns to the workspace.

1. Choose a class. Under **Keys**, click a value and type. Hover for help.
   Tab and Shift + Tab move between fields. Empty values use server defaults.
   Use **Custom key** and **Add** for extra properties. The X clears a value.
2. Select **Spawnflags** to toggle options and hover over each for its meaning.
   Scroll or use **Prev** and **Next** to browse the list. See the
   [reference for every class](lugormod-spawnflags.md). You can also type a
   combined value into the spawnflags key. For a model field, choose **Models**
   to browse MD3s or **Brushes** to pick a loaded brush. To connect the new
   entity to a destination, use **Set destination** before opening Create and
   click **Target #** in the form.
3. Choose **Position**. Move with WASD, point at a surface, scroll to offset
   from the surface and click to pin. Shift + wheel rotates a visible model
   preview. Entities without a model use a position marker.
4. Press Enter or click **Place**. Each new copy requires another pin and
   confirmation. **Edit fields** returns to the form. **Edit last** selects
   the new entity when the server reports its number. **Done** returns to
   the normal workspace.

For a solid crate, select **Misc** and search for `misc_model_breakable`.
Select the model key, click **Models**, search for `imp_mine/crate`, select
the crate and choose **Use model**. Enable flag 1 under **Flags**. Choose
**Position**, click the floor and press Enter.

The catalog comes from the Lugormod-v4 source at build time. It covers the
spawn table and item list. Plugin additions and server-specific keys can
differ. The server checks placement permissions and determines which classes
can spawn. Keep using your normal map save workflow.

### Guided setup

Press **E** in the builder, choose **All** and search for the class.
**Setup**, **Keys** and **Spawnflags** share the same values. Switch between
them before choosing **Position**.

- For **NPC_spawner**, cycle installed NPCs or clear the type with X and
  type a server NPC name. Leave Trigger name empty for an immediate spawn.
  The preview uses local definitions and the default skin. The server
  controls the actual loadout. Pin a clear floor spot, then choose **Place**.
  The box accounts for the feet below the origin. Red means blocked or too
  steep. Move the point or use the wheel to adjust the offset. Server-only
  types use standard bounds if no local definition matches.
- For **lmd_door**, **t2_door** and **lmd_mover**, set the model and
  speed or duration, pin the start, click **Path**, then click the end.
  Check the travel line and click **Place**. Movers use one segment and a
  return velocity. Configure activation through the trigger name.
- For **trigger_multiple**, **trigger_once**, **trigger_hurt**,
  **trigger_push** and **trigger_teleport**, use a size preset or pin the
  start and choose **Resize** to pick the opposite corner. Two points on
  level ground preserve the configured height.
- For **trigger_teleport**, enter an existing target or choose **Pick a new
  destination in 3D**. Pin the entrance, then the exit on clear floor.
  Click **Place** and wait for both server replies. If interrupted, check
  for an existing target_position before retrying.
- **lmd_playercheck** provides profession, level, credit and pass/fail
  settings. **lmd_terminal** supports six numbered choices. Fill each
  label and target in order, starting at 1.

## Browse models and shaders

Open **Entity Modding** and choose **Models** or **Shaders**. Each folder
shows its file count. Click a folder to expand or collapse it, or use
**Expand all** and **Collapse all**. Type to filter across folders.
Matching folders open automatically. Click a file to preview it or use
the arrow keys and Enter. Opening a favorite reveals its folder.

## Browse func_static models

Choose **Entity Modding / Brush browser** or use `/funcs` to open the same page. Older servers without the player menu still support local browsing with `/funcs`. The **Loaded** tab shows the current map and registered BSPs in load order. Each range includes hidden models and excludes the BSP's world model. Tab switches to **All Maps**, where you can preview local maps that have not been loaded. Use the normal `misc_bsp` workflow on the server to make them available for placement.

Type part of a map name to filter the list. Click a map or press Enter to inspect its brushes. The 3D preview appears in the menu and updates as you cycle through visible brushes. Choose **Grab** to start placing a loaded brush, or choose **Full view** to inspect it. Enter or a second click on the selected row also opens the full view. To jump directly to an original model, use `/funcs hoth2 86`.

- Scroll or click Prev and Next to cycle visible models. Page Up and Page Down jump 10 entries. Direct jumps skip hidden models and wrap at the end.
- Read **Original model** for the source BSP number and **Placement model** for the number used on this server. The preview also shows the original class and name when available, size and first drawable shader.
- Use Left and Right to turn the full preview in 1° steps. Grab or Enter brings the full-size brush into Builder mode if you have editor permissions. Click a surface to pin the brush, then choose Place.
- With placement permission alone, Grab uses the simpler placement controls. Move the mouse to position the brush, use Up and Down for depth and click to place.
- Right-click or Escape steps back through preview, details and the map list. Resume cancels the preview and returns to play.

Only the server can authorize placement. Use your normal save workflow. Preserve BSP load order when reloading saved layouts because the saved number depends on that order.

On t2_trip, hoth2 model `*86` becomes `*166` when hoth2 is the first import. Loading t2_rogue before hoth2 changes it to `*215`. Additional instances of the same imported BSP reuse its range. The browser does not import maps or change server or vanilla client limits. Lighting and curved surfaces are approximate. Complex previews are capped at 8192 triangles.

## Chat emojis

Chat emojis default to on. Use `/cg_chatBoxEmojis 0` to turn them off or `/listEmojis` to list the available codes.

Install a trusted emoji PK3 in `GameData/LugormodJK` and restart the game. Store PNG files directly under `gfx/emoji/` inside the archive. For example, `gfx/emoji/#wave.png` matches `#wave` in chat. The filename stem can use up to 49 bytes. The client lists up to 4096 files and displays up to 64 emojis per message, subject to the server's chat length limit.

## Force user weapon switching

TaystJK #226 and #230 preserve the Lugormod weapon mask in prediction.
On a test server with g_jediVmerc 1, join as a Force user with saber and melee.
Scroll down from saber, wait for the swap, then scroll up. Verify Melee and
Lightsaber in the HUD and that both stay selected after the server responds.
A server granting only a saber still controls the inventory.

Lugormod saber dimensions are scaled per blade from parsed data before
blade extension and lighting. The standalone tests cover size changes,
resetting scale, a partially extended blade and switching sabers.

## Holstered sabers on Lugormod

Open **Saber Profile** from the main menu or in game. In the **Holster**
section beside **Blade Color**, click or scroll over **Saber** or **Staff**
to cycle through the options. Use the normal **Apply** button to save them with your saber choices.
Applying converts the older closed-saber toggle to the equivalent mode
and clears that toggle.

Use `cg_lmdHolsteredSabers` to control when hilts are displayed.

- 0 disables Lugormod holsters.
- 1 (default) holsters a Jedi or Sith player's saber in melee if they own it.
- 2 also holsters an equipped saber once all blades have fully retracted.

Older configs with `cg_lmdHolsterClosedSaber 1` still enable the closed
appearance in mode 1. Set it to 0 for melee only. The local check uses
the weapon inventory. Other players depend on the updated server's
`userInt3` flag. The existing cp_pluginDisable bit 29 disables all holsters.
Set `cg_lmdStaffOnBack 1` for back placement or `cg_lmdStaffOnBack 0`
for the hip. The menu offers only Hip and Back. Until you apply a choice,
the default (-1) displays the position set by plugin bit 9. This only affects a
single staff on Lugormod. Dual hilts stay on the hips. Models without a
back attachment fall back to the hip. When a staff is drawn from the back,
LugormodJK uses the shoulder reach if the installed animation pack provides
it. Otherwise it keeps the standard draw.

## Lugormod on Windows

From the main menu choose **Lugormod**, or type `/lugormod` while disconnected.
The panel shows the current map and player count for play.lugormod.com.
It checks the server tracker every ten seconds while open.
A tracker outage leaves Join Server available.

All missing packs start selected when the panel opens. Untick individual packs or use
**Select All** and **Clear All**, then choose **Install selected**. Refresh keeps your choices. Click **Cancel download** to stop the queue and keep completed files.
**Refresh** checks the launcher catalog and scans the EternalJK folder beside
the client. An existing file with different contents is marked **Local copy**
and stays untouched. **Join Server** reloads newly installed PK3s before
connecting. Restart the game to reload menu graphics and other cached assets.
**Client update** runs the existing signed Windows updater.

The menu supports the five reviewed packs in `codemp/client/cl_lugormod.inl`.
The server cannot supply arbitrary paths or authorize new downloads. For a pack
revision, inspect the new PK3 and update the version, size, SHA-512 and menu
description in the next client release. The client fetches packs directly from
`https://lugormod.com/launcher/downloads/` and ignores catalog URLs.
The tracker is pt.dogi.us.

## HTTP pak downloads

LMD_EJK supports the TaystJK HTTP download protocol. When joining, the
client looks for `mvhttp` (a TCP port on the game server) or `mvhttpurl`
(an HTTP base URL) in that server's info reply. The existing download
dialog shows HTTP or UDP. `cl_allowDownload 1` enables downloads by default.
Keep `cl_downloadPrompt 1` for confirmation or set `cl_allowDownload 0`
to disable both transports.

For LugorDev OpenJK, put these settings in the server configuration before
the first map loads and make the HTTP port reachable over TCP.

```cfg
set sv_httpDownloads "1"
set sv_httpServerPort "18200"
set sv_allowDownload "1"
```

For an external mirror, set `sv_httpServerPort "http://example.org/paks/"`
instead. A referenced `lugormod/example.pk3` must then be served at
`http://example.org/paks/lugormod/example.pk3`. Use a direct HTTP 200
response with Content-Length. HTTPS, redirects and chunked responses are
unsupported. If HTTP fails, the client tries UDP for the rest of the
connection only when the server advertises `sv_allowDownload 1`.

Only accept files from servers you trust. The pak checksum is checked
against the game server's list. It does not authenticate the publisher.

### Windows integration test

Run `python tests/http-download/check.py --help` for arguments. Supply a
retail base directory, a Windows LMD_EJK player ZIP matching the client
architecture, the new client executable, a LugorDev OpenJK x86 dedicated
server executable and the x86 Lugormod game DLL. The test uses temporary
game directories and loopback ports 29487 through 29490. It covers the
built-in HTTP server, an external mirror, checksum failure, UDP fallback,
disconnect cleanup, disabled downloads and a UDP-only server.
