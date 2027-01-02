# Lugormod builder spawnflags

Open **Create**, select a class and click **Spawnflags**. Add the values for the options you want. Zero selects no optional bits. Some options conflict or require other properties.

This list follows the local Lugormod-v4 help tables and additional game code checks. Other server versions can differ. An empty section means no confirmed option was found.

## ammo_all

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## ammo_blaster

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## ammo_detpack

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## ammo_force

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## ammo_metallic_bolts

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## ammo_powercell

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## ammo_rockets

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## ammo_thermal

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## ammo_tripmine

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## control_point

- **1** The control point cannot be taken. Only valid if 'alliedTeam' is set to either 1 or 2 (red or blue)
- **2** Important control point. Takes longer to hack and reduces the rate the points count down more when controlled

## defender

No known spawnflags. Leave at 0 unless your server specifies a value.

## emplaced_eweb

- **1** Allow the gun to respawn after destruction.

## emplaced_gun

- **1** Allow the gun to respawn after destruction.

## func_bobbing

- **1** Bob along X instead of Z.
- **2** Bob along Y instead of Z.
- **16** Make it do damage when it hits any entity
- **64** Player can use it with the use button
- **128** must be used by a target_activate before it can be used

## func_breakable

- **1** can only be broken by being used
- **2** does damage on impact
- **4** won't reverse movement when hit an obstacle
- **8** can be broken by impact damage, like glass
- **16** only takes damage from sabers
- **32** only takes damage by a heavy weapon, like an emplaced gun or AT-ST gun.
- **64** Using it doesn't make it break, still can be destroyed by damage
- **128** Player can use it with the use button
- **2048** Suppress the break explosion effect. Chunks may still appear.

## func_button

- **64** Player can use it with the use button
- **128** must be used by a target_activate before it can be used

## func_door

- **1** Start open
- **2** Moves when push/pull is used on it
- **4** Crushes anything in it's path, instead of returning to it's position it came from
- **8** Stops at the end of it's movement and doesn't return unless used again
- **16** Starts locked with the shader animap at the first frame and inactive. Once used, the shader animap changes to the second frame and the door operates normally
- **64** Player can use it with the use button
- **128** must be used by a target_activate before it can be used

## func_glass

- **64** Player can use
- **128** Starts deactivated

## func_group

No known spawnflags. Leave at 0 unless your server specifies a value.

## func_pendulum

- **64** Player can use it with the use button
- **128** must be used by a target_activate before it can be used

## func_plat

- **64** Activate when used by the player.
- **128** Start deactivated.

## func_rotating

- **2** Show on Siege radar.
- **4** Moves on X-Axis
- **8** Moves on Y-Axis
- **16** Will hurt a player if blocked
- **32** Crush through blocked players when damage is set.
- **64** Can be used
- **128** Start deactivated

## func_static

- **1** Will be used when you Force-Push it
- **2** Will be used when you force-Pull it
- **4** Toggle the shader anim frame between 1 and 2 when used
- **8** Make it do damage when it's blocked
- **16** Make it do damage when it hits any entity
- **64** Player can use it with the use button
- **128** must be used by a target_activate before it can be used
- **2048** Broadcast this brush to all clients, even outside its visible area.

## func_timer

- **1** start on

## func_train

- **1** Start on
- **4** Disable train crush damage.
- **16** Damages anything in it's path
- **32** Crush through blocked players when damage is set.
- **64** Can be used
- **128** Starts deactivated

## func_usable

- **1** the wall will not be there
- **2** doesn't toggle on and off when used, just runs usescript and fires target
- **64** Can be used
- **128** Start deactivated

## func_wall

- **1** Start hidden and non-solid.
- **64** Player can use it with the use button
- **128** must be used by a target_activate before it can be used

## fx_rain

- **4** Enable heavy rain fog.

## fx_runner

- **1** effect will start in the off state
- **2** effect fires once and that's when it's used
- **4** does radius damage around effect

## fx_snow

No known spawnflags. Leave at 0 unless your server specifies a value.

## fx_spacedust

No known spawnflags. Leave at 0 unless your server specifies a value.

## gametype_item

No known spawnflags. Leave at 0 unless your server specifies a value.

## ghost_exit_blue

No known spawnflags. Leave at 0 unless your server specifies a value.

## ghost_exit_red

No known spawnflags. Leave at 0 unless your server specifies a value.

