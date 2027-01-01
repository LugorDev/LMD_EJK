# LugormodJK player menu

Install the update for your architecture over an existing LugormodJK installation with the game closed. Back up the matching files first. These changes use the existing Lugormod menu protocol. Skill costs and quest updates depend on the connected server.

Open Esc > Lugormod or type /lmdmenu. Esc, right-click or Back returns to the previous level. Resume closes the menu.

- **Skills** opens your previous branch for this character. All skills goes to the root. When the server supplies costs, review the level, cost and remaining points before pressing Confirm. Full text shows the original description on supported detail pages.
- **Inventory** remembers one page per character. Quest items are marked Q in the same list. Open an item for its description. Use item sends a request immediately. Offer in trade fills the item number in a draft. Verify that the item still occupies the same slot before sending. Quest items have a Journal shortcut.
- **Journal** lists available, active, claimable and completed quests. Open one to see the objectives and reward. Track one active quest. Characters has a shortcut to its details. A pending action can be canceled before it goes to the server. Returning to the list also cancels it.
- **Messages** and **Trading** have a searchable player picker. Type a name or slot and click the player to return to the draft. Check the recipient, amount and item before sending. Trade permissions and final approval are enforced by the server.
- **Statistics** shows kill/death ratio, duel win rate and accuracy when the server supplies the underlying counts.

Navigation is stored in memory for the current client session. The client requests fresh data on return. Quest pins can reappear when you reopen the Journal after changing characters.

## Local usability build

- **Special skills** opens details without casting. Read the type, effect and cost, then use Back to return to the same page. Prices and ownership come from the server. Descriptions match the Lugormod v4 catalogue.
- **Trading** opens a draft. Choose a player, enter credits and optionally use Choose item. Scroll or page through general items. Back keeps the draft. Select an item, check the recipient and confirm Send offer. Check the server's item description before accepting. A matching server rejects a newly drafted offer if the selected item has moved out of its slot. Older servers still receive the ordinary item index.
- **Manage faction** loads your memberships. Select one to view your rank and permissions on updated servers. Members, Ranks and News open reports. Click a roster row to prepare a rank change. Check the account and rank before confirming. Type a faction name to respond to an invitation.
- **Settings** explains each choice on hover. A server timeout means the result is unknown. Check the current state before repeating an action.

## Builder shortcuts

- Click an object or use Properties to select an entity by number. Space cycles overlapping models. Grab a selection, click a valid preview to pin it, then Apply move. Esc cancels an uncommitted preview. Undo key affects individual property edits. Set history handles grouped edits and wiring.
- Use Create > NPCs > Browse to filter spawners by NPC type or weapon. Choose a row to inspect the model. Check floor clearance before placing.
- Use Tools > Configure > Preview on a terminal to compare the prompt, six labels and target names. Select a row to edit it. Placeholder text appears as entered. No command fires during preview.
- When a stamped model or brush is confirmed, Edit last selects the returned entity. If the reply is missing, check the map before placing again.
- Shaders includes texture declarations from shader scripts and loose image paths. Browser limits include 16384 collected paths per index, 512 KiB per shader script and 32 MiB of script data per scan. Some filesystems return only 4095 names for an extension. Partial results are flagged. Favorites and save controls are hidden for now.
