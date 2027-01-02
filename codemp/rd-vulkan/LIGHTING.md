# Vulkan lighting preview

This experiment preserves the normal renderer selection and the existing point lights by default. It runs locally without a server upgrade or a new map format.

## Reproduce the comparison

Use the native Vulkan target with dynamic lights enabled, vertex-only lighting disabled and a map with a nearby textured wall. Keep camera, resolution, bloom and blade colors fixed. Record a duel, replay it and compare the same point in playback. Try these console commands one per line.

```text
set r_dynamiclight 1
set r_dlightMode 2
set r_vkSaberLighting 2
toggle r_vkSaberLighting 0 2
```

The toggle changes the last setting immediately. For the optional highlight effect, enable the following settings and restart the video subsystem. Record existing settings before testing. Mode 3 uses a soft threshold with both luminance and peak channel intensity. Modes 0 through 2 keep their previous behavior.

```text
set r_fbo 1
set r_bloom 1
set r_bloom_threshold_mode 3
set r_bloom_threshold 0.48
set r_bloom_intensity 0.21
set r_bloom_modulate 0
vid_restart
```

## Implementation and limits

- The renderer matches a submitted saber glow to the most recent point light in this scene using the blade midpoint and direction. It reuses that slot. Unmatched submissions retain the original light. Mods that submit lights in another order may not get the effect.
- The line shader uses the nearest point on the blade. A bounded gradient from the diffuse texture approximates shallow surface detail. Painted texture contrast may look like relief. True material maps and reflections are separate work.
- Mode 1 samples up to four blade lights at the character origin. Mode 2 sends the two strongest unblocked segments to the Ghoul2 shader and evaluates distance and orientation per fragment. Extra lights retain the probe approximation. With r_vbo_models 0, mode 2 evaluates the same two segments at animated vertices and interpolates their colors across each triangle. Compare modes 1 and 2 in a paused demo after a video restart for each model path. Coarse meshes and 8-bit vertex colors can soften or clip highlights. Only the probe tests visibility against the static world, so individual limbs cannot occlude each other. Light can leak across moving walls and builder entities. World surfaces do not receive cast shadows from blades yet.
- Shader sources live in shaders/glsl. The renderer consumes the corresponding checked-in SPIR-V arrays. Regenerate both line variants (with and without fog) and bloom after source changes.

## Default selection gate

The current preview does not qualify. Before changing defaults, test 32-bit and 64-bit clients on multiple GPU vendors. Compare frame times and memory in matched recordings with one, ten and many blades. Include an indoor map, exterior, fog, glass, mirrors, player-created walls, dual sabers, staff, custom skins and menus. Check light leakage, clipping, transparent effects, color changes, shader cache behavior, video restarts, repeated map changes and extended play. Keep fallback renderers available.

## Live preview controls

The isolated preview starts a local free-play map. F3 toggles short directional shadows, F4 ambient occlusion, F5 surface detail and highlights (0 or 2) and F6 saber lighting (0 or 2). F7 toggles the HUD, F8 quits and F9 changes perspective. These bindings belong to the preview configuration only.

- Set r_vkMaterialDetail to 1 for texture-derived relief on eligible opaque lightmapped surfaces. The material tag controls the response. Mode 2 adds a view-dependent GGX specular term driven by the direction and color sampled from the map light grid at the camera. The surface normal comes from reciprocal depth derivatives and local color changes. Tagged metals get narrower highlights than masonry. When a suitable grid or full-size view is unavailable the shader retains the mode 1 response. Neither mode adds geometry or replaces authored normal and roughness maps.