## info_camp

No known spawnflags. Leave at 0 unless your server specifies a value.

## info_jedimaster_start

No known spawnflags. Leave at 0 unless your server specifies a value.

## info_notnull

No known spawnflags. Leave at 0 unless your server specifies a value.

## info_null

No known spawnflags. Leave at 0 unless your server specifies a value.

## info_player_deathmatch

- **1** Initial: The first time the player enters the game (from connection or a team switch), they will spawn here.

## info_player_duel

No known spawnflags. Leave at 0 unless your server specifies a value.

## info_player_duel1

No known spawnflags. Leave at 0 unless your server specifies a value.

## info_player_duel2

No known spawnflags. Leave at 0 unless your server specifies a value.

## info_player_intermission

No known spawnflags. Leave at 0 unless your server specifies a value.

## info_player_intermission_blue

No known spawnflags. Leave at 0 unless your server specifies a value.

## info_player_intermission_red

No known spawnflags. Leave at 0 unless your server specifies a value.

## info_player_jail

No known spawnflags. Leave at 0 unless your server specifies a value.

## info_player_siegeteam1

No known spawnflags. Leave at 0 unless your server specifies a value.

## info_player_siegeteam2

No known spawnflags. Leave at 0 unless your server specifies a value.

## info_player_start

No known spawnflags. Leave at 0 unless your server specifies a value.

## info_player_start_blue

No known spawnflags. Leave at 0 unless your server specifies a value.

## info_player_start_red

No known spawnflags. Leave at 0 unless your server specifies a value.

## info_siege_decomplete

No known spawnflags. Leave at 0 unless your server specifies a value.

## info_siege_objective

- **8** start not displaying on radar, don't display until used

## info_siege_radaricon

No known spawnflags. Leave at 0 unless your server specifies a value.

## item_ammodisp

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## item_binoculars

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## item_bluecube

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## item_botroam

No known spawnflags. Leave at 0 unless your server specifies a value.

## item_cloak

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## item_eweb_holdable

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## item_force_boon

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## item_force_enlighten_dark

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## item_force_enlighten_light

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## item_healthdisp

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## item_jetpack

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## item_medpac

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## item_medpac_big

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## item_medpak_instant

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## item_redcube

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## item_seeker

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## item_sentry_gun

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## item_shield

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## item_shield_lrg_instant

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## item_shield_sm_instant

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## item_ysalimari

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## light

- **4** Start switched off.

## lmd_achievement

- **1** Check for an existing unlock instead of awarding progress. Does not apply to find or quest IDs.

## lmd_actor

- **1** Drop to floor.

## lmd_actor_modify

No known spawnflags. Leave at 0 unless your server specifies a value.

## lmd_body

No known spawnflags. Leave at 0 unless your server specifies a value.

## lmd_chance

No known spawnflags. Leave at 0 unless your server specifies a value.

## lmd_countcheck

- **128** Start inactive until activated.

## lmd_cskill_compare

No known spawnflags. Leave at 0 unless your server specifies a value.

## lmd_customskill

- **1** Direct set. Use this to override the value or set it to a string.

## lmd_door

- **1** Reverse open and close positions.
- **2** Activate by force push or pull.
- **4** Crush players when closing.
- **8** Toggle on/off: Stay open or closed until next used.
- **16** Start locked. Do not open or close until it is used once. If the shader has a second animation stage, it will show its second stage until unlocked.
- **64** Players can press the use key to trigger this.
- **128** Start disabled. Do not trigger until used by a target_activate.

## lmd_drop

- **1** Spawn the item at the player's position.
- **2** Player must use the item to pick it up rather than touching it.

## lmd_dropcr

- **1** Spawn the item at the player's position.
- **2** Player must use the item to pick it up rather than touching it.

## lmd_entitycheck

No known spawnflags. Leave at 0 unless your server specifies a value.

## lmd_equalcheck

No known spawnflags. Leave at 0 unless your server specifies a value.

## lmd_event

- **1** For DeathTarget and KillTarget, Both the attacker and target must be inside the trigger
- **2** DeathTarget is only called for a combat death (No suicides or untriggered entity damage).
- **512** Start inactive.

## lmd_flagplayer

No known spawnflags. Leave at 0 unless your server specifies a value.

## lmd_forcepower

