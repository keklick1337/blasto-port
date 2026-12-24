-- Script theShip (OBJ) of the item ShipCam in MATT.
-- The beginning of the game (SPORT1): Blasto's rocket (model ROCKET1, script SHIP) comes down and lands, watched by the
-- camera ShipCam. It is played once; the shared value BLASTO tells that it has been seen.
--   object_a        the camera
--   script_short_c  speed of the rocket
--   shot_code       ticks until it lands
--   vector_d        the landing place, not used here
script("theShip", "OBJ", function(self, s)
    local found, _
    s:reserve(1)
    self:replace_sense_flags(131072)
    s:set_script_name("scene")
    self.object_a = self:spawn_actor("", "shipCam")
    -- Mark 2: where Blasto gets out, for the camera's script. Mark 1: where the flight begins. Mark 0: where it ends.
    _, self.object_a.vector_c_x, self.object_a.vector_c_y, self.object_a.vector_c_z = self:get_mark_of_model(2)
    _, self.pos_x, self.pos_y, self.pos_z = self:get_mark_of_model(1)
    _, self.vector_d_x, self.vector_d_y, self.vector_d_z = self:get_mark_of_model(0)
    -- Not before the title of the level is gone.
    while game.title_state ~= 0 do
        s:wait(2)
    end
    self.script_short_c = 1200
    self:spawn(part.shake_picture)
    while true do
        local ticks_to_landing = self:move_to_mark_of_model(0, self.script_short_c)
        self.shot_code = ticks_to_landing
        if ticks_to_landing == 0 then
            break
        end
        -- Brakes when it is less than 20 ticks away, from 1200 down to 100.
        if self.shot_code <= 20 and self.script_short_c > 100 then
            self.script_short_c = self.script_short_c - 50
        end
        s:wait(1)
    end
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
    self:spawn(part.smoke, 5, 16)
    found, s[-1] = self:get_shared_value("BLASTO", 0)
    if found == 0 then
        self:create_shared_value("BLASTO", 0, 1)
    end
    -- Event 30: now the camera's script lets Blasto get out.
    local camera = s:with(self.object_a)
    camera:raise_event(30)
    _ = s:end_with()
    self:clear_sense_flags(131072)
end)

-- Shakes the picture while the rocket comes: stronger and stronger for 40 ticks, then a bang, and weaker again.
-- s[-8]: ticks, down and up again; s[-7], s[-6], s[-5] and s[-2]: place and direction of the camera without shaking;
-- s[-3]: width of the shaking, s[-4]: how far off it is this time (between minus and plus half of the width).
function part.shake_picture(self, s)
    s:reserve(8)
    s[-8] = 40
    s[-7] = game.camera_pos_x
    s[-6] = game.camera_pos_y
    s[-5] = game.camera_pos_z
    s[-2] = game.camera_rot_y
    while true do
        local ticks_left = s[-8]
        s[-8] = s[-8] - 1
        if ticks_left == 0 then
            break
        end
        s[-3] = i32(40 - s[-8]) * 4
        local shake_x = game.random(s[-3])
        s[-4] = shake_x - sar(s[-3], 1)
        game.camera_pos_x = s[-7] + s[-4]
        local shake_y = game.random(s[-3])
        s[-4] = shake_y - sar(s[-3], 1)
        game.camera_pos_y = s[-6] + s[-4]
        local shake_z = game.random(s[-3])
        s[-4] = shake_z - sar(s[-3], 1)
        game.camera_pos_z = s[-5] + s[-4]
        local shake_yaw = game.random(sar(s[-3], 2))
        s[-4] = shake_yaw - sar(s[-3], 3)
        game.camera_rot_y = s[-2] + s[-4]
        s:wait(1)
    end
    -- The roar of the engine (begun by the script SHIP) stops, and sound 3 is heard once at the note 60; then it gets
    -- its usual note back.
    game.stop_sound("bl01", 40)
    game.slide_sound_pitch("amfx", 3, 60, 0, 2)
    game.play_sound_with_volume("amfx", 3, 20)
    game.slide_sound_pitch("amfx", 3, -1, 0, 2)
    self:spawn(part.smoke, 1, 8)
    while true do
        local still_shaking = b2i(s[-8] < 40)
        s[-8] = s[-8] + 1
        if still_shaking == 0 then
            break
        end
        s[-3] = i32(42 - s[-8]) * 4
        local fading_x = game.random(s[-3])
        s[-4] = fading_x - sar(s[-3], 1)
        game.camera_pos_x = s[-7] + s[-4]
        local fading_y = game.random(s[-3])
        s[-4] = fading_y - sar(s[-3], 1)
        game.camera_pos_y = s[-6] + s[-4]
        local fading_z = game.random(s[-3])
        s[-4] = fading_z - sar(s[-3], 1)
        game.camera_pos_z = s[-5] + s[-4]
        local fading_yaw = game.random(sar(s[-3], 2))
        s[-4] = fading_yaw - sar(s[-3], 3)
        game.camera_rot_y = s[-2] + s[-4]
        s:wait(1)
    end
    game.camera_pos_x = s[-7]
    game.camera_pos_y = s[-6]
    game.camera_pos_z = s[-5]
    game.camera_rot_y = s[-2]
end

-- Smoke from the engine, for as long as the rocket is there. s[-5]: ticks between two clouds, s[-4]: parts of a cloud;
-- s[-3], s[-2], s[-1]: place of the engine, counted from the rocket and turned with it.
function part.smoke(self, s)
    s:reserve(5)
    self:stop_script("smoke")
    s:set_script_name("smoke")
    s[-3] = 0
    s[-2] = 450
    s[-1] = -3900
    s[-3], s[-2], s[-1] = self:local_to_world(s[-3], s[-2], s[-1], 0)
    while true do
        -- Up to 30 beside the engine.
        local corner_x = i32(self.pos_x + s[-3] - 30)
        local cloud_x = i32(corner_x + game.random(60))
        local corner_z = i32(self.pos_z + s[-1] - 30)
        local cloud_y = i32(self.pos_y + s[-2])
        local cloud_z = i32(corner_z + game.random(60))
        game.create_emitter(27, cloud_x, cloud_y, cloud_z, s[-4], 260)
        s:wait(s[-5])
    end
end
