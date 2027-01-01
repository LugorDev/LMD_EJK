# LugormodJK terminal dialogues

Install the matching client update over an existing LugormodJK installation with the game closed. On the server, back up the old module, replace lugormod/jampgamex86.dll while the 32-bit Windows server is stopped and restart it. Keep the existing engine and map files.

Use an lmd_terminal as usual. The server checks each player's dialogue capability separately. Players with an older client keep the original screen or console instructions and /interact commands, or the interactive menu for spawnflag 4. An updated client on an older server also keeps the original interface.

Click an option or press 1 through 6. The wheel or arrow keys move the highlight and Enter or Space selects. Page Up and Page Down navigate long messages. Escape, right-click or Close cancels.

Existing cmd through cmd6 labels map to target through target6. The terminal still fires its activation target and globaltarget. The dialogue uses crosshairtext as its title if supplied and message as its body. The client presents all choices together, including on terminals with legacy typing delays. Spawnflag 4 retains the server's movement lock. Keep labels short since long options are shortened to fit one row.

Each use creates a single-use session. The server checks eligibility again on selection. A session closes after 90 seconds, movement beyond 64 units from the activation point, death, a character change, or removal or replacement of the terminal.
