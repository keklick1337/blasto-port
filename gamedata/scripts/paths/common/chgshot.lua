-- Script chgshot (OBJ) of the item COMMON in PATHS.
-- An enemy charges his gun for about a second and then fires a big, fast shot. "shoot" starts it as its child and
-- waits for its signal. Three glows grow at the muzzle, their numbers are packed into the field billboards.
-- s[-12] to s[-10]: the muzzle seen from the enemy, 200 further ahead. s[-9] to s[-7]: the same place in the world.
-- s[-6]: tick of the charging, 0 to 34. s[-5]: colour of his weapon, s[-4]: colour at the end, both red, green, blue
-- in the upper three bytes. s[-3], s[-2], s[-1]: flare, charging and charge, the three glows.
script("chgshot", "OBJ", function(self, s)
    local glow, previous_object_a
    s:reserve(12)
    if self.billboards ~= 0 then
        return -- charges already
    end
    s:set_script_name("chgshot")
    self:set_anim(20) -- charges
    s:wait(10)
    self:spawn_sibling(part.monitor)
    s[-12], s[-11], s[-10] = self:get_character_muzzle(0)
    game.debug_print("chrgup ", s[-12], s[-11], s[-10])
    self.flags = self.flags | 65536 -- has glows, which "death" has to remove
    s[-10] = s[-10] + 200
    s[-9] = s[-12]
    s[-8] = s[-11]
    s[-7] = s[-10]
    s[-9], s[-8], s[-7] = self:local_to_world(s[-9], s[-8], s[-7], 1)
    glow = self:create_billboard(4, s[-9], s[-8], s[-7], 0)
    self.billboards = glow
    s[-3] = glow
    glow = self:create_billboard(7, s[-9], s[-8], s[-7], 0)
    s[-2] = glow
    self.billboards = self.billboards | i32(glow << 8)
    glow = self:create_billboard(6, s[-9], s[-8], s[-7], 0)
    s[-1] = glow
    self.billboards = self.billboards | i32(glow << 16)
    s[-5] = self:get_character_weapon(0)
    if s[-5] & -256 == 0 then
        s[-5] = 9868800 -- 0x969600: no colour of its own, then 0, 150, 150
    end
    s[-4] = 842196480 -- 0x3232E600: 50, 50, 230
    s[-6] = 0
    while s[-6] < 35 and self.health > 0 do
        -- The glows stay at the muzzle and change their colour.
        s[-9] = s[-12]
        s[-8] = s[-11]
        s[-7] = s[-10]
        s[-9], s[-8], s[-7] = self:local_to_world(s[-9], s[-8], s[-7], 1)
        game.set_billboard_pos(s[-3], s[-9], s[-8], s[-7])
        game.set_billboard_pos(s[-2], s[-9], s[-8], s[-7])
        game.set_billboard_pos(s[-1], s[-9], s[-8], s[-7])
        game.blend_light_colors(s[-5], s[-4], s[-6] * 2, 35, self.billboards)
        s[-6] = s[-6] + 1
        s:wait(1)
    end
    self:set_anim(21) -- fires
    s:wait(6)
    previous_object_a = self.object_a
    -- Shot kind 19 (a short bolt) in the colour of s[-4], twice as fast as usual.
    self.object_a = self:fire_shot_from_bone_offset(0, 19 | s[-4], s[-12], s[-11], s[-10])
    self.object_a.vel_x = self.object_a.vel_x * 2
    self.object_a.vel_y = self.object_a.vel_y * 2
    self.object_a.vel_z = self.object_a.vel_z * 2
    self.object_a.damage = 6000 -- all of Blasto's health
    self.object_a.flags = self.object_a.flags | 32
    game.destroy_billboards(self.billboards)
    self.billboards = 0
    self.flags = self.flags & -65537
    self:stop_script("monitor")
    self.object_a = previous_object_a
    self:wait_anim_finished()
    s:signal_parent_script()
end)

-- Runs beside it: when another animation comes between (he is hit or dies), the charging ends without a shot.
function part.monitor(self, s)
    s:set_script_name("monitor")
    while self.anim_id == 21 or self.anim_id == 20 do
        s:wait(2)
    end
    self:stop_script("chgshot")
    s:signal_parent_script()
    game.destroy_billboards(self.billboards)
    self.billboards = 0
    self.flags = self.flags & -65537
end
