-- Script GoHome (OBJ) of the item COMMON in PATHS.
-- Runs beside DoChase: when the enemy has come 10000 away from his place (100000000 is the square), he gives up and
-- walks home. script_short_a: 5 = goes home.
script("GoHome", "OBJ", function(self, s)
    s:set_script_name("gohome")
    while self:distance_squared_to_point(self.home_pos_x, self.home_pos_y, self.home_pos_z) < 100000000 do
        s:wait(30)
    end
    self.script_short_a = 5
    self:turn_to_point(self.home_pos_x, self.home_pos_y, self.home_pos_z)
    self.collision_mask = self.collision_mask | 1 -- walls stop him
    self:set_anim(11) -- walks
    self:spawn_sibling(at("DoIdle")) -- stops the attack
    s:wait(30)
    -- After a second he looks for Blasto again, as if he had not noticed him yet.
    self:set_sense_flags(3)
    self.sense_results = self.sense_results & -8
end)