- **1** For DeathTarget and KillTarget, Both the attacker and target must be inside the trigger
- **2** DeathTarget is only called for a combat death (No suicides or untriggered entity damage).
- **512** Start inactive.

## lmd_gate

- **1** Start off

## lmd_gravity

- **2** Change the gravity for the entire level.

## lmd_interact

- **1** Password mode. Do not show the player the commands or tell them when the command is invalid.

## lmd_iobject

No known spawnflags. Leave at 0 unless your server specifies a value.

## lmd_iterateplayers

- **128** Entity must be hit with a target_activate before it can be used.

## lmd_light

No known spawnflags. Leave at 0 unless your server specifies a value.

## lmd_mover

- **1** Make the model solid. Brush models use their own collision.

## lmd_playercheck

No known spawnflags. Leave at 0 unless your server specifies a value.

## lmd_playereffect

No known spawnflags. Leave at 0 unless your server specifies a value.

## lmd_property

No known spawnflags. Leave at 0 unless your server specifies a value.

## lmd_propertyterminal

- **1** If 'count' greater than zero, allow the renter to pay more money after the first payment to increase their time.

## lmd_pwterminal

No known spawnflags. Leave at 0 unless your server specifies a value.

## lmd_remap

- **1** Toggle the remap on and off when used.

## lmd_rentterminal

- **1** The rent will expire when the player dies.
- **2** Player will be able to pay more money after the initial payment to increase the rental time.
- **4** Warn the player when there are 30, 15, and 5 seconds left before the rent runs out.

## lmd_restrict

- **1** Players in this area will not take damage.
- **2** Players in this area will not be able to use forcepowers.
- **4** Players in this area will not be able to use their jetpack.
- **8** Players in this area will not be able to duel. Existing duels will be broken if a player enters it.
- **16** Players in this area will not be able to fire weapons. Players may still see the weapon fire animation.
- **32** Players in this area will not be able to use force jump.
- **128** Start disabled. Must be used by a target_activate to have any effect.
- **256** Allow Desann Stance.
- **512** Allow Tavion Stance.
- **1024** Disallow special saber moves.

## lmd_scale

No known spawnflags. Leave at 0 unless your server specifies a value.

## lmd_skillshop

No known spawnflags. Leave at 0 unless your server specifies a value.

## lmd_spawner

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.

## lmd_speed

- **2** Change the speed for the entire level.

## lmd_stashdepo

- **1** Deposit immediately without waiting.
- **2** Hide stash availability when used.

## lmd_stashspawnpoint

- **1** Send the spawn message to everyone.
- **2** Also show the spawn message on screen.
- **4** Send the pickup message to everyone.
- **8** Also show the pickup message on screen.
- **16** Send the drop message to everyone.
- **32** Also show the drop message on screen.
- **64** Send the deposit start message to everyone.
- **128** Also show the deposit start message on screen.
- **256** Send the deposit message to everyone.
- **512** Also show the deposit message on screen.
- **1024** Send the reset message to everyone.
- **2048** Also show the reset message on screen.
- **4096** Include the credit amount in messages.
- **8192** Bypass the zone stash count check.
- **16384** Start disabled until activated.
- **65536** Allow stashes to respawn here after a reset.

## lmd_stashzone

- **1** Start inactive.
- **2** Master zone. Apply the count limit to matching spawns outside the zone.

## lmd_terminal

- **1** Send the output to the player's screen.
- **2** Do not send the output to the player's console.
- **4** Freeze player and show interactive menu. Not combineable with spawnflags 1 and/or 2.

## lmd_timer

- **1** Stop the timer and record the run when all participants finish.
- **2** Show the run list in a terminal menu for the activator.

## lmd_toggle

No known spawnflags. Leave at 0 unless your server specifies a value.

## lmd_train

- **1** Start moving as soon as the map loads.
- **2** Toggle movemen when used.
- **4** Stop when blocked.
- **32** Keep moving when blocked, crush through the blocking player.
- **64** Usable by players.
- **128** Start disabled.

## lmd_trainer

No known spawnflags. Leave at 0 unless your server specifies a value.

## misc_ammo_floor_unit

- **1** Drop the ammo dispenser to the floor.

## misc_bsp

- **1** Load the BSP and its brushes without spawning its map entities.

## misc_camera

No known spawnflags. Leave at 0 unless your server specifies a value.

## misc_exploding_crate

