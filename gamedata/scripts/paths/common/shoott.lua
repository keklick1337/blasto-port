-- Script shoott (OBJ) of the item COMMON in PATHS.
-- Shooting by the clock, beside whatever else the enemy does: eyebots (EYEBOT) and the spider (SPIDERM) start it with
-- a shot every 100 ticks from weapon 0. Shoots only while the enemy is after the player.
script("shoott", "OBJ", function(self, s)
    -- s[-5]: ticks between two shots, s[-4]: weapon of the character, 0 or 1.
    -- s[-3], s[-2], s[-1]: where its muzzle is, x, y, z from the bone.
    s:reserve(5)
    s:set_script_name("shoott")
    while true do
        s:wait(s[-5])
        s[-3], s[-2], s[-1] = self:get_character_muzzle(s[-4])
        -- script_short_a: 2 = after the player (DoChase).
        if self.script_short_a == 2 then
            -- Animation 5: raises the gun, 12: shoots.
            self:set_anim(5)
            self:wait_anim_finished()
            self:set_anim(12)
            local weapon = self:get_character_weapon(s[-4])
            -- shot_parameter: the bone the shot comes from.
            self:fire_shot_from_bone_offset(self.shot_parameter, weapon, s[-3], s[-2], s[-1])
        end
    end
end)
