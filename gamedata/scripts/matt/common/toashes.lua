-- Script toashes (OBJ) of the item COMMON in MATT.
-- An enemy that was burnt to death: he turns black, stands for a second and falls into ashes. Started by the game.
-- s[-2]: 1 = the simple way, because too many costly effects run already. s[-1]: how fast the pieces fall.
script("toashes", "OBJ", function(self, s)
    s:reserve(2)
    -- The simple way: black splinters, and he is gone.
    if s[-2] ~= 0 then
        game.set_emitter_color(game.create_emitter(8, self.pos_x, self.pos_y, self.pos_z, 16, 0), 5, 5, 5)
        self:remove_self_with_respawn(-1)
        return
    end
    self:pause_scripts()
    self.damage = 0
    self:turn_to_yaw(self.rot_y)
    -- Flag 0x10000: chgshot has given it the glows of a charged gun, which have to go.
    if self.flags & 65536 ~= 0 then
        game.destroy_billboards(self.billboards)
        self.billboards = 0
    end
    -- 128: no shot into the head any more. Nobody collides with him, and weak shots no longer bounce off (flag 1).
    self.flags = self.flags | 128
    self.collision_kind = 0
    self.collision_mask = 0
    self:set_actor_flags(self:get_actor_flags() & -2)
    self.floor_found = 0
    self:freeze_pose()
    -- Nearly black.
    self:tint_model(50, 50, 50)
    s:wait(2)
    s:stop_other_scripts()
    self:remove_all_triggers()
    s:set_script_name("die")
    -- 1550 is our number for the sound.
    self:start_loop_sound("bl01", 51, 1550)
    self:set_respawn_delay(-1)
    self:replace_sense_flags(0)
    self.forward_speed = 0
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
    -- He may have been in the air.
    self:spawn(at("fall"))
    s:wait(30)
    self.floor_found = 0
    s[-1] = 0
    game.create_emitter(27, self.pos_x, self.pos_y - 100, self.pos_z, 16, 0)
    game.create_emitter(5, self.pos_x, self.pos_y, self.pos_z, 16, 0)
    -- The pieces fall until all lie on the ground, 180 below his position.
    while true do
        local fall_speed = i32(s[-1] + 8)
        s[-1] = fall_speed
        local finished = self:shatter_model(1, fall_speed, 180) or fall_speed
        if finished ~= 0 then
            break
        end
        s:wait(1)
    end
    self:stop_loop_sound(1550)
    s:wait(30)
    self:remove_self_with_respawn(-1)
end)
