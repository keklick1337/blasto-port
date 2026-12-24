-- Script ELITE (OBJ) of the item COMMON in PATHS.
-- A guard of Bosc's fortress (FORT1, FORT7, FORT8): like "walker", but weak shots bounce off him (reflect).
-- param_a: how he attacks (see DoChase). script_int_a to script_int_d: see setupAI; bit 1 of script_int_d: he stands
-- on a platform.
script("ELITE", "OBJ", function(self, s)
    if self.script_int_d & 1 ~= 0 then
        -- Stays invisible at his place until the platform comes below him, then stands in its middle.
        self:apply_character_defaults()
        self.hidden = 1
        self.collision_mask = self.collision_mask | 130 -- floors, also those of platforms
        s:hold(self.sense_flags)
        s:hold(self.gravity)
        while self.ground_actor == 0 do
            self.pos_x = self.home_pos_x
            self.pos_y = self.home_pos_y
            self.pos_z = self.home_pos_z
            s:wait(1)
        end
        self.object_a = self.ground_actor
        self.pos_x = self.object_a.pos_x
        self.pos_y = self.object_a.pos_y
        self.pos_z = self.object_a.pos_z
        self.gravity = s:take()
        self.sense_flags = s:take()
        self.hidden = 0
    end
    s:call(at("setupAI"))
    self.collision_mask = 7 -- walls, floors, other actors
    self:replace_sense_flags(65563) -- 0x1001B: sees, notices who is near, floor below, turns, runs the animation
    self:spawn("reflect")
    self:on_event(part.on_killed, event.killed)
    self:set_sense_flags(262144) -- keeps to his ground
    self:on_event(at("DoChase"), event.player_near, 1)
    self:on_event(at("DoChase"), event.sees_player, 1)
    self:on_event(at("hear"), event.message_received, 1)
    self:spawn_sibling(at("DoIdle"))
end)

-- He is dead: falls over (2), or bursts (6) when the last hit took far more health than he had.
function part.on_killed(self, s)
    if -100 < self.health then
        self:spawn("death", 2)
    else
        self:spawn("death", 6)
    end
end
