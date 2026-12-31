# Lugormod client support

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

## Browse func_static models

Open `/funcs` on a Lugormod server. The **Loaded** tab shows the current map and registered BSPs in load order. Each range includes hidden models and excludes the BSP's world model. Tab switches to **All Maps**, where you can preview local maps that have not been loaded. Use the normal `misc_bsp` workflow on the server to make them available for placement.

Type part of a map name to filter the list. Click a map or press Enter. To jump directly to an original model, use `/funcs hoth2 86`.

- Scroll or click Prev and Next to cycle visible models. Page Up and Page Down jump 12 entries. Direct jumps skip hidden models and wrap at the end.
- Read **Original model** for the source BSP number and **Placement model** for the number used on this server. The preview also shows the original class and name when available, size and first drawable shader.
- Use Left and Right to turn the brush in 15-degree steps. Grab or Enter switches to full size. Move the mouse to position the brush, use Up and Down for depth and scroll to change models.
- Left-click or press Enter again to place. Right-click goes back one screen. Escape cancels.

The client sends a normal `place func_static * origin,...,model,*N,angles,...` with the placement number. Only the server can authorize placement. Use your normal save workflow. Preserve BSP load order when reloading saved layouts because the saved number depends on that order.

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

With `cg_lmdHolsteredSabers 1` (default), Jedi and Sith display their
hilts when melee is equipped. Set `cg_lmdHolsterClosedSaber 1` to also
holster an equipped saber once all its blades have retracted. Its default
of 0 keeps a switched-off saber in hand. Both options are client-side.
Set `cg_lmdHolsteredSabers 0` to disable both displays. The existing
cp_pluginDisable bit 29 disables all holsters. Bit 9 moves a staff to the hip.
The local player uses the profession stat. Other players require a server
that sends the Jedi/Sith melee flag in entityState.userInt3.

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
description in the next client release. The primary host is nexilo.org with
lugormod.com as the fallback for a missing file. The tracker is pt.dogi.us.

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
