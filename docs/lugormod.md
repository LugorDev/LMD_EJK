# Lugormod client support

The native EJK client and cgame recognize Lugormod, the colored v3 gamename
and Lugormod X. The gameplay port draws on taysta/TaystJK at 3f9f0097a
(lugormod-prediction) and LugorDev/Lugormod-v3 at 50f42520c (develop).
Keep the engine executable and the cgame package together when installing.

- cg_drawProfession 1 shows profession and level in the upper-right HUD.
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