For a matched comparison, keep the same camera and light settings, and capture modes 0, 1, 2 and 1 again. The repeat reveals background animation and exposure changes. Check for shimmer at steep angles, changes in directional lighting when crossing grid cells, and overbright metal. The light sample represents the camera area and may disagree with distant surfaces. This approximation does not produce reflections of scene objects.
- Set r_vkAmbientOcclusion to 1 with r_fbo 1, r_bloom 1 and r_ext_multisample 0, then run vid_restart. The depth pass skips unsupported depth formats, multisampling and incompatible views. Adjust r_vkAOIntensity from 0 to 2 during play.
- Set r_vkContactShadows from 0 to 1 to trace short rays against the same depth buffer. This uses one dominant direction from the light grid at the camera. It can change as the camera moves, miss offscreen objects or darken surfaces behind transparent effects. It cannot represent every light in a room. Both depth effects have independent strengths.
- Test the same stationary camera with both strengths at zero, then enable each separately. Also check movement near edges and stairs, especially with third person enabled.

With Node and @webgpu/glslang 0.0.15 available, run node shaders/refresh_lighting.cjs from this directory after editing the lighting shaders. Rebuild both Vulkan targets. The script replaces the corresponding embedded arrays, including the world material variants.

## Power-up visibility

The preview sets r_vkPowerupGlow to 0.20. The default 1 preserves the original brightness. Apply changes with vid_restart. The control scales the constant and pulsing additive layers of Force Boon and Light Force Enlightenment for every player, including the glow pass. Dark Enlightenment and other shields are unchanged. Test each pickup and both together, including first person and a graphics restart.

## Shadow fill

r_vkShadowFill ranges from 0 (default) to 1. The isolated preview uses 0.7 and F2 toggles the effect. A low-light curve remaps diffuse light on eligible two-texture surfaces. Animated characters receive a limited ambient contribution from the baked directional light. This approximates fill light without tracing indirect rays. Bloom may still spread around bright edges.

## Overhead lights and parallax

The isolated preview uses F10 for r_vkCeilingLights (0 or 0.7) and F11 for r_vkParallax (0 or 0.65). Both settings default to zero in the renderer. Use r_dlightMode 2 and r_dynamiclight 1 for the lights, and r_vkMaterialDetail 1 or 2 for parallax.

The main BSP supplies up to 512 candidate downward-facing lamp or light surfaces. Up to eight nearby lights use the remaining dynamic-light budget. Colors are inferred from names. Static-world traces reject blocked lights from the camera and character origins. With lamp shadows disabled, light can cross walls or disappear around corners. The moving camera can also change the selected set.

For an opaque lightmapped shader named textures/mp/s_metal_lg, supply textures/mp/s_metal_lg_h.tga with height in the red channel, white high. Enable parallax before map load and restart video after adding files. The eight-step height intersection offsets diffuse UVs only. The mesh, collision and baked lightmap remain unchanged. Without a height map, diffuse luminance provides shallower relief and may interpret painted features as depth. The additional dynamic light pass still samples the original coordinates.

## Experimental preview stages 1–6

The separate Live.ps1 launcher uses these settings. The installed client is unchanged.

| Key | Variable | Preview | Effect and limits |
|---|---|---|---|
| Insert | r_vkLampCount | 2 | Cycle one, two or four shadow-casting fixtures. F10 controls ceiling lights and F12 controls their shadows. |
| Home | r_vkSurfaces | 0.8 | Blend packed material data loaded at map startup. Requires material mode 1 or 2. |
| Page Up | r_vkCharacter | 0.85 | Light pulses and brush occlusion at actor origin, plus a GPU skin highlight and rim term. |
| Delete | r_vkAtmosphere | 0.55 | Screen-space bounce, distance haze, sun shafts and short sun contact shadows. |
| End | r_vkReflections | 0.44 | Floor reflections and a light-grid fallback. Eligible water and glass single-texture stages get grazing highlights. |
| Page Down | r_vkFinish | 0.6 | Local edge smoothing and highlight compression before HUD composition. |

Each shadowed lamp receives a 16 KiB dynamic uniform. The CPU rasterizes submitted opaque skeletal meshes and planar brush faces into an actor crop of 108 squared samples and a wide door map of 64 squared samples. Each lamp has a 24,000 triangle budget with up to 12,000 brush triangles. Nearby actors get priority. Selection uses nearby actors and ranked visible lights, so culling, first person and changes of rank can affect the result. Mesh props, submaps and transparent casters remain unsupported. Actor lighting tests the ray from the light to the actor origin against brush triangles. It does not resolve partial shadows across a body.

