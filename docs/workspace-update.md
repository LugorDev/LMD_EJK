# LugormodJK workspace

[World Inspector and Logic](logic-inspector.md)

## Install

Close the client and back up your installation. Merge the matching x64 or x86 update's GameData into an existing LugormodJK installation. Keep your renderers, Steam files and other assets.

For server operators, back up your map entities and game DLL. Stop the 32-bit Windows server, replace GameData/lugormod/jampgamex86.dll with the accompanying server build and restart. Keep your existing engine. The client ZIP contains only client updates. Existing building permissions still apply. Older servers support the legacy single-key workflow.

## First five minutes

Open the Lugormod menu from Esc or type /builder. In the builder, press I or click Tools. Use WASD to move while the world has focus.

1. Open Map and choose Nearby. Click a row to select an entity, including invisible triggers or logic, within 2,048 units. Use Prev and Next for more results. You can also start with /builder 40 to inspect entity 40.
2. In Edit, click Configure or Spawnflags. Review changes and apply. Use Keys for custom fields or single edits on entities that cannot safely be respawned together. Bounds shows the server's enclosing box. Preview door travel estimates movement.
3. In Snap, measure two points, align to the floor, match another object's rotation or snap an anchor to a point. Review placement before applying. Bounds and ghosts are guides. They cannot guarantee the exact playable collision shape.
4. In Set, click Add on each selected object. Adjust X, Y, Z and yaw, choose a pivot or Pick spot. Move set changes the originals. Stamp set creates copies. Check the preview and click again to confirm. Flip X and Flip Y reflect placement and yaw, leaving each mesh intact.
5. The Set panel's Undo and Redo cover five grouped changes including multi-field edits and wiring. The top bar covers single-key edits on the current selection. If somebody edits an object in your set, reload it and reselect before retrying.

## Connections and checks

Select the receiving object, choose Set destination, click the object that should activate it and review the link before Apply. An unnamed supported receiver gets its name on commit. Map > Wiring follows incoming and outgoing connections. Shared names can be intentional. Map > Team shows recent selections and actions for two minutes.

Map > Check scans editable entities for missing runtime targets, direct self-links, suspect inline func_static brushes and likely blocked NPC spawns. Click a warning to inspect it. The clearance test uses a standard humanoid box. Some spawners disappear after firing. Scripts can create targets later. The scan does not simulate scripts, detect longer cycles or verify all assets. It never changes entities.

## Reusing work

A set or an entire stamp operation can contain up to 12 objects. The server allows repeatable classes such as props, triggers and doors. Stamping requires place and delent permissions. Each copy gets separate internal target names. Use three numbered slots to save layouts. Portable layouts persist on the server under the account's builder data directory. Guest layouts and sets containing inline brush references last for the current session on this map. Load a slot, position it and stamp it. Saving a layout does not save the map.

Browse MD3 models and shaders through Gallery or Recent. Save brush favorites by source map and local number. The corresponding source must be loaded.

## Player menu

Use Skills to review branch progress and upgrade costs, Inventory to inspect items and open Trade or Journal, and a player profile to message, trade or start a faction action. Check both offers before approving a trade. Settings includes tracked goal placement, timer position and quest HUD visibility.
