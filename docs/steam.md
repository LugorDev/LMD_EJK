# Steam on Windows

Start Steam before launching LugormodJK. Direct launches supply Jedi Academy
App ID 6020 during Steam initialization if the launcher did not set it.
Version 1.0.4 and earlier require steam_appid.txt containing 6020 in
GameData for direct launches. Use the matching Valve runtime.

| Executable | Library |
| --- | --- |
| lugormodjk.x86.exe | steam_api.dll |
| lugormodjk.x86_64.exe | steam_api64.dll |

The client runs without these files. Set `/com_steamIntegration 0` and
restart to disable Steam. Use `/com_steamRichPresence 0` to clear the
activity status without disabling Steam. Both settings default to 1.
Discord has separate controls. Steam receives generic activity labels
without the server address, hostname or password.

The console reports initialization and whether the Friends interface
is available. With `/developer 1`, a successful status change prints
`Steam: status updated to ...`. The client sets the legacy Steam
`status` key. Visibility in the friends list depends on the game's
[Steam presence configuration](https://partner.steamgames.com/doc/api/ISteamFriends#SetRichPresence).

## Local packaging

Keep the runtime files outside the source tree. With both DLLs and the
App ID file in one directory, run the following from the repository root
for each Windows player archive. The script checks the signature, machine
type and App ID before adding the matching files to a new ZIP.

```powershell
./scripts/steam/package.ps1 -PlayerZip ./LugormodJK-windows-x86_64.zip -RuntimeDirectory C:\SteamRuntime -OutputZip ./LugormodJK-Steam-x86_64.zip
```

The regular public release and updater workflows do not include these
user-supplied files. A player with a Steam-enabled build can keep using
the same files across updates.
