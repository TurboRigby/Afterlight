# 0.26 Development Notes

Living development notes for the Afterlight 0.26 development cycle.

## 1. Extended Vector, Scalar and Matrix Math Utilities

Expanded `engine/include/afterlight/math.h` and `engine/src/core/math.c` with a full set of C17 scalar, vector, and matrix primitives:

- **Scalar helpers**: `af_clamp`, `af_saturate`, `af_lerp`, `af_inverse_lerp`, `af_smoothstep`, `af_deg_to_rad`, `af_rad_to_deg`, `af_wrap_angle`, and `AF_TAU`.
- **2D / 3D / 4D vectors**: full `af_vec2_*` arithmetic (`add`, `sub`, `scale`, `dot`, `length`, `length_sq`, `distance`, `normalize`, `lerp`, `perp`), extended `af_vec3_*` (`mul`, `neg`, `length_sq`, `distance`, `distance_sq`, `lerp`, `min`, `max`, `clamp`, `reflect`, `project`), and `af_vec4_*` (`add`, `sub`, `scale`, `dot`, `length`, `normalize`, `lerp`).
- **Matrix utilities**: `af_mat4_transpose`, `af_mat4_transform_point` (with homogeneous perspective divide), `af_mat4_transform_direction`, and right-handed Vulkan/Metal `[0, 1]`-depth `af_mat4_orthographic`.
- **Verification**: `afterlight.math` passes with coverage of scalar, 2D/3D/4D vector, transpose, point/direction transform, and orthographic projection edge cases.

## 2. Quaternion Algebra and Orientation Utilities

Added complete `xyzw` quaternion algebra to `engine/include/afterlight/math.h` and `engine/src/core/math.c`:

