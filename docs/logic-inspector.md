# LugormodJK World Inspector and Logic

## Install

Close the client and back up your installation. Merge the matching Windows x64 or x86 update into an existing LugormodJK GameData installation. Keep your other assets and renderers. For a current installation with builder support, replacing the matching lmdclient PK3 is sufficient.

Server operators should back up the map entities and game DLL, stop the 32-bit Windows server, replace GameData/lugormod/jampgamex86.dll with the accompanying build and restart. Keep your existing engine. The client cannot enable new server operations on older servers. Building requires SpawnString permission.

## Find and preview

1. Open /builder. Point at stacked props and press Space repeatedly. Shift + Space steps backward. The ray stops at world geometry and uses model bounds for props. Click a gold T or the open space inside a trigger outline to inspect it. A + marks other hidden entities. Press V to cycle all markers, off and triggers only. The server lists up to 32 nearby objects within 2048 units. Choose Tools > Map > Nearby for a broader search.
2. Open Nearby. Pick the type and radius, or choose Map for every distance. Search by class, model path, target name or entity number. Select Mine or Unknown and then Search. To filter by a specific builder, type @ followed by the account number shown on a result. An @ID search keeps the current text filter. Clear resets both searches.
3. New /place objects, prefab stamps and generated switches record the placing account in lmd_builder. Older entities with no attribution show a question mark. This is editable map metadata and grants no permissions.
4. Choose Tools > Edit > Live, or Configure > Live inspector. Scroll Fields, select a property and type to replace its value. Use X, Y and Z with the step buttons for vectors. Shift multiplies the step by ten. Reset field restores the original value.
5. Transform gives quick movement, rotation and supported MD3 scale controls. Preview local models, explicit bounds, direction, radius, lights, messages and movement vectors. Review in Configure shows pending edits before Apply. Draft previews do not change collision or run server scripts. Long or reserved fields and classes unsafe to respawn may require Keys or manual map editing.

## Add an actor

Choose Create > Lugormod > lmd_actor. Browse Model first, then Browse Skin for that model. Type to filter the installed files or enter the values directly in Keys. The server and other players need the corresponding assets.

## Follow a chain

Select a terminal and press O or click Logic. Prev and Next explore the connected component in windows of up to 12 nodes. The current root and pin stay visible. Click Go on an off-page output with one destination to follow it and pin its sender. Click a node header and Pin node to carry it across pages. Clear Entity ID and click Pin to unpin.

Drag headers to move nodes, drag the background to pan and use the wheel to zoom around the cursor. F fits the current page. Click the percentage to reset to 100%. Choose + New node or press N, choose a class, then Position and Place. The graph reopens with the new entity selected. To wire it, choose an output, an input and Connect. Save layout stores coordinates locally under builder/ for this map and ordered node set, plus the page and pin for the current root. Arrange resets the view. Save again to keep that arrangement.

## Connect or disconnect

1. Drag a terminal command to In, or click the output then the input. On use and Any command have separate sockets. Pass and Fail are the player check's target and target2 outputs.
2. In calls the receiver normally. Enable and Disable insert a native target_activate or target_deactivate logical entity, respectively. They change active state without invoking the receiver. They require Place and DelEnt as well as SpawnString. The switch is visible in the graph and can be reused. A later disconnect preserves the receiving entity, including a generated switch. Undo the original edit to remove the switch along with that connection.
3. Review the destination and choose Connect or Replace connection. The server can name a supported unnamed destination. Shared destination names need manual review. Stale writes require Refresh.
4. Disconnect removes the output key, including every route sharing the output. Group history covers five changes. Use Wiring for shared links and Keys for other properties. The graph displays up to eight output sockets per node.

## Trace and check

Press Watch, trigger the chain with a second player and open Log. To test it yourself, press Watch and then Play test. Trigger the entity within 90 seconds, return with /builder followed by the entity number, and open Logic > Log. Starting a new watch clears the previous log. Use the wheel for older entries and click to close. Stop Live ends the watch. The client renews the watch while the graph stays active. Reloading the graph or changing pages ends the subscription. Without renewal the server stops after 90 seconds.

Watch follows the indexed component across pages. The log shows the latest 64 events, including dispatched uses, missing targets, inactive receivers, missing handlers, self-links and state changes. A dispatch means the server called the handler. Class-specific checks inside that handler may still reject an action. The server batches 12 events per 125 milliseconds with a 64-event queue and reports overflow.

Map > Check scans the map for missing targets, self-links, cycles, potential NPC obstructions and suspect brushes. It reports links inside cyclic components, including those outside the visible graph. The graph marks visible loops in red. A new connection that would complete a known loop is rejected. Static checks use recognized target fields and cannot predict arbitrary scripts or dynamic target names.
