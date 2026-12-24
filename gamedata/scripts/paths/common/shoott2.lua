-- Script shoott2 (OBJ) of the item COMMON in PATHS.
-- The same as shoott with the other pair of animations, for a second gun. Nothing in the game starts it.
script("shoott2", "OBJ", function(self, s)
    -- s[-5]: ticks between two shots, s[-4]: weapon of the character, 0 or 1.
    -- s[-3], s[-2], s[-1]: where its muzzle is, x, y, z from the bone.
    s:reserve(5)
    s:set_script_name("shoott2")
    while true do
        s:wait(s[-5])
        s[-3], s[-2], s[-1] = self:get_character_muzzle(s[-4])
        -- script_short_a: 2 = after the player (DoChase).
        if self.script_short_a == 2 then
            -- Animation 6: raises the gun, 13: shoots.
            self:set_anim(6)
            self:wait_anim_finished()
            self:set_anim(13)
            local weapon = self:get_character_weapon(s[-4])
            -- shot_parameter: the bone the shot comes from.
            self:fire_shot_from_bone_offset(self.shot_parameter, weapon, s[-3], s[-2], s[-1])
        end
    end
end)