- **Core algebra**: `af_quat_identity`, `af_quat_normalize`, `af_quat_conjugate`, `af_quat_inverse`, `af_quat_mul`, `af_quat_rotate_vec3`, `af_quat_angle_between`.
- **Conversions & orientation**: `af_quat_from_axis_angle`, `af_quat_to_axis_angle`, `af_quat_from_euler` / `af_quat_to_euler` (matching `Rz * Ry * Rx` scene transform order), `af_quat_to_mat4`, `af_quat_from_mat4` (Shepperd's method), `af_quat_look_rotation` (right-handed `-Z` forward), and `af_quat_from_to` (shortest-arc including antiparallel handling).
- **Interpolation**: `af_quat_nlerp` and `af_quat_slerp` with shortest-hemisphere flip.
- **Verification**: `afterlight.math` validates rotation round-trips, Euler/matrix equivalence, look rotation, antiparallel shortest-arc, and slerp/nlerp half-angles.

## 3. AABB, Sphere, Plane, Ray and Frustum Geometry Primitives

Added `engine/include/afterlight/bounds.h` and `engine/src/core/bounds.c`:

- **AABBs & Spheres**: `af_aabb` creation from points or center/extents, merge, expand, surface area, closest point, affine transform (`af_aabb_transform`), point/AABB/sphere overlap tests.
- **Planes & Rays**: `af_plane` signed distance, slab `af_ray_intersect_aabb`, analytic `af_ray_intersect_sphere`, `af_ray_intersect_plane`, and Möller–Trumbore `af_ray_intersect_triangle` with barycentric coordinates.
- **Frustum culling**: Gribb–Hartmann plane extraction (`af_frustum_from_view_proj`) calibrated for Vulkan/Metal `[0, 1]` depth and Y-flipped clip space, with point, sphere, and AABB culling tests.
- **Verification**: New `afterlight.bounds` CTest suite passes.

## 4. 3D Catmull-Rom and Cubic Bezier Spline Curves

Added `engine/include/afterlight/spline.h` and `engine/src/core/spline.c`:

- **Cubic Bezier**: `af_bezier3_eval` and normalized `af_bezier3_tangent`.
- **Catmull-Rom 3D splines**: `af_spline_create` / `af_spline_destroy` supporting open and closed loops with configurable tension and live control-point editing (`af_spline_set_point`).
- **Arc-length parametrization & frames**: Precomputed arc-length lookup table with binary-search `af_spline_distance_to_t`, constant-speed `af_spline_sample_distance`, orthonormal tangent/right/up Frenet frames, and golden-section refined `af_spline_closest_point`.
- **Verification**: New `afterlight.spline` CTest suite passes.

## 5. Deterministic Seeded PRNG and Procedural Noise Library

Added `engine/include/afterlight/noise.h` and `engine/src/core/noise.c`:

- **Seeded PRNG (`af_rng`)**: Xoshiro256** generator initialized via SplitMix64 with uniform float/integer ranges, probability coin-flip, Box–Muller Gaussian, uniform unit disk, and uniform unit sphere sampling.
- **Procedural noise**: 2D and 3D value noise (`af_noise_value2/3`), gradient Perlin noise (`af_noise_perlin2/3`), multi-octave FBM (`af_noise_fbm2/3`), ridged multifractal (`af_noise_ridged2`), and 2D Worley cellular F1/F2 distance (`af_noise_worley2`).
- **Verification**: New `afterlight.noise` CTest suite verifies determinism, ranges, distributions, and spatial continuity.

## 6. Procedural Mesh Primitives Generator and Mesh Utilities

Added `engine/include/afterlight/mesh_gen.h` and `engine/src/geometry/mesh_gen.c`:

- **Primitive builders**: `af_mesh_gen_box`, `af_mesh_gen_plane`, `af_mesh_gen_uv_sphere`, `af_mesh_gen_cylinder`, `af_mesh_gen_cone`, `af_mesh_gen_capsule`, and `af_mesh_gen_torus`, emitting `af_mesh_buffer` buffers directly viewable as `af_mesh_data` for `af_engine_upload_mesh`.
- **Geometry utilities**: `af_mesh_compute_aabb`, area-weighted smooth `af_mesh_recompute_normals`, inverse-transpose-aware `af_mesh_transform`, and multi-mesh `af_mesh_merge`.
- **Verification**: New `afterlight.mesh_gen` CTest suite verifies winding, index bounds, unit normals, AABBs, transforms, and merging across all 7 primitives.

## 7. Camera Rig Enhancements: Screen Rays, Projection, Look-At and Trauma Shake

Expanded `engine/include/afterlight/camera.h` and `engine/src/core/camera.c`:

- **Basis & matrices**: `af_camera_right`, `af_camera_up`, `af_camera_projection`, `af_camera_view_projection`, and `af_camera_look_at`.
- **Screen-space picking & HUD projection**: `af_camera_screen_ray` unprojects logical top-left pixel coordinates into a world-space `af_ray`; `af_camera_project` projects world points to viewport coordinates and `[0, 1]` NDC depth while rejecting points behind the near plane.
- **Trauma camera shake (`af_camera_shake`)**: Perlin-driven trauma-squared translational and angular shake (`af_camera_shake_default`, `af_camera_shake_add_trauma`, `af_camera_shake_update`, `af_camera_apply_shake`).
- **Verification**: New `afterlight.camera_rig` CTest suite verifies round-trip project/unproject accuracy, look-at orientation, and trauma decay.

## 8. Easing Curves and Analytical Spring-Damper Integrators

Added `engine/include/afterlight/easing.h` and `engine/src/core/easing.c`:

- **31 easing curves (`af_ease`)**: Linear plus In/Out/InOut variants of Quad, Cubic, Quart, Quint, Sine, Expo, Circ, Back, Elastic, and Bounce.
- **Frame-rate-independent exponential damping**: `af_damp`, `af_damp_vec3`, and shortest-arc `af_damp_angle`.
- **Implicit second-order springs**: `af_spring_float` and `af_spring_vec3` supporting critically-damped and under-damped oscillation with unconditional stability across variable timesteps.
- **Verification**: New `afterlight.easing` CTest suite verifies curve endpoints, damping timestep invariance, angle wrapping, and spring convergence/overshoot behavior.

## 9. Time-Scale Controller, Hit-Stop Freeze Frames and Rolling Frame Profiler

Expanded `engine/include/afterlight/simulation.h` and `engine/src/core/simulation.c`:

- **Time controller (`af_time_controller`)**: Supports instant or exponentially blended slow-motion/fast-forward time scaling (`af_time_controller_set_scale`) and real-time impact freeze frames (`af_time_controller_trigger_hit_stop`) with exact partial-frame remainder handling.
- **Rolling frame profiler (`af_frame_profiler`)**: 128-frame ring buffer tracking min, max, average, FPS, P95, P99 frame times, and over-budget frame counts.
- **Verification**: `afterlight.simulation` passes with full coverage of time-scale, hit-stop, smooth blending, and percentile calculations.

## 10. Input Action Buffering, Coyote Timers, Double-Tap and Chord Detection

Expanded `engine/include/afterlight/input.h` and `engine/src/core/input.c`:

- **Input buffer (`af_input_buffer`)**: Buffers action presses over configurable windows (`af_input_buffer_record`, `af_input_buffer_update`, `af_input_buffer_active`, `af_input_buffer_consume`) for responsive jump/dash/attack feel.
- **Coyote timer (`af_coyote_timer`)**: Tracks post-ledge grounded grace periods (`af_coyote_timer_init`, `af_coyote_timer_update`, `af_coyote_timer_active`, `af_coyote_timer_consume`).
- **Double-tap & chords**: Stateful `af_double_tap` detector, `af_input_chord_pressed`, and `af_input_action_pressed`.
- **Verification**: `afterlight.input` passes across all new timing windows, expiration, consumption, and chord scenarios.

## 11. Scene Object Tags, Name/Tag/Children Queries and World Position Helpers

Expanded `engine/include/afterlight/scene.h`, `engine/src/scene/scene.c`, and `engine/src/scene/scene_io.c`:

- **Object tags**: Added optional 32-byte `tag` field on `af_scene_object` with `af_scene_set_object_tag` and backward-compatible optional `"tag"` persistence in v30 scene JSON (omitted when empty).
- **Scene queries**: Added `af_scene_find_by_name`, `af_scene_find_by_tag`, `af_scene_find_children`, and `af_scene_world_position`.
- **Verification**: `afterlight.scene_queries` and `afterlight.scene_io` both pass.

## 12. Scene Object and Hierarchy Deep Duplication

Added `af_scene_duplicate_object` and `af_scene_duplicate_hierarchy` to `engine/include/afterlight/scene.h` and `engine/src/scene/scene.c`:

- **Single duplication**: Clones an object's transform, visibility, material, collider, gameplay, animation, rig, rigid body, tag, and parent link under a fresh object ID.
- **Hierarchy duplication**: Clones an entire parent-child subtree atomically (rolling back on allocation failure) and remaps all internal `parent` and `model.root` references to the cloned IDs.
- **Verification**: `afterlight.scene_queries` verifies both single-node and multi-child subtree duplication with parent/descendant isolation.

## 13. Multi-Hit Scene Raycast, Sphere Sweep, AABB Overlap and Closest-Point Queries

Expanded `engine/include/afterlight/collision.h` and `engine/src/physics/collision.c`:

- **Multi-hit raycast (`af_scene_raycast_all`)**: Returns all matching collider intersections sorted by ascending distance (preserving nearest hits when output capacity is bounded).
- **Sphere sweep (`af_scene_sweep_sphere`)**: Sweeps a sphere against scene colliders with skin tolerance.
- **AABB overlap (`af_scene_overlap_aabb`)**: Tests an axis-aligned query box against box (SAT), sphere, capsule, and mesh colliders.
- **Closest point (`af_scene_closest_point`)**: Computes the nearest surface point and signed distance across all matching scene colliders.
- **Verification**: New `afterlight.spatial_queries` CTest suite passes.

## 14. Atmosphere, Height-Attenuated Fog and Time-of-Day Sky/Sun Presets

Added `engine/include/afterlight/atmosphere.h` and `engine/src/scene/atmosphere.c`:

- **Fog evaluation (`af_fog_settings`)**: Linear, exponential, and squared-exponential distance fog with optional exponential height falloff (`af_fog_evaluate`).
- **Solar time-of-day model (`af_atmosphere_evaluate`)**: Computes sun elevation, azimuth, directional light vector, warm/cool horizon-to-zenith linear colors, ambient fill, exposure, and fog density from hour, latitude, azimuth, and cloudiness.
- **Presets & scene application**: Seven presets (`AF_ATMO_DAWN` through `AF_ATMO_OVERCAST`) and `af_atmosphere_apply_to_scene` for one-call scene lighting and environment updates.
- **Verification**: New `afterlight.atmosphere` CTest suite passes.

## 15. Scene Validation, Dependency Audit and Unused Asset Pruning

Added `engine/include/afterlight/scene_audit.h` and `engine/src/scene/scene_audit.c`:

- **Dependency & integrity audit (`af_scene_audit`)**: Checks scenes for missing mesh, texture, normal-map, metallic-roughness, animation, and environment asset registrations, orphaned parent IDs, zero/non-finite scales, duplicate display names, and unused registered assets.
- **Asset pruning (`af_scene_prune_unused_assets`)**: Scans objects, terrain splat layers, foliage layers, and environment settings, removing unreferenced asset table entries cleanly.
- **Verification**: New `afterlight.scene_audit` CTest suite passes.

## 16. Scene Visibility Layer Masks and Radius Proximity Queries

Expanded `engine/include/afterlight/scene.h`, `engine/src/scene/scene.c`, and `engine/src/scene/scene_io.c`:

- **32-bit layer masks**: Added `layer_mask` (default `UINT32_MAX`) to `af_scene_object` with `af_scene_set_object_layer_mask`, propagated by duplication and persisted optionally as `"layer_mask"` in v30 scene JSON via a generalized `exact_fields_opt` validator.
- **Layer & proximity queries**: Added `af_scene_find_by_layer` and distance-sorted `af_scene_find_in_radius` with layer-mask filtering.
- **Verification**: Both `afterlight.scene_queries` and `afterlight.scene_io` pass.

## 17. Terrain FBM Synthesis, Thermal/Hydraulic Erosion and Terracing

Added `engine/src/scene/landscape_erosion.c` and declarations in `engine/include/afterlight/landscape.h`:

- **FBM & Ridged heightfields (`af_landscape_generate_fbm`)**: Multi-octave Perlin or ridged multifractal terrain generation directly on COW-safe chunk grids.
- **Thermal erosion (`af_landscape_erode_thermal`)**: Iterative talus-angle slump relaxation across chunk seams that preserves mass while smoothing cliffs above the repose angle.
- **Hydraulic erosion (`af_landscape_erode_hydraulic`)**: Deterministic droplet-based erosion and sediment deposition with bilinear height/gradient sampling.
- **Terracing (`af_landscape_terrace`)**: Smooth stepped plateau quantization with configurable step height and sharpness.
- **Verification**: New `afterlight.landscape_erosion` CTest suite passes.

## 18. Terrain Spline Road/River Carving and Splat Layer Painting

Added `af_landscape_carve_spline` to `engine/include/afterlight/landscape.h` and `engine/src/scene/landscape_erosion.c`:

- **Spline grading & carving**: Samples a 3D `af_spline` along its arc length, projects terrain vertices onto the nearest XZ segment, blends heights smoothly across `half_width` + `bank_width` using `af_smoothstep` with a configurable `height_offset` (negative for rivers, zero for graded roads), and optionally paints a splat layer along the carved corridor.
- **Verification**: `afterlight.landscape_erosion` verifies exact bed elevation (`3.0 - 1.5 = 1.5 m`) and splat layer weight assignment along the carved spline.

## 19. Spatial Wind Turbulence and Localized Wind Zones

Expanded `engine/include/afterlight/wind.h` and `engine/src/scene/wind.c`:

- **Downwind-advected turbulence (`af_wind_velocity_at`)**: Adds spatially coherent 3D Perlin gusts along and across the global wind direction.
- **Localized wind zones (`af_wind_zone`)**: Supports directional, radial (push/pull), vortex, and updraft zones with smooth spherical falloff and optional per-zone turbulence via `af_wind_zone_sample` and combined `af_wind_field_sample`.
- **Verification**: `afterlight.wind` passes across all existing physics/persistence checks plus spatial turbulence and all four wind zone types.

## 20. Prefab Batch Spawning: Grid, Spline and Procedural Disk Scatter

Expanded `engine/include/afterlight/prefab.h` and `engine/src/scene/prefab.c`:

- **Grid spawning (`af_prefab_spawn_grid`)**: Instantiates prefabs in an `cols × rows` layout with configurable X/Z spacing.
- **Spline spawning (`af_prefab_spawn_along_spline`)**: Instantiates prefabs evenly by arc length along any `af_spline` with optional tangent yaw alignment.
- **Seeded scatter (`af_prefab_spawn_scatter`)**: Deterministically scatters prefabs across a disk with random yaw and uniform scale range.
- **Verification**: `afterlight.prefab` passes across all single and batch placement helpers.

## 21. Height-Aware Grid and 3D Waypoint Graph A* Pathfinding Engine

Added `engine/include/afterlight/nav.h` and `engine/src/gameplay/nav.c`:

- **Navigation grid (`af_nav_grid`)**: Binary-heap A* on 2D XZ grids with per-cell walkability, traversal cost, Y elevation, diagonal corner-clipping prevention, Bresenham line-of-sight path smoothing, and direct terrain slope baking (`af_nav_grid_bake_landscape`).
- **3D Waypoint graph (`af_nav_graph`)**: Arbitrary weighted directed/bidirectional waypoint graphs with nearest-node lookup and Euclidean-heuristic A*.
- **Verification**: New `afterlight.nav` CTest suite passes.

## 22. Autonomous Steering Behaviors and Flocking (Boids)

Added `engine/include/afterlight/steering.h` and `engine/src/gameplay/steering.c`:

- **Core steering behaviors**: `af_steer_seek`, `af_steer_flee`, `af_steer_arrive`, `af_steer_pursue`, `af_steer_evade`, seeded `af_steer_wander_xz`, `af_steer_follow_spline`, `af_steer_avoid_spheres`, and Reynolds boids `af_steer_flock` (separation, alignment, cohesion).
- **Integration**: `af_steer_integrate` with force/speed clamping and optional XZ-plane locking.
- **Verification**: New `afterlight.steering` CTest suite passes.

## 23. Behavior Tree Runtime and Typed AI Blackboard

Added `engine/include/afterlight/behavior_tree.h` and `engine/src/gameplay/behavior_tree.c`:

- **Typed blackboard (`af_blackboard`)**: Stores up to 64 named `bool`, `int64_t`, `float`, `af_vec3`, and `uint64_t` ID values.
- **Behavior tree (`af_behavior_tree`)**: Composites (`SEQUENCE`, `SELECTOR`, `PARALLEL`), decorators (`INVERTER`, `SUCCEEDER`, `REPEATER`, `COOLDOWN`), `WAIT` timers, and `CONDITION`/`ACTION` leaves with stateful `RUNNING` resumption.
- **Verification**: New `afterlight.behavior_tree` CTest suite passes.

## 24. Physics Trigger Volume Enter/Stay/Exit Event Tracker

Added `engine/include/afterlight/trigger.h` and `engine/src/physics/trigger.c`:

- **Stateful trigger tracking (`af_trigger_tracker`)**: Diffs per-step capsule/sphere trigger overlaps in `af_scene` and emits `AF_TRIGGER_ENTER`, `AF_TRIGGER_STAY`, and `AF_TRIGGER_EXIT` events with accumulated dwell time, automatic compound-part deduplication, and multi-actor support.
- **Verification**: New `afterlight.trigger` CTest suite passes.

## 25. Area-of-Effect Physics: Occluded Explosions, Gravity Wells and Vortex Fields

Added `engine/src/physics/physics_forces.c` and declarations in `engine/include/afterlight/physics.h`:

- **Radial explosions (`af_physics_apply_explosion`)**: Applies quadratic-falloff radial impulses and upward lift to dynamic bodies within radius, with optional `af_scene_raycast` blast-wall occlusion.
- **Gravity wells (`af_physics_apply_gravity_well`)**: Mass-scaled attractive/repulsive radial force fields.
- **Vortex fields (`af_physics_apply_vortex`)**: Axis-aligned tangential swirl + inward pull + vertical lift force fields.
- **Verification**: New `afterlight.physics_forces` CTest suite passes.

## 26. Raycast Suspension Vehicle Physics Controller

Added `engine/include/afterlight/vehicle.h` and `engine/src/physics/vehicle.c`:

- **Multi-wheel raycast suspension (`af_vehicle`)**: Supports up to 8 wheels casting against both scene colliders and `af_landscape` terrain, applying spring-damper suspension forces, longitudinal drive/braking, speed-governed acceleration, lateral tire friction, and handbrake drift reduction directly to an `af_physics` dynamic chassis body.
- **Visual telemetry**: Outputs per-wheel `grounded`, `compression`, `steer_angle`, `spin_angle`, `contact_point`, and `contact_normal`.
- **Verification**: New `afterlight.vehicle` CTest suite verifies 4WD suspension settling, forward acceleration, and steering curvature.

## 27. Projectile Ballistics, Analytical Launch-Arc Solver and Trajectory Prediction

Added `engine/include/afterlight/ballistics.h` and `engine/src/physics/ballistics.c`:

- **Analytical arc solver (`af_ballistics_solve_arc`)**: Closed-form launch velocity and flight time solver for both low (direct) and high (lob/mortar) parabolic arcs.
- **Projectile stepping (`af_projectile_step`)**: Integrates gravity, drag, and wind with midpoint displacement, scene raycast hit detection, and restitution bouncing.
- **Path preview (`af_ballistics_predict_path`)**: Samples predicted trajectory points up to impact for aiming arcs.
- **Verification**: New `afterlight.ballistics` CTest suite passes.

## 28. Character Controller Crouch Headroom, Ledge Mantle Detection and Collision-Safe Dash

Expanded `engine/include/afterlight/character.h` and `engine/src/gameplay/character.c`:

- **Crouch headroom (`af_character_can_stand`)**: Verifies standing capsule clearance before uncrouching.
- **Ledge detection (`af_character_detect_ledge`)**: Combines chest-height wall raycast, top-surface downward probe, slope check, and standing headroom overlap to return exact mantle landing coordinates (`af_ledge_hit`).
- **Collision-safe dash (`af_character_dash`)**: Sweeps an upright capsule along a horizontal dash vector and stops cleanly against walls without tunneling.
- **Verification**: New `afterlight.character_moves` CTest suite passes.

## 29. Third-Person Over-the-Shoulder Camera and Lock-On Targeting

Expanded `engine/include/afterlight/third_person.h` and `engine/src/gameplay/third_person.c`:

- **Over-the-shoulder camera (`af_third_person_camera_shoulder`)**: Sweeps lateral shoulder offset and boom clearance independently against scene geometry, plus clamped sprint/aim FOV kick.
- **Lock-on tracking (`af_third_person_lock_on`)**: Smoothly damps orbit yaw and pitch toward a target world position.
- **Cone target picker (`af_third_person_pick_lock_target`)**: Selects the best tagged visible object inside the camera's forward cone weighted by angle and distance.
- **Verification**: `afterlight.third_person` passes.

## 30. Reusable Inventory, Attribute Modifier Stack and Ability Cooldown Manager

Added `engine/include/afterlight/gameplay_systems.h` and `engine/src/gameplay/gameplay_systems.c`:

- **Inventory (`af_inventory`)**: Slot- and weight-bounded stacking item container (`af_inventory_add`, `af_inventory_remove`, `af_inventory_count`, `af_inventory_total_weight`).
- **Attribute modifiers (`af_stat`)**: Base + additive + multiplicative + post-additive modifier stack with clamping and timed buff expiration (`af_stat_tick`).
- **Multi-charge abilities (`af_ability_set`)**: Cooldown and charge recharge tracker (`af_ability_register`, `af_ability_trigger`, `af_ability_tick`, `af_ability_progress`).
- **Verification**: New `afterlight.gameplay_systems` CTest suite passes.

## 31. Analytical Two-Bone IK, FABRIK Multi-Bone Chain and Look-At Constraints

Added `engine/include/afterlight/ik.h` and `engine/src/animation/ik.c`:

- **Two-bone IK (`af_ik_solve_two_bone`)**: Exact law-of-cosines solver with pole-vector plane control returning solved mid/end positions and world-space delta quaternions.
- **FABRIK (`af_ik_solve_fabrik`)**: Multi-bone iterative chain solver preserving exact bone lengths while anchoring the root.
- **Look-at constraint (`af_ik_look_at_rotation`)**: Angularly clamped aim rotation with blend weight.
- **Verification**: New `afterlight.ik` CTest suite passes.

## 32. Skeletal Animation Bone Masks, Additive Poses and 1D/2D Blend Spaces

Added `engine/include/afterlight/animation_blend.h` and `engine/src/animation/animation_blend.c`:

- **Bone masks (`af_bone_mask`)**: Per-node blending weights with automatic hierarchical subtree tagging (`af_bone_mask_set_subtree`) for upper/lower-body layering.
- **Masked & additive blending**: `af_animation_blend_masked`, `af_animation_pose_make_additive`, and `af_animation_pose_apply_additive` supporting translations, scales, quaternions, and morph weights.
- **1D & 2D blend spaces**: Sorted linear `af_blend_space_1d` and inverse-distance-weighted `af_blend_space_2d` clip blending.
- **Verification**: New `afterlight.animation_blend` CTest suite passes.

## 33. Deterministic CPU 3D Particle System and Billboard Mesh Builder

Added `engine/include/afterlight/particles.h` and `engine/src/gameplay/particles.c`:

- **Emitter framework (`af_particle_system`)**: Seeded Xoshiro256** pool-based 3D particle simulation supporting Point, Sphere, Cone, and Box emitter shapes, continuous rate and one-shot bursts, gravity, drag, wind scaling, 3D Perlin turbulence, and linear size/color/alpha curves over lifetime.
- **Billboard mesh generation (`af_particles_build_billboards`)**: Back-to-front depth-sorted camera-facing quads emitted into an `af_mesh_buffer` directly uploadable via `af_engine_upload_mesh` on both Vulkan and Metal.
- **Verification**: New `afterlight.particles` CTest suite passes.

## 34. Real-Time Audio DSP Effects: Biquad Filters, Stereo Delay and Algorithmic Reverb

Added `engine/include/afterlight/audio_dsp.h` and `engine/src/audio/audio_dsp.c`:

- **Biquad filter (`af_dsp_biquad`)**: Direct-Form II Transposed stereo low-pass, high-pass, band-pass, and notch filters.
- **Feedback delay (`af_dsp_delay`)**: Stereo circular-buffer echo line with configurable delay time, feedback, and wet/dry mix.
- **Algorithmic reverb (`af_dsp_reverb`)**: Stereo-decorrelated 4-comb + 2-allpass Schroeder/Freeverb-style reverb with room size, HF damping, and wet/dry controls.
- **Verification**: New `afterlight.audio_dsp` CTest suite verifies frequency attenuation, exact echo timing, and decorrelated stereo reverb tails.

## 35. Audio Pitch Shifting, Doppler Shift, Acoustic Occlusion and In-Memory PCM Loading

Expanded `engine/include/afterlight/audio.h` and `engine/src/audio/audio.c`:

- **Pitch-shifted playback**: Linear-interpolated fractional-cursor mixing (`pitch` in `[0.25, 4.0]`) via `af_audio_play_pitched`, `af_audio_play_at_pitched`, and live `af_audio_set_loop_pitch` while preserving the fast integer path at `pitch == 1.0`.
- **Doppler & occlusion**: `af_audio_doppler_pitch` computes velocity-based pitch shift; `af_audio_compute_occlusion` raycasts through `af_scene` walls via `af_scene_raycast_all` to attenuate gain exponentially per barrier.
- **In-memory PCM loading**: `af_audio_load_pcm` registers synthesized or procedural 48 kHz stereo float buffers directly into `af_audio`.
- **Verification**: `afterlight.audio` passes.

## 36. Procedural Audio Synthesizer, SFX Presets and 16-Bit PCM WAV Writer

Added `engine/include/afterlight/audio_synth.h` and `engine/src/audio/audio_synth.c`:

- **Synthesizer (`af_synth_generate`)**: Generates 48 kHz stereo audio from Sine, Square, Triangle, Sawtooth, and White Noise oscillators with exponential frequency glide, FM modulation, ADSR envelopes, and optional biquad low-pass shaping.
- **SFX presets (`af_synth_generate_preset`)**: Seven built-in procedural SFX (`CHIME`, `IMPACT`, `FOOTSTEP`, `SPLASH`, `LASER`, `UI_CLICK`, `WIND_WHOOSH`).
- **WAV export & mixer integration**: `af_audio_write_wav` exports standard 16-bit PCM WAV files, and `af_synth_load_into_audio` loads synthesized clips directly into `af_audio`.
- **Verification**: New `afterlight.audio_synth` CTest suite passes.

## 37. Data-Driven Finite State Machine (FSM) Runtime

Added `engine/include/afterlight/fsm.h` and `engine/src/scripting/fsm.c`:

- **State lifecycle (`af_fsm`)**: Named states with `on_enter`, `on_update`, and `on_exit` hooks, `time_in_state`, previous-state history, and transition counters.
- **Transitions**: Priority-sorted transitions supporting named events (`af_fsm_send_event`), boolean guard predicates, automatic `after_seconds` timers, and `AF_FSM_ANY_STATE` wildcard triggers.
- **Verification**: New `afterlight.fsm` CTest suite passes.

## 38. Story Quest and Multi-Objective Tracker with Flag Sync and JSON Persistence

Added `engine/include/afterlight/quest.h` and `engine/src/scripting/quest.c`:

- **Quest & objective tracker (`af_quest_log`)**: Supports prerequisite/reward story flags, counted required and optional objectives, auto-completion on required objective satisfaction, and `af_quest_sync_with_scene` integration with `af_story_flags`.
- **Persistence**: `af_quest_log_save` and `af_quest_log_load` serialize quest states and objective progress cleanly to JSON.
- **Verification**: New `afterlight.quest` CTest suite passes.

## 39. UTF-8 Localization String Tables, Fallback Chains and Placeholder Formatting

Added `engine/include/afterlight/locale.h` and `engine/src/core/locale.c`:

- **String tables (`af_locale`)**: Dynamic UTF-8 key-value tables with JSON loader (`af_locale_load_json`) and fallback locale chaining (`af_locale_set_fallback`).
- **Plurals & formatting**: Plural resolution (`<key>.zero`, `<key>.one`, `<key>.other`) via `af_locale_get_plural` and `{0}`–`{7}` positional substitution via `af_locale_format`.
- **Verification**: New `afterlight.locale` CTest suite passes.

## 40. Deterministic RLE Input Replay Recorder and Binary Persistence

Added `engine/include/afterlight/replay.h` and `engine/src/core/replay.c`:

- **RLE recording (`af_replay_record`)**: Packs `af_input_sample` key/pressed/button bitmasks, gamepad axes, and mouse deltas, coalescing identical consecutive ticks into compact runs alongside RNG seed and fixed-timestep metadata.
- **Playback & persistence**: Random-access `af_replay_sample_at`, `af_replay_seek`, `af_replay_next`, and validated binary `.afreplay` serialization (`af_replay_save`, `af_replay_load`).
- **Verification**: New `afterlight.replay` CTest suite passes.

## 41. Runtime Procedural 2D Texture, Sobel Normal-Map and PBR Channel Generator

Added `engine/include/afterlight/texture_gen.h` and `engine/src/assets/texture_gen.c`:

- **Procedural patterns**: `af_texgen_checker`, `af_texgen_brick`, `af_texgen_fbm`, `af_texgen_worley`, and `af_texgen_wood`, outputting RGBA8 `af_texture_buffer` buffers directly uploadable via `af_engine_upload_texture`.
- **Normal & PBR maps**: 3×3 Sobel height-to-normal generator (`af_texgen_height_to_normal`) with optional seamless wrapping, and glTF metallic-roughness channel packing (`af_texgen_pack_metallic_roughness`).
- **Verification**: New `afterlight.texture_gen` CTest suite passes.

## 42. SAH-Binned 3D BVH Spatial Acceleration Tree

- Added [bvh.h](../engine/include/afterlight/bvh.h) and [bvh.c](../engine/src/geometry/bvh.c) implementing a general-purpose 3D Bounding Volume Hierarchy using a 12-bin Surface Area Heuristic (SAH) splitter with automatic midpoint/median fallback for degenerate distributions.
- Supports building over arbitrary AABB item lists (`af_bvh_build`) or indexed triangle meshes (`af_bvh_build_mesh`), front-to-back ordered raycasting with `best_t` pruning (`af_bvh_raycast_aabb`, `af_bvh_raycast_mesh`), AABB/sphere/frustum range queries (`af_bvh_query_aabb`, `af_bvh_query_sphere`, `af_bvh_query_frustum`), and tree statistics (`af_bvh_stats`).
- Added automated test coverage in [bvh.c](../tests/core/bvh.c) (`afterlight.bvh`) verifying 125-item grid queries, frustum culling, and exact agreement between BVH triangle raycasting and brute-force Möller-Trumbore traversal on a procedural UV sphere.

## 43. Immediate-Mode 3D Debug Draw Geometry Batcher

- Added [debug_draw.h](../engine/include/afterlight/debug_draw.h) and [debug_draw.c](../engine/src/render/debug_draw.c) providing an immediate-mode 3D wireframe debug renderer that queues single-frame or duration-timed segments and expands them into camera-facing triangle ribbons in an `af_mesh_buffer` usable on both Vulkan and Metal pipelines.
- Implemented primitive helpers for lines, rays, arrows, transform axes, AABBs, quaternion-oriented OBBs, circles, spheres, capsules, world grids, and Vulkan/Metal `[0, 1]` depth camera frustums (`af_debug_draw_frustum`).
- Added automated test coverage in [debug_draw.c](../tests/core/debug_draw.c) (`afterlight.debug_draw`) validating lifetime expiration, primitive edge counts, inverted view-projection frustum unprojection, and triangle ribbon mesh generation.

## 44. Color Science, Color Spaces, Kelvin Temperature, Tonemapping & 3D LUTs

- Added [color.h](../engine/include/afterlight/color.h) and [color.c](../engine/src/core/color.c) providing exact IEC 61966-2-1 sRGB/linear conversions, hex/RGBA8 packing, HSV/HSL/Oklab transforms, perceptual Oklab interpolation, Planckian blackbody Kelvin temperature light color (`af_color_from_kelvin`), Rec.709 luminance, WCAG 2.1 contrast ratios, EV exposure stops, Reinhard/ACES/AgX HDR tonemappers, and trilinear 3D color LUT sampling (`af_color_lut3d`).
- Added automated test coverage in [color.c](../tests/core/color.c) (`afterlight.color`) validating hex/u32 round-trips, sRGB/HSV/HSL/Oklab accuracy, Kelvin warm-to-cool ordering, WCAG 21:1 contrast, tonemapper monotonicity, and identity 3D LUT trilinear interpolation.

## 45. Zero-Dependency SHA-256, CRC32 & FNV-1a-64 Integrity Hashing

- Added [hash.h](../engine/include/afterlight/hash.h) and [hash.c](../engine/src/core/hash.c) implementing self-contained FIPS 180-4 SHA-256 (streaming `af_sha256_init/update/final`, one-shot `af_sha256`, file digest `af_sha256_file`, lowercase hex formatting, and constant-time equality), IEEE 802.3 CRC32 (`af_crc32`, `af_crc32_update`), and 64-bit FNV-1a (`af_fnv1a_64`, `af_fnv1a_64_str`).
- Added automated test coverage in [hash.c](../tests/core/hash.c) (`afterlight.hash`) verifying official NIST SHA-256 vectors, irregular chunk streaming, file hashing, the IEEE 802.3 `"123456789"` CRC32 check value, and FNV-1a-64 reference vectors.

## 46. Thread-Safe Structured Ring-Buffer Logger & Diagnostics

- Added [log.h](../engine/include/afterlight/log.h) and [log.c](../engine/src/core/log.c) providing a mutex-synchronized (`SDL_Mutex`) structured logger with `TRACE`/`DEBUG`/`INFO`/`WARN`/`ERROR` severities, custom sink callbacks, category tags, monotonic sequence IDs, per-level counters, and a bounded in-memory ring buffer queryable in chronological order (`af_logger_snapshot`) for editor/debug consoles.
- Added automated test coverage in [log.c](../tests/core/log.c) (`afterlight.log`) verifying minimum-level filtering, ring-buffer wrap-around ordering, category/severity snapshot filtering, sink callbacks, and 4-thread concurrent logging integrity.

## 47. Atomic Checksummed Multi-Slot Save-Game Manager

- Added [save_slot.h](../engine/include/afterlight/save_slot.h) and [save_slot.c](../engine/src/scene/save_slot.c) implementing a portable little-endian binary save-slot envelope (`AFSV` v1) with dual SHA-256 verification (payload digest + full header-and-payload envelope digest), path-traversal slot ID sanitization, atomic `.tmp`-to-primary writes with `.bak` rotation, automatic `.bak` fallback recovery on primary corruption, metadata-only peeking, and newest-first slot directory enumeration via `SDL_EnumerateDirectory`.
- Added automated test coverage in [save_slot.c](../tests/scene/save_slot.c) (`afterlight.save_slot`) verifying slot ID validation, write/read round-trips, newest-first listing, bit-flip corruption detection, and automatic `.bak` rollback recovery.

## 48. Linear Scratch Arena & Generational Handle Slot-Map Allocators

- Added [arena.h](../engine/include/afterlight/arena.h) and [arena.c](../engine/src/core/arena.c) implementing two foundational memory/ID primitives:
  - `af_arena`: pointer-stable chained linear scratch arena supporting arbitrary power-of-two alignment (`af_arena_alloc_aligned`, `af_arena_calloc_aligned`), `af_arena_strdup`, scoped checkpoints (`af_arena_mark`/`af_arena_rewind`), warm block reuse, and `af_arena_reset`.
  - `af_handle_pool`: O(1) auto-growing ABA-safe generational handle allocator (`af_handle` index + non-zero generation counter) with double-free rejection and full invalidation on `af_handle_pool_clear`.
- Added automated test coverage in [arena.c](../tests/core/arena.c) (`afterlight.arena`) validating 64-byte alignment, pointer stability across block growth, checkpoint rewind with warm reuse, and ABA generation safety on recycled handle slots.

## 49. Native `afterlight_agent` & MCP Tools for Scene Audit, Atmosphere & Terrain Erosion

- Extended the native C17 MCP helper ([agent_internal.h](../tools/mcp/agent_internal.h), [agent_scene.c](../tools/mcp/agent_scene.c)) and Python MCP server ([afterlight_mcp.py](../tools/mcp/afterlight_mcp.py)) with three new 0.26 authoring tools wired into undo snapshotting:
  - `scene_audit`: runs `af_scene_audit` with structured issue/summary reporting and optional `prune_unused` cleanup via `af_scene_prune_unused_assets`.
  - `atmosphere_set`: applies any of the 7 sky/sun/exposure presets (`dawn`, `morning`, `noon`, `golden_hour`, `dusk`, `night`, `overcast`) or continuous solar time-of-day (`hour`, `latitude_deg`, `azimuth_deg`, `cloudiness`) directly to a scene.
  - `terrain_erode`: invokes `af_landscape_generate_fbm`, `af_landscape_erode_thermal`, `af_landscape_erode_hydraulic`, or `af_landscape_terrace` on a scene's landscape heightfield.
- Extended [mcp_server.py](../tests/tooling/mcp_server.py) (`afterlight.mcp_server`) to exercise `scene_audit`, `atmosphere_set`, and `terrain_erode` end-to-end through the MCP protocol.

## 50. Unified 0.26 Integration Test Suite & Full Verification Pass

- Added [integration_026.c](../tests/core/integration_026.c) (`afterlight.integration_026`) exercising the 0.26 subsystems end-to-end in a single pipeline: linear scratch arena + generational handle pool, thread-safe ring-buffer logger, procedural UV sphere mesh + SAH-binned BVH raycast + immediate-mode 3D debug draw ribbon mesh, Kelvin/ACES color science, procedural FBM heightmap + Sobel normal map + SHA-256 digest, golden-hour atmosphere preset + FBM/thermal landscape erosion + Catmull-Rom spline road carving + landscape-baked navigation grid A* + scene audit, steering seek + CPU 3D particles + two-bone IK + procedural audio synthesis + biquad DSP filtering, FSM + quest completion + UTF-8 locale formatting + RLE input replay + atomic SHA-256 save-slot persistence.
- Verified all 46 0.26 core/geometry/scene/physics/gameplay/animation/audio/scripting/integration CTest targets, `afterlight.mcp_server`, `afterlight.licensing` (MPL-2.0 SPDX headers and source archive parity), and `scripts/check_dco.py` across all 50 feature commits with zero compiler warnings under `-Wall -Wextra -Wpedantic -Wshadow -Wconversion`.