Run `python shaders/build_surface_data.py <empty-output-folder>` with NumPy to generate 54 optional tiling data textures with two 512 by 512 fields each. Copy the generated textures tree into a separate preview mod directory before loading a map. The left half of each _pbr.tga stores tangent slope XY and roughness. The right half stores height, metalness and occlusion. Original color textures remain unchanged. The generator refuses to replace existing files.

The depth pass requires r_fbo 1, r_bloom 1, r_vkAmbientOcclusion 1, supported sampled depth and no MSAA. Set these before vid_restart. Reflections only trace visible geometry on upward-facing surfaces. Hidden objects are absent and dry floors can appear shiny. The fallback is a sample from the map light grid, not a reflected view. Five camera-independent upward directions probe for sky at the eye position. Screen brightness and depth refine the daylight estimate. The screen-space bounce is suppressed while the probe volume contributes indirect light. Temporal stabilization, per-material actor assets and scene refraction remain future work.

### Regression checks

The original surface sprite binding omitted one dynamic offset after the shadow uniform was added. Yavin1 triggered a device loss on NVIDIA. The sprite storage offset now follows all uniform offsets, including unused zero bindings. Other draw paths use the full offset array. The stage offset now uses 32 bits and the draw checks the buffer range. Yavin1 completed on SwiftShader and the RTX 5070 Ti with Khronos core and synchronization validation and a graphics restart. No further device loss occurred in the bounded retests. This does not identify a cause for any earlier system blackout.

### Quality profiles

The isolated preview starts Balanced. Use keypad 1 for Fast, 2 for Balanced or 3 for Ultra. The profiles are live presets, so the common framebuffer resources remain allocated. F1 toggles elapsed-time skeletal smoothing. A 60 Hz reference weight decays exponentially with frame duration. Repeated timestamps reuse the pose, gaps over 100 ms reset it and ragdolls retain their existing handling. GPU costume highlights use filename hints for skin, hair, cloth and armor. Unrecognized texture names have a neutral response.

| Profile | Shadow budget | Full-screen work | Two short 89-frame runs in FPS |
|---|---|---|---|
| Fast | 1 | Skip the combined depth and finishing pass | 133.4 / 134.0 |
| Balanced | 2 | Moderate haze and floor reflections | 133.2 / 132.0 |
| Ultra | 4 | Increased relief, haze and reflection intensity | 133.0 / 132.8 |

These older timings predate world lighting. The recorded scene ran at 1024 by 768 with FIFO presentation and another client open. These numbers do not estimate uncapped performance. The measurements precede the final crowded-scene ordering change. FFA3 and CTF1 exercised one and two simultaneous shadowed lamps. The Hoth3 hangar exercised four concurrent overhead lamps in Ultra after a graphics restart. CTF1 ran with eight bots and a human client and rendered up to 23,972 caster triangles in the final sampled frames. Yavin1 exercised 1,876 surface sprites. The Windows x86 build has compile coverage only. No public defaults changed.

## World lighting in the isolated preview

The depth pass requirements above also apply to these options. Both default to zero in the renderer. The launcher sets them in the preview profiles only.

| Option | Key | Fast | Balanced | Ultra |
|---|---|---|---|---|
| r_vkGI | J | 0 | 0.8 | 1 |
| r_vkSun | K | 0 | 0.85 | 1 |

The keys alternate between zero and the Balanced value. Home and F11 control material response and relief. Keypad 1 to 3 reload the complete profiles. r_vkWorldStats 1 reports ray counts, hit counts, dynamic geometry and CPU time at intervals. Mode 2 colors sun-facing receivers green for sunlight and red for dynamic occlusion.

