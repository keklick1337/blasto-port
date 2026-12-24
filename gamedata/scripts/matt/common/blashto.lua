-- Script blashto (OBJ) of the item COMMON in MATT.
-- Blasto burns to ashes: he turns black, smokes and crumbles to the ground; then a life is lost.
-- Started when he dies in lava or fire, from a flame, or when he sets off the nuke of a bonus switch.
script("blashto", "OBJ", function(self, s)
    s:reserve(1)
    -- Only once at a time.
    if self:signal_script("blashto") ~= 0 then
        return
    end
    self:pause_scripts()
    s:set_script_name("blashto")
    -- The sound of burning; 1550 is the number of this loop, to stop it with.
    self:start_loop_sound("bl01", 51, 1550)
    -- 2000 cuts off what he is saying.
    game.play_event_line(2000, game.get_player_yaw())
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
    self.forward_speed = 0
    game.controls_locked = 1
    if self.gun ~= 0 then
        self.gun.hidden = 1
    end
    -- A stiff, nearly black figure.
    self:freeze_pose()
    self:tint_model(20, 20, 20)
    s:wait(15)
    self:spawn(part.satan)
    -- s[-1]: step of the crumbling. The pieces fall until all lie 180 below his position.
    s[-1] = 0
    while true do
        local step = i32(s[-1] + 4)
        s[-1] = step
        -- Without a result the command leaves the last number, the step, and the loop ends too.
        local all_down = self:shatter_model(1, step, 180) or step
        if all_down ~= 0 then
            break
        end
        s:wait(1)
    end
    self:stop_loop_sound(1550)
    s:wait(15)
    self:stop_script("satan")
    s:wait(15)
    self.hidden = 1
    self:restore_model()
    self:resume_scripts()
    -- 64: he lost in another way than by a shot, a fall or drowning.
    game.request_game_exit(64)
end)

-- Fire and smoke at random places around him, every 3 frames until it is stopped. s[-1]: the emitter of the flames.
function part.satan(self, s)
    s:reserve(1)
    s:set_script_name("satan")
    while true do
        local body_x = self.pos_x
        local smoke_x = i32(body_x + game.random(70) - 35)
        local smoke_z = self.pos_z
        local smoke_y = i32(self.pos_y - 100)
        -- Emitter 27 is smoke, 5 glowing steam.
        game.create_emitter(27, smoke_x, smoke_y, smoke_z + game.random(70) - 35, 8, 0)
        body_x = self.pos_x
        local flame_x = i32(body_x + game.random(70) - 35)
        local body_y = self.pos_y
        local flame_y = i32(body_y - game.random(70))
        local flame_z = self.pos_z
        s[-1] = game.create_emitter(5, flame_x, flame_y, flame_z + game.random(70) - 35, 16, 0)
        game.set_emitter_frames_left(s[-1], 8)
        s:wait(3)
    end
end