- **2** Will cycle its animation
- **4** Bounding Box will be there even when destroyed
- **8** Doesn't display damage model when destroyed
- **16** No smoke when used
- **32** When used, will toggle to it's usemodel (model + '_u1.md3')... this does nothing if spawnflags 64 is not checked.
- **64** When used it will not break
- **128** Player can use it will use button
- **512** Starts deactivated
- **1024** Flag the model for portal rendering.
- **2048** Suppress the break explosion effect. Chunks may still appear.
- **4096** Use the model bounds as a touch trigger instead of solid collision.
- **8192** Payable button, use count and message keys

## misc_faller

No known spawnflags. Leave at 0 unless your server specifies a value.

## misc_G2model

No known spawnflags. Leave at 0 unless your server specifies a value.

## misc_holocron

No known spawnflags. Leave at 0 unless your server specifies a value.

## misc_maglock

No known spawnflags. Leave at 0 unless your server specifies a value.

## misc_model

No known spawnflags. Leave at 0 unless your server specifies a value.

## misc_model_ammo_power_converter

No known spawnflags. Leave at 0 unless your server specifies a value.

## misc_model_breakable

- **1** Makes the model solid. if maxs/mins are defined it will follow those
- **2** Will cycle its animation
- **4** Bounding Box will be there even when destroyed
- **8** Doesn't display damage model when destroyed
- **16** No smoke when used
- **32** When used, will toggle to it's usemodel (model + '_u1.md3')... this does nothing if spawnflags 64 is not checked.
- **64** When used it will not break
- **128** Player can use it will use button
- **512** Starts deactivated
- **1024** Flag the model for portal rendering.
- **2048** Suppress the break explosion effect. Chunks may still appear.
- **4096** Use the model bounds as a touch trigger instead of solid collision.
- **8192** Payable button, use count and message keys

## misc_model_health_power_converter

No known spawnflags. Leave at 0 unless your server specifies a value.

## misc_model_shield_power_converter

No known spawnflags. Leave at 0 unless your server specifies a value.

## misc_model_static

No known spawnflags. Leave at 0 unless your server specifies a value.

## misc_portal_camera

- **1** Rotate slowly.
- **2** Rotate quickly.
- **4** Disable camera swing.

## misc_portal_surface

No known spawnflags. Leave at 0 unless your server specifies a value.

## misc_security_panel

No known spawnflags. Leave at 0 unless your server specifies a value.

## misc_shield_floor_unit

- **1** Drop the shield dispenser to the floor.

## misc_siege_item

- **8** start not displaying on radar, don't display until used

## misc_skyportal

No known spawnflags. Leave at 0 unless your server specifies a value.

## misc_skyportal_orient

No known spawnflags. Leave at 0 unless your server specifies a value.

## misc_slotmachine

No known spawnflags. Leave at 0 unless your server specifies a value.

## misc_stuff

- **1** Makes the model solid. if maxs/mins are defined it will follow those
- **2** Will cycle its animation
- **4** Bounding Box will be there even when destroyed
- **8** Doesn't display damage model when destroyed
- **16** No smoke when used
- **32** When used, will toggle to it's usemodel (model + '_u1.md3')... this does nothing if spawnflags 64 is not checked.
- **64** When used it will not break
- **128** Player can use it will use button
- **512** Starts deactivated
- **1024** Flag the model for portal rendering.
- **2048** Suppress the break explosion effect. Chunks may still appear.
- **4096** Use the model bounds as a touch trigger instead of solid collision.
- **8192** Payable button, use count and message keys

## misc_teleporter_dest

No known spawnflags. Leave at 0 unless your server specifies a value.

## misc_turret

- **1** Start disabled.

## misc_turretG2

- **1** Turret will start off and toggle turning on and off when used, requires the entity to have a targetname
- **2** Turret will be upside-down (with foot part on floor)
- **4** will respawn after being killed (use count)
- **8** Big-ass, Boxy Death Star Turbo Laser version (yes this is a direct quote from ravensofts notes)
- **16** Turret will aim in front of the enemy, or lead the entity, increases chance to hit
- **32** Turret will appear on radar
- **64** Target Fighters (I Believe This Means Air Vehicles)
- **128** Target Ground Vehicles
- **256** Target Players Who Are Armed
- **512** If set, turret will only attack players who fit the profession/level/maxlevel keys (By default people on property list are not attacked)

## misc_weapon_shooter