A CPU BVH represents up to 1.5 million opaque BSP triangles independent of camera culling. Three orthographic depth maps follow the BSP sun direction, with a fallback for invalid directions. The first two cover 768 and 3072 units at 512 squared, snapped to world coordinates. The last covers the level at 1024 squared. The shader blends borders and filters 16 samples. A low mantissa bit distinguishes moving occluders for attenuation of baked direct light. The engine cannot separate all baked components, so this is an approximation. Dynamic brushes and eligible MD3 surfaces share a 64,000 triangle budget. Animated sun casters depend on submitted Ghoul2 surfaces and have a 96,000 triangle budget. Complete submitted actor groups are selected nearest first. Local lamps retain their separate 24,000 triangle budget. Crowds, custom skins on MD3, transparent and cutout geometry, distant entities outside the snapshot and off-camera actors can lack shadows.

Indirect diffuse light supports one to three bounces. Each of 12 by 12 by 8 probes spaced 80 units apart traces 40 rays and stores six directional estimates plus distance information. Hits collect direct sunlight, light-grid irradiance and visible dynamic lights, weighted by estimated diffuse reflectance. The original texture or its prepared cache supplies the mean color where available. Material defaults supply missing data. Shading uses eight neighboring probes and fades near the volume boundary. Up to 32 probes (12 when more than 16,000 skinned positions are cached) update per frame during warm-up, then eight per frame. A complete steady-state refresh takes 144 frames. Rapid movement or lighting changes can produce lag, and thin walls can leak light. Actors cast sun shadows but do not participate in the indirect BVH. The GPU reads a per-frame storage buffer of about 6.1 MiB. No ray tracing hardware extensions are required.

For regression tests compare r_vkSun and r_vkGI separately at a fixed spawn, rotate the camera and return, then run vid_restart with Vulkan validation and synchronization checks enabled. Check FFA3 outdoors and in the corridor, Yavin1 near the river, CTF1 with bots and Hoth3 in the hangar. Compare the same camera after warm-up. Animated water, player poses and dynamic lights can change between captures.

### Secondary transport, vegetation and crowds

B cycles r_vkBounces from 1 through 3. N switches r_vkFoliage. Balanced sets two diffuse passes, Ultra three, and both enable grass shadows. The Fast preset disables both GI and sunlight. The renderer defaults to one order and no foliage shadows.

Each surface hit gathers the preceding order from neighboring probes, applies its diffuse color and retains the next order separately. This is a progressive approximation with propagation delay. It does not trace specular reflections. The plant pass uses a 16 by 16 alpha mask, a stable sun-facing or oriented quad, and rest-pose skew. It excludes weather, flat ground decals and sprites beyond the first 65,536 instances. The upper edge follows the same map-time phase and windIdle amplitude as the vertex shader. Roots remain fixed. Sprite fade and transparent tree meshes are not matched.

Sun and lamp passes reuse up to 131,072 local skinned positions by sorted draw index within one view. The counter resets before the first lamp and falls back to fresh evaluation on overflow. A local test used 31 bots and one human slot on CTF1. The render view only included a subset of the players. CPU times in World transport exclude local lamp rasterization, GPU execution and other frame costs.

### Secondary gain and vegetation motion

r_vkBounceGain defaults to 1 (0 to 6). Balanced uses 3 and Ultra 5. The gain applies once when composing the second and third diffuse orders. A peak-dependent rolloff limits intense colors. This is an artistic control and does not increase energy in the next probe update. With one bounce the control has no effect.

The sprite pass writes into per-frame depth after copying the static terrain. The angle is 0.02 times the sum of map X and Y plus 1.5 radians per second of scene time. Displacement is 0.075 times signed blade height times windIdle. Wind-free materials retain the resting silhouette. r_vkWorldStats 1 prints the animated instance count every 60 frames. Toggle N for the full vegetation shadow pass.

### World transport performance

