-- Script setupAI (OBJ) of the item COMMON in PATHS.
-- The subroutine every enemy begins with: size, health and speed from the character table, then what the placement in
-- the level changes. An enemy that is placed in the level grows in with the effect of the teleporter.
script("setupAI", "OBJ", function(self, s)
    self:apply_character_defaults()
    -- script_int_d, bit 2: it swims or flies. 16777216 (0x1000000) far below = no water at all, far above = everywhere.
    if self.script_int_d & 2 == 0 then
        self.water_y = 16777216
    else
        self.water_y = -16777216
    end
    -- Kind 2: an enemy.
    self.collision_kind = 2
    self:attach_shadow()
    -- Enemies with the same last two digits in param_c warn each other (DoChase, hear).
    self.message_kind = imod(self.param_c, 100)
    -- script_int_a: degrees by which it looks higher or lower.
    self.view_pitch_offset = idiv(i32(self.script_int_a * 4096), 360)
    -- script_int_b, script_int_c: how much farther it sees, and notices without seeing, in steps of 500 (as squares);
    -- negative = less far.
    self.sight_range_squared_bonus = i32(self.script_int_b * 500) * i32(self.script_int_b * 500)
    if self.script_int_b < 0 then
        self.sight_range_squared_bonus = -self.sight_range_squared_bonus
    end
    self.near_range_squared_bonus = i32(self.script_int_c * 500) * i32(self.script_int_c * 500)
    if self.script_int_c < 0 then
        self.near_range_squared_bonus = -self.near_range_squared_bonus
    end
    self:claim_shot_textures(self:get_character_weapon(0))
    self:claim_shot_textures(self:get_character_weapon(1))
    -- Without a creator it is one of the level's own.
    local placed_in_level = b2i(self.creator == 0)
    if placed_in_level ~= 0 then
        self:spawn("tportin", 1)
    end
    return s:ret(placed_in_level)
end)