- **1** fire the alt-fire of the chosen weapon
- **2** keep firing until used again (fires at intervals of 'wait')

## misc_weather_zone

No known spawnflags. Leave at 0 unless your server specifies a value.

## money_dispenser

No known spawnflags. Leave at 0 unless your server specifies a value.

## NPC_Alora

- **1** Dual sabers
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Bartender

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_BespinCop

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Colombian_EmplacedGunner

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Colombian_Rebel

- **1** Force user
- **2** Fencer
- **4** Acrobat
- **8** Boss
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Colombian_Soldier

- **1** Force user
- **2** Fencer
- **4** Acrobat
- **8** Boss
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Cultist

- **1** Random saber cultist. Resets other flags.
- **2** Grip
- **4** Lightning
- **8** Drain
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Cultist_Commando

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Cultist_Destroyer

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Cultist_Saber

- **1** Medium style
- **2** Strong style
- **8** Saber throw
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Cultist_Saber_Powers

- **1** Medium style
- **2** Strong style
- **8** Saber throw
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Desann

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Droid_ATST

- **1** AT-ST vehicle
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Droid_Gonk

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Droid_Interrogator

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Droid_Mark1

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Droid_Mark2

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Droid_Mouse

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Droid_Probe

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Droid_Protocol

- **1** Imperial protocol droid
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Droid_R2D2

- **1** Imperial R2-D2
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Droid_R5D2

- **1** Imperial R5-D2
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Droid_Remote

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Droid_Seeker

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Droid_Sentry

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Galak

- **1** Mech
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Gran

- **1** Shooter
- **2** Boxer
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_HazardTrooper

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Imperial

- **1** Officer
- **2** Commander
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_ImpWorker

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Jan

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Jawa

- **1** Armed Jawa
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Jedi

- **1** Jedi trainer
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Kyle

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Lando

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Luke

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Manuel_Vergara_RMG

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_MineMonster

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_MonMothma

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Monster_Claw

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Monster_Fish

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Monster_Flier2

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Monster_Glider

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Monster_Howler

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Monster_Lizard

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Monster_Murjj

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Monster_Rancor

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Monster_Swamp

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Monster_Wampa

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_MorganKatarn

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Noghri

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Prisoner

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Rebel

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Reborn

- **1** Force user
- **2** Fencer
- **4** Acrobat
- **8** Boss
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Reborn_New

- **1** Dual sabers
- **2** Staff
- **4** Second variant
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Reelo

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Rodian

- **1** Rodian 2
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Saboteur

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_ShadowTrooper

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Snowtrooper

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_spawner

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Stormtrooper

- **1** Officer
- **2** Commander
- **4** Alternate officer
- **8** Rocket trooper
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_StormtrooperOfficer

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_SwampTrooper

- **1** Swamp trooper 2
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Tavion

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Tavion_New

- **1** Scepter
- **2** Sith sword
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Tie_Pilot

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Trandoshan

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Tusken

- **1** Sniper
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Ugnaught

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Vehicle

- **1** die after certain amount of time of not having a pilot
- **2** Fighters: Don't drop until someone gets in it. this only works if it's never been used. ships in trigger_space will never drop when unoccupied
- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## NPC_Weequay

- **16** Drop toward the floor. Jedi AI can also use this bit for ambush behavior.
- **32** Cinematic mode. Disable default AI.
- **64** Start without solid collision.
- **128** Skip the NPC solid check at spawn. Can leave the NPC stuck.
- **2048** Shy. On targeted use, wait while player slot 0 is near or looking. Automatic spawns bypass this check.

## path_corner

- **1** Stop the train here until activated again.

## point_combat

No known spawnflags. Leave at 0 unless your server specifies a value.

## rail_lane

- **1** Starts deactivated

## rail_mover

- **128** Starts deactivated, is invisible until used

## rail_track

- **1** Starts deactivated

## random_spot

No known spawnflags. Leave at 0 unless your server specifies a value.

## ref_tag

No known spawnflags. Leave at 0 unless your server specifies a value.

## ref_tag_huge

No known spawnflags. Leave at 0 unless your server specifies a value.

## shooter_blaster

No known spawnflags. Leave at 0 unless your server specifies a value.

## t2_door