Static primary intersections and their visibility to the sun are cached per probe and ray. Replacing a probe or unloading the world invalidates that information. Moving geometry is tested again every refresh. Visibility queries can exit at the first blocker. The shadow pass collects projected triangles once and dispatches independent cascades for large batches when at least four logical processors are reported. Work joins before buffer upload. Small batches can also use workers when a cascade needs rebuilding, vegetation is active, or GI can overlap the depth work. The coherent storage buffer prefers device-local memory when the required memory type is available. Quality settings are identical in both paths.

### Ultra scheduling

Each cascade owns the static raster refresh, its depth copy, animated plant masks and dynamic caster pass. Wind tips are computed once before dispatch. Direct incident light uses one lane below six logical processors, two from six, and four from eight. Each batch owns its ray samples and a unique primary hit list in the toroidal grid. Only static geometry, the completed mover BVH, the BSP light grid and the current light list are read by all lanes. The renderer joins all lanes before scattering in the original cursor order. Shadow jobs join before uploading the complete buffer. Failed dispatch falls back to running the same work inline. The sample count, warm-up budget, projection resolution and lighting coefficients have not changed.

### Crowded scenes

The render thread prepares lamp-space triangles in draw order and keeps the mutable Ghoul2 pose cache on the owning thread. With multiple actors and at least four logical CPUs, large lists (2,000 or more triangles) may rasterize concurrently with the following lamp. Each worker writes only its lamp's depth atlas. The final lamp runs inline and all workers join before uploads. Limits, resolution and light sampling are unchanged. Triangles entirely in front of the near plane bypass polygon clipping. Intersecting triangles retain the original clipper.

For frame pacing set r_runtimeProfile 1, allow loading to settle, issue r_runtimeProfileReset, then r_runtimeProfileReport after a fixed camera sequence. FRAMEINTERVAL measures CPU time between frame starts in milliseconds. Percentiles use 0.1 ms lower bin edges with a 200 ms overflow bin. The maximum uses raw microseconds and over50 counts intervals strictly longer than 50 ms. Restarting the renderer resets the counters. Use an uncapped timedemo separately for throughput, and count live client slots after disconnects when assessing server load.

### Subpixel shadow bounds and video restarts

Lamp and directional depth passes use the same integer span test. Reject a projected axis when its largest in-bounds sample is smaller than the minimum projected coordinate. Otherwise round the clipped left edge up and the right edge down. This preserves edge inclusion, depth interpolation, plant masks and sample resolution.

On a video restart the client unloads the renderer module, including when a renamed DLL receives destroyWindow=false. Preserve Ghoul2 state and release the device and caches on that path. Only retain the device when both shutdown flags are false. A Windows test still showed three more event handles per warm restart in the stock and enhanced paths. Their owner remains unconfirmed.

### Indexed sunlight projection

Skinned shadow vertices are projected to the sun basis in LampMap::local
before iterating the index buffer. Indexed triangles copy those points into
the shared face list in original order. Brush geometry still enters through
Transport::cast in world space. Keep the lamp's relative origin and inverted
forward component separate from the sun's absolute coordinates. The pose
cache must store unprojected positions because subsequent lamps use a
different basis. Keep all three multiply-adds in their original order.

### Materials and atmosphere candidate

Use vk-Ultra.cfg before loading a map and keep r_vkSurfaces enabled. The
procedural pack now has 91 packed textures. Generate it into an empty
directory with shaders/build_surface_data.py. Do not overwrite custom maps.

- r_vkMaterialDetail 3 enables albedo-tinted metal response and a bounded
  roughness-dependent specular term. Mode 2 retains the earlier response.
  A negative sheen parameter selects the new shader path.
- r_vkSunMist 0.65 replaces screen-space sun streaks when world shadows and
  r_vkAtmosphere are active. Twelve samples integrate sun visibility along
  the reconstructed ray up to 1800 map units. The depth atlas is read-only.
  This first version skips sky pixels and does not model local lamp volumes.
- r_vkOptics 0.8 adds directional water slopes and depth-weighted reflection
  filtering. It does not sample a refracted opaque scene behind the water.
