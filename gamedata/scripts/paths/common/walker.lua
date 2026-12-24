-- Script walker (OBJ) of the item COMMON in PATHS.
-- The common enemy on foot: pears, ants, arabs and others. Follows its path (DoIdle) until it sees the player, is near
-- him or hears another one's warning, then fights (DoChase). What it looks like and how strong it is comes from its
-- model, how it fights from param_a.
script("walker", "OBJ", function(self, s)
    -- Bit 1 of script_int_d: it stands on a platform. Until that is there it waits unseen in the air at its place.
    if self.script_int_d & 1 ~= 0 then
        self:apply_character_defaults()
        self.hidden = 1
        -- Floors (2) and polygons of other models (128).
        self.collision_mask = self.collision_mask | 130
        s:hold(self.sense_flags)
        s:hold(self.gravity)
        while self.ground_actor == 0 do
            self.pos_x = self.home_pos_x
            self.pos_y = self.home_pos_y
            self.pos_z = self.home_pos_z
            s:wait(1)
        end
        -- object_a: the platform; it begins in its middle.
        self.object_a = self.ground_actor
        self.pos_x = self.object_a.pos_x
        self.pos_y = self.object_a.pos_y
        self.pos_z = self.object_a.pos_z
        self.gravity = s:take()
        self.sense_flags = s:take()
        self.hidden = 0
    end
    s:call(at("setupAI"))
    -- Walls (1), floors (2), actors (4).
    self.collision_mask = 7
    -- Senses: sight 1, near 2, floor 8, turning 16, animation 65536; below 262144: does not leave its floor.
    self:replace_sense_flags(65563)
    self:on_event(at("hit"), event.hit)
    self:on_event(part.on_killed, event.killed)
    self:set_sense_flags(262144)
    self:on_event(at("DoChase"), event.player_near, 1)
    self:on_event(at("DoChase"), event.sees_player, 1)
    self:on_event(at("hear"), event.message_received, 1)
    self:spawn_sibling(at("DoIdle"))
end)

-- Dead. The last hit says how: a common one lets it die with its animation (2), a very strong one (health -100 or
-- less) tears it to pieces (6).
function part.on_killed(self, s)
    game.debug_print("die")
    if -100 < self.health then
        self:spawn("death", 2)
    else
        self:spawn("death", 6)
    end
end