- **1** Reverse open and close positions.
- **2** Activate by force push or pull.
- **4** Crush players when closing.
- **8** Toggle on/off: Stay open or closed until next used.
- **16** Start locked. Do not open or close until it is used once. If the shader has a second animation stage, it will show its second stage until unlocked.
- **64** Players can press the use key to trigger this.
- **128** Start disabled. Do not trigger until used by a target_activate.

## t2_gate

- **1** Start off

## t2_light

No known spawnflags. Leave at 0 unless your server specifies a value.

## t2_propertyterminal

- **1** If 'count' greater than zero, allow the renter to pay more money after the first payment to increase their time.

## t2_pwterminal

No known spawnflags. Leave at 0 unless your server specifies a value.

## t2_rentterminal

- **1** The rent will expire when the player dies.
- **2** Player will be able to pay more money after the initial payment to increase the rental time.
- **4** Warn the player when there are 30, 15, and 5 seconds left before the rent runs out.

## t2_terminal

- **1** Send the output to the player's screen.
- **2** Do not send the output to the player's console.
- **4** Freeze player and show interactive menu. Not combineable with spawnflags 1 and/or 2.

## t2_toggle

No known spawnflags. Leave at 0 unless your server specifies a value.

## target_activate

No known spawnflags. Leave at 0 unless your server specifies a value.

## target_animate

No known spawnflags. Leave at 0 unless your server specifies a value.

## target_counter

- **128** Deactivate after the count is reached.

## target_credits

- **1** Suppress the credit change notification and reward sound.

## target_deactivate

No known spawnflags. Leave at 0 unless your server specifies a value.

## target_delay

- **1** Keeps the delay from resetting the time if it is activated again while it is counting down to an event.
- **2** Use a separate delay for each player.

## target_doorstate

No known spawnflags. Leave at 0 unless your server specifies a value.

## target_escapetrig

- **1** Single player only. Keep the level running after escape.

## target_fixdoor

No known spawnflags. Leave at 0 unless your server specifies a value.

## target_fp

- **1** Modify only if FP is known

## target_give

No known spawnflags. Leave at 0 unless your server specifies a value.

## target_gravity_change

- **2** Change the gravity for the entire level.

## target_heal

- **1** Set health and armor directly instead of adding.
- **2** If armor would go below zero, also apply the armor amount to health.

## target_interest

No known spawnflags. Leave at 0 unless your server specifies a value.

## target_kill

No known spawnflags. Leave at 0 unless your server specifies a value.

## target_laser

- **1** Start with the laser on.

## target_level_change

No known spawnflags. Leave at 0 unless your server specifies a value.

## target_location

No known spawnflags. Leave at 0 unless your server specifies a value.

## target_modify

No known spawnflags. Leave at 0 unless your server specifies a value.

## target_play_music

No known spawnflags. Leave at 0 unless your server specifies a value.

## target_position

No known spawnflags. Leave at 0 unless your server specifies a value.

## target_powerup

No known spawnflags. Leave at 0 unless your server specifies a value.

## target_print

- **1** Red team only
- **2** Blue team only
- **4** Only the person who activated the entity can see the message
- **8** Message will appear at top left corner of the screen
- **16** Message will appear in area where chat normally appears

## target_push

- **1** play bounce noise
- **2** will push activator at constant speed, speed does need to be set for this to work

## target_random

- **1** Fire once then disable itself

## target_relay

- **1** only red team can use this
- **2** Restrict activation to blue team.
- **4** makes the target get fired off randomly, currently this only works for target1
- **128** makes the entity start deactivated

## target_remove_powerups

No known spawnflags. Leave at 0 unless your server specifies a value.

## target_score

- **1** Set the score to count instead of adding points.

## target_screenshake

No known spawnflags. Leave at 0 unless your server specifies a value.

## target_scriptrunner

- **1** Will run the script on the entity that used this or tripped the trigger that used this
- **128** Will start in the off state

## target_siege_end

No known spawnflags. Leave at 0 unless your server specifies a value.

## target_speaker

- **1** Makes the sound start on, loops the sound when complete
- **2** Makes the sound start off
- **4** Everybody on the entire map can hear the sound
- **8** Only the activator can hear the sound

## target_teleporter

- **1** Allow teleporting during duels.
- **2** Suppress teleport effects.

## target_weapons

- **1** Don't lock the saber, meaning the given saber can be switched from duals to staff for instance.
- **2** Just allow the weapons but don't give them.
- **4** Add the ammo instead of setting it.