- r_vkCostume 0.8 adds skin wrap, hair sheen, armor and cloth response on
  classified lit GPU-skinned materials with r_vkCharacter enabled.
  Unclassified surfaces keep their existing treatment.

The three new scalar controls default to zero. The normal client and the
earlier Ultra soak do not use this build.

### Indoor light scattering

r_vkLampMist 0.8 is an experimental setting for the two closest eligible
overhead lights. Requires enabled atmosphere, ceiling lights and either
world sun or GI. Zero disables it. The scene buffer holds two 16 by 16
axial-depth grids ahead of the sun atlas. Each cell stores the first
downward intersection in map units. Static intersections are cached by
world and fixture. The mover tree can shorten them for a single frame.
The fragment shader clips the camera ray to the lamp radius and opaque
scene depth, then samples the downward cone eight times with filtered
visibility. This approximation excludes skinned characters and translucent
geometry from the mist blockers. Thin blockers may fall between rays.

## Water and temporal candidates

The isolated waterlab build adds r_vkWaterDepth (0 by default, test 0.8). It projects the actual static BSP water faces and patches into a 256-square reciprocal depth mask. A depth check rejects foreground pixels and reduces distortion toward shore. The color comes from the resolved scene, including the stock water shader. No hidden geometry is reconstructed. Underwater camera views bypass the effect. Requires AO, bloom, single-sample depth and either world sunlight or GI. Verify on Yavin with test-water.ps1 after beam-complete.ok. Check both camera angles, mismatched surfaces, shoreline crawl, and restart. Multiple levels and near-plane clipping passed synthetic tests in both builds.

The isolated temporallab build adds r_vkTemporal (0 by default, latched, test 0.9). It alternates pre-HUD color copies and stores a previous depth image. Per-texel depth rejection, color range clamping and motion limits protect edges. Adjacent views only. It has no jitter or object velocity buffer. It stabilizes moving views and cannot resolve stationary subpixel detail. Extra memory is one color and one depth image when available and enabled. Both Windows builds and 2,000 reprojections per architecture passed. The updated CPU atlas starts at byte 112960 and matches compiled SPIR-V. Run test-temporal.ps1 after water-complete.ok for motion, camera cuts, graphics restart, disabled fallback and synchronization checks. Inspect a moving sequence for trails before assessing quality. No new visual acceptance is claimed by the running soak.

## Local lamp studies

In the isolated studylab client on a loopback connection, use vkLamp above for an overhead fixture or vkLamp aim at a surface. Alternatively vkLamp add X Y Z accepts absolute coordinates. Use vkLamp color 255 128 45, vkLamp radius 650, vkLamp strength 1.4, vkLamp falloff 0.65 and vkLamp shadow 1. Higher falloff dims the edges faster. Move relative to the current position with vkLamp move 16 0 0. Use list, select 1 through 8, delete, clear and undo after vkLamp. The editor keeps up to 16 changes in memory. A map reload clears the study. It never writes entities or invokes server commands. The shadow control uses the existing limited pool. Leave ceiling lights and character response enabled for the frozen study build.

Both Windows builds passed the mock editor tests including rejected edits, eight slots, map changes and 404 falloff and shadow-mask combinations. Run test-study.ps1 after temporal-complete.ok. Check the warm/cool light, deletion, undo and restart. This is the renderer console prototype. In-menu interaction, door and wall verification remain open.

## Particle intersections

The frozen smokelab candidate adds r_vkSoftSmoke (0 by default, trial value 1). The renderer samples a 3 by 3 grid against opaque world and moving geometry, then interpolates the fade on near smoke, mist, dust and steam sprites. It attenuates RGB for additive sprites and alpha for alpha-blended sprites. It does not sample the active depth attachment or affect UI. The cap is 128 eligible particles per frame. Very small and distant particles and unsupported shaders retain their original rendering. This is vertex-level softening. Thin edges between samples and moving characters can still clip.

