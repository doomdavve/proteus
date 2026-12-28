-- What a village lets a well-known sailor have, in the format of scene.work.boats.
-- PLAN B is steadier than she is fast: about 24 knots, and room behind the wheelhouse. She turns
-- like the cabin boat; a longer support_fore makes her stiff, and a wider support_across lean.
return {
  { id = "plan_b", model = "workboat", length = 9.4, beam = 3.2, name = "PLAN B",
    hull = { 196, 58, 44 }, deck = { 206, 172, 118 },
    trim = { 250, 240, 214 },
    handling = { thrust = 5.5, yaw_inertia = 4, support_fore = 2.6, support_across = .9,
      pitch_inertia = 6.5, roll_inertia = 1.2, engine_arm = 3.9, lateral_grip = .8,
      max_engine_angle = .62, wake_scale = 1.3, planing = { enter = 7.5, exit = 6 } } }
}