## team_CTF_blueflag

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## team_CTF_blueplayer

No known spawnflags. Leave at 0 unless your server specifies a value.

## team_CTF_bluespawn

No known spawnflags. Leave at 0 unless your server specifies a value.

## team_CTF_neutralflag

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## team_CTF_redflag

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## team_CTF_redplayer

No known spawnflags. Leave at 0 unless your server specifies a value.

## team_CTF_redspawn

No known spawnflags. Leave at 0 unless your server specifies a value.

## terrain

- **1** Suppress terrain impact damage for non-fighter vehicles.

## trigger_always

No known spawnflags. Leave at 0 unless your server specifies a value.

## trigger_asteroid_field

No known spawnflags. Leave at 0 unless your server specifies a value.

## trigger_hurt

- **1** The entity will start in its off state
- **2** if you target it, it will toggle on and off
- **4** supresses playing the sound
- **8** *nothing* stops the damage
- **16** changes the damage rate to once per second
- **64** Apply the electrocution effect.
- **128** Start inactive.

## trigger_hyperspace

- **128** Start inactive.

## trigger_lightningstrike

- **1** Start off

## trigger_multiple

- **1** Only triggerable by players.
- **2** Only trigger if the user is facing the trigger's angles.
- **4** Require the use button to be held.
- **8** Require the attack button to be held.
- **16** Only triggerable by NPCs.
- **32** Same as spawnflag 2. For single player map compatibility.
- **128** Start deactivated.
- **256** Allow multiple entities to trigger this at once. Warning: Requires g_synchronousClients to work with players. Not compatible with the wait key.
- **2048** Allow multiple touches in one frame. Alternate bit for 256.

## trigger_once

- **1** only a player can trigger this by touch. makes it so an NPC cannot fire
- **2** won't fire unless trigger ent's view angles are within 45 degrees of trigger's angles
- **4** won't fire unless player is in it and is pressing the use button
- **8** won't fire unless player/NPC is in it and pressing the fire button
- **16** only non-player NPCs can trigger this by touch
- **128** Starts deactivated
- **256** multiple entities can touch this trigger in a single frame and if needed, the trigger can have a wait of > 0
- **2048** Allow multiple touches in one frame. Alternate bit for 256.

## trigger_push

- **1** Only affect players.
- **2** Constant: Move the player at a constant speed in a straight line. Incompatible with Relative or Linear.
- **4** Push in a straight line at the specified speed. Avoid combining with Constant or Relative.
- **8** Only affect NPCs.
- **16** Relative: Push the player in the direction of the trigger to its target, rather than the player to the target. Incompatible with Linear or Constant.
- **32** Same as spawnflag 2. For single player map compatibility.
- **128** Start deactivated.
- **2048** Allow multiple entities to trigger this at once. Warning: Requires g_synchronousClients to work with players.

## trigger_shipboundary

No known spawnflags. Leave at 0 unless your server specifies a value.

## trigger_space

- **128** Start deactivated.

## trigger_teleport

- **1** only spectators can use this teleport
- **2** Block teleporting during duels.
- **128** Start inactive.

## trigger_visible

No known spawnflags. Leave at 0 unless your server specifies a value.

## waypoint

- **1** Skip the check for starting inside solid geometry.

## waypoint_navgoal

- **1** Skip the check for starting inside solid geometry.

## waypoint_navgoal_1

- **1** Skip the check for starting inside solid geometry.

## waypoint_navgoal_2

- **1** Skip the check for starting inside solid geometry.

## waypoint_navgoal_4

- **1** Skip the check for starting inside solid geometry.

## waypoint_navgoal_8

- **1** Skip the check for starting inside solid geometry.

## waypoint_small

- **1** Skip the check for starting inside solid geometry.

## weapon_blaster

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## weapon_blaster_pistol

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## weapon_bowcaster

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## weapon_bryar_pistol

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## weapon_concussion_rifle

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## weapon_demp2

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## weapon_det_pack

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## weapon_disruptor

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## weapon_emplaced

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## weapon_flechette

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## weapon_melee

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## weapon_repeater

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## weapon_rocket_launcher

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## weapon_saber

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## weapon_stun_baton

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## weapon_thermal

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## weapon_trip_mine

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.

## weapon_turretwp

- **1** Suspend the item at the placed height.
- **4** Allow NPC pickup subject to NPC item restrictions.