An initial short-ray version missed a wall just over nine units in front of a sample. The final ray from the eye passed 802 distances, edge, budget and reset checks in both builds. test-smoke.ps1 after study-complete.ok places a temporary stock smoke emitter 3 units in front of CTF1 metalpanel1b. It requires the coverage counter to show actual fading. Inspect the screenshots too. Random smoke changes between frames. The automatic fixture brightness no longer disables manual lamp shadows in this build. No client or server deployment.

## Reusing moving geometry

The moverlab DLL keeps an exact copy of the input positions and reflectance of all door and MD3 triangles. The lighting tree is reused only when every byte still matches. Every frame still casts shadows from the original unsorted sequence. Clearing geometry clears the active tree. Water geometry is now collected on first use. Peak extra storage for two 64,000-triangle copies is about 5.86 MiB before allocator capacity. Test with test-mover.ps1 after smoke-complete.ok in a fresh PowerShell process. It compares two isolated clients with the same 206-frame 32-player demo in alternating order. No change to GI samples, shadow resolution or material quality.

The CPU harness compared exact nodes and triangles across 64 frames and 5,120 rays including moved vertices, color changes, swapped order and an empty scene. For 8,192 synthetic triangles the x64 tree step measured 2.477 ms for rebuilding and 0.016 ms for reuse. The x86 numbers were 5.313 and 0.063 ms. These measurements exclude real game drawing and are not an FPS result.

## Material response to direct lighting

The directlab renderer uses r_vkSurfaceLights 1 with r_vkMaterialDetail 3 and r_vkSurfaces 1. This opt-in path reads the same packed data for point, fixture and linear saber light draws. It constructs a tangent basis from the current UVs, respects mirrored coordinates, suppresses details at distance and limits specular energy per light. The ordinary point-light path also avoids raising a negative base to a floating exponent. The isolated material pack now contains 118 procedural fields. All previous 91 are unchanged. Extra maps target CTF1, FFA3, Yavin and T2_Trip.

Both Windows targets built. direct-check.py checks channel layouts and 496,860 angle, reflectance and roughness combinations with a CPU reference. Shader validation is separate. Run test-direct.ps1 after mover-complete.ok. Check both oblique angles on the CTF1 floor, moving sabers, fog and fallback surfaces. Confirm the new maps load before judging the highlights. CPU and build checks do not establish the appearance.

## CPU timing and continuous verification

After direct-complete.ok run test-timing.ps1 in a fresh PowerShell process. It uses a separate timinglab client and the same 206-frame battle recording. Profile baseline, extra surface lights plus smoke and lamp mist, and baseline again. r_runtimeProfile 1 adds 12 stage counters including GI probes, moving geometry, tree work, cascade wait, upload and surface draw. Times are nested elapsed times on the owning thread, with worker waits included. Never add nested totals or report them as GPU timings. profile-result.csv is a first diagnostic. Repeat an isolated toggle if the difference exceeds run-to-run variation.

Use check-cpu.ps1 to rebuild all six CPU harnesses. The combined suite passed x64 and x86. All 195 SPIR-V modules passed the Vulkan 1.0 validator. Refresh renderer-report.py after runtime checks. While the soak is active resource-trend.py stores aggregate counts from the isolated bench process in stable windows. The moving handle and private memory baseline needs resolution before any default change. The long validation run uses an earlier DLL. Never load these candidates concurrently.

## Sun shadow upload experiment

The post-timinglab source keeps the full 512, 512 and 1024 sun cascades and copies only 64-pixel runs covered by moving casters, including foliage. Each mapped slot remembers its own previous coverage so actors and doors leave no stale silhouettes. Rebuilding the static cascade or replacing a buffer forces a complete upload. The CPU still generates the original full-resolution depths. The first implementation copied one continuous span per row. Splitting separated groups reduced transfer volume on the synthetic 180-frame scripts from 65.3 to 56.6 percent for 512 and from 46.8 to 29.6 percent for 1024. The test compares every destination byte against a full copy on every frame, including skipped buffer slots, clipping, reset and disappearing casters. Both Release builds, 75 shader variants and all seven CPU harnesses passed. These are transfer counts only. There is no GPU timing or visual acceptance yet.

