-- Script DEFMINE (OBJ) of the item COMMON in MATT.
-- The flying mines MINE, MINE1 and MINE2 go on here after they have set their damage and their kind. The mine sways for
-- a moment, turns to the player, swings out in a curve and then hunts him as the mines of the turrets do (spat).
-- script_int_c: kind 0 to 2, the higher the faster it turns and flies. script_int_a: 1 or -1, the side it turns to at a
-- wall (used by spat).
script("DEFMINE", "OBJ", function(self, s)
    s:reserve(2)
    -- Flag 2: dies by its own script, not by ice, fire or a nuke.
    self:set_actor_flags(2 | self:get_actor_flags())
    while game.scripts_blocked ~= 0 do
        s:wait(100)
    end
    self.script_int_a = 1
    s:set_script_name("main")
    self:on_event(at("spat", "on_hit"), event.hit, 1)
    self:on_event(at("spat", "on_touched_wall"), event.touched_wall)
    self:on_event(at("spat", "on_killed"), event.killed)
    self:set_actor_flags(2 | self:get_actor_flags())
    self.width = 400
    self.height = 200
    self.depth = 400
    self.bottom_offset = sar(self.height, 1)
    self:enable_sense_update()
    self.no_object_collision = 1
    -- Mask 5: walls and other actors. Kind 16384: a mine. A drag of 1 (of 4096) keeps next to nothing of its speed.
    self.collision_mask = 5
    self.collision_kind = 16384
    self.drag_x = 1
    self.drag_y = 1
    self.drag_z = 1
    self.gravity = 0
    self.health = 1000
    -- Sense 16: turns to its target.
    self:set_sense_flags(16)
    -- Has no effect: it is set anew two lines below.
    self.script_short_a = 256 * (game.game_time + self.script_short_c * 2 & 15)
    self.object_a = game.player
    -- First phase, 10 to 19 frames: sways up and down and sideways.
    -- script_short_a: frames left, script_short_b: angle, script_int_b: how fast the angle grows.
    self.script_short_a = 10 + game.random(10)
    self.script_int_b = 64 + game.random(64)
    self.script_short_b = game.random(4096)
    while true do
        local frames_left = self.script_short_a
        self.script_short_a = self.script_short_a - 1
        if frames_left == 0 then
            break
        end
        self.script_short_b = self.script_short_b + self.script_int_b
        self.vel_y = sar(game.sine(self.script_short_b), 7)
        self.local_vel_x = sar(game.sine(sar(self.script_short_b, 1)), 5)
        s:wait(1)
    end
    -- Second phase: turns to the player while the movement to the side dies away.
    self:turn_to_player()
    self:set_turn_divisor(4)
    while math.abs(self.local_vel_x) > 4 do
        self.local_vel_x = self.local_vel_x - sar(self.local_vel_x, 2)
        s:wait(1)
    end
    s:wait(3)
    -- Third phase: one swing to the left or right, first back and then forward.
    -- script_short_a: speed to the side, script_short_b: speed back, s[-2]: angle, s[-1]: how fast the angle grows.
    self:set_turn_divisor(56 - 8 * self.script_int_c)
    self.script_short_a = 150 + game.random(150)
    if game.random(2) ~= 0 then
        self.script_short_a = self.script_short_a * -1
    end
    self.script_short_b = game.random(300)
    s[-1] = 70 + game.random(70)
    s[-2] = 0
    -- Half a turn of the sine: faster and slower again.
    while s[-2] < 2048 do
        local angle = i32(s[-2] + s[-1])
        s[-2] = angle
        local side_sine = game.sine(angle)
        self.local_vel_x = sar(i32(side_sine * self.script_short_a), 12)
        if s[-2] < 1536 then
            local back_sine = game.sine(s[-2] << 1)
            self.forward_speed = -sar(i32(back_sine * self.script_short_b), 12)
        end
        s:wait(1)
    end
    self.local_vel_x = 0
    self:spawn(at("spat", "chase_player"))
end)