After the scheduled timinglab baseline, use a separate integrated candidate for validation. Check r_vkWorldStats 1 sun atlas bytes, upload time, moving doors, disappearing characters, windy foliage, toggling sunlight off and on, map changes and vid_restart. Retain the old complete upload if smaller transfers cost more on the mapped allocation. Staged candidates and running test remain untouched.

## Ghoul2 lifetime during renderer unload

The Vulkan renderer allocated a heap-owned model array without calling its existing free function when unloading the DLL. It also serialized model data without the bone-cache pointers. Full shutdown now frees the old array after saving state on restart and releases the renderer's outstanding bone cache allocations once per allocation, including detached caches. Map-only shutdown keeps them. A failed persistence store returns its buffer to the allocator. This is a candidate for reducing private memory growth. Event handle growth remains a separate investigation.

Both Release targets compiled. g2-parity.py extracts the renderer's ownership and persistence methods into a CPU harness with stub model payloads and an in-memory engine store. Each architecture passed 1,000 cycles of 32 groups with shared pointers, dropped references, deleted groups, failed storage and repeated teardown. It does not simulate full skeletal animation, a listen server or GPU driver behavior. Existing staged DLLs predate the change. After the timinglab baseline, use a separate isolated restart comparison with identical SDL executable and content. Verify normal animation, joined player count, full reload, disconnect, map changes, validation and private bytes after warmup. Compare the aggregate event handles separately. Never install this automatically.

## Water surface reflections

The build after the frozen waterlab baseline combines r_vkWaterDepth, r_vkOptics and r_vkReflections. All three must contribute for the new water reflection. The ray starts on the water surface and uses the same wave slopes as refraction. Its Fresnel response fades near dry banks, bright effects and wave angles where the ray would go under the surface. The reflection falls back to local BSP light and estimated sky color when the reflected scene is off screen. Above 820 units of forward depth only that approximation remains. Hidden geometry is unavailable. Screen-space tracing can still miss thin silhouettes and fast motion.

The x64 and Win32 Release builds passed, as did validation of 195 packed SPIR-V modules and the shader layout check. water-reflection.py checked 32,768 camera transforms and bounded weights with synthetic input. No GPU image or performance claim yet. Compare the same Yavin riverbank against the original waterlab candidate after timinglab. Check wave motion, character reflections, an enclosed water surface, dry banks, screen borders, off-screen fallback, bloom and single-sample depth. Verify that disabling each control removes the added reflection. Compare frame times in a view dominated by water.

## Local lighting on soft smoke

The next renderer adds r_vkSmokeLight (default 0, range 0 to 1). It requires r_vkSoftSmoke plus the world-lighting path. The particle grid samples the two strongest blade or overhead lights per point, using the nearest point of each blade. Static walls and moving brush models can block their individual contributions. The RGB adjustment preserves the original opacity calculation, black fades and additive behavior. The 128-sprite budget remains in place. A sample can test up to two additional shadow directions. When both are blocked the renderer does not search for a third. Character occlusion and full volumetric simulation are outside this approximation.

The stock volumetric/black_smoke effect selects gfx/misc/black_smoke with vertex RGB and source-alpha blending. Both Release builds compiled. The x64 and x86 smoke harness passed 6,144 color cases each, plus two colored blades, a ceiling cone, overlapping contributors, zero-length blades, opaque walls, moving occlusion, reset and the original 802-distance coverage suite.

The current smokelab baseline predates this option. After the frozen timing tests compare a lighter alpha_smoke sprite and the original black smoke with opposing colored fixtures or blades, changing r_vkSmokeLight alone. Verify enabled and disabled colors, closed-door occlusion, restart, motion and cost in a dense view. Watch the two-light selection boundary for abrupt color changes. Visual acceptance is pending.
