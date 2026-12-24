-- Script PEARFLL (OBJ) of the item COMMON in PATHS.
-- The two pears on the roof of DES2CIT that the whirlwind takes along before it takes Blasto. They cannot be killed.
-- VORTEXO puts itself into the shared value VORTEX, number param_b; then this pear flies up into the whirlwind,
-- shrinks and is gone for good.
script("PEARFLL", "OBJ", function(self, s)
    s:call(at("setupAI"))
    self.health = 6000
    -- Flag 2: not frozen, burnt or turned to ashes.
    self.flags = self.flags | 2
    self.gravity = 0
    -- Sense 65536: only the animation runs.
    self:replace_sense_flags(65536)
    self:set_anim(0)
    self:on_event(part.on_shared_value_changed, event.shared_value_changed, 1)
    self:on_event(part.on_hit, event.hit, 1)
    s:set_script_name("control")
    -- Until then it stays where it was placed.
    while true do
        self.pos_x = game.approach(self.pos_x, self.home_pos_x, 2000)
        self.pos_z = game.approach(self.pos_z, self.home_pos_z, 2000)
        s:wait(1)
    end
end)

-- Every hit is healed at once.
function part.on_hit(self, s)
    self.health = 6000
end

-- Any shared value of the level has changed: is it the whirlwind that calls this pear?
function part.on_shared_value_changed(self, s)
    -- s[-1]: the actor VORTEXO, 0 = not yet.
    s:reserve(1)
    s[-1] = 0
    local found
    found, s[-1] = self:get_shared_value("VORTEX", self.param_b)
    if found == 0 then
        s[-1] = 0
    end
    if s[-1] == 0 then
        return
    end
    -- Back to 0, or the next change of any value would start all this again.
    self:set_shared_value("VORTEX", self.param_b, 0)
    self:stop_script("control")
    self:spawn_sibling(part.play_lift_off_anims, 5)
    -- vector_a: where it stands, vector_b: the upper end of the whirlwind, taken over from VORTEXO.
    self.vector_a_x = self.pos_x
    self.vector_a_y = self.pos_y
    self.vector_a_z = self.pos_z
    self.object_a = s[-1]
    self.vector_b_x = self.object_a.vector_b_x
    self.vector_b_y = self.object_a.vector_b_y
    self.vector_b_z = self.object_a.vector_b_z
    -- Three seconds (90 ticks) up; script_short_a counts the ticks.
    self.script_short_a = 0
    while true do
        local still_flying = b2i(self.script_short_a < 90)
        self.script_short_a = self.script_short_a + 1
        if still_flying == 0 then
            break
        end
        self.pos_x, self.pos_y, self.pos_z = game.interpolate_vector(self.vector_a_x, self.vector_a_y, self.vector_a_z, self.vector_b_x, self.vector_b_y, self.vector_b_z, self.script_short_a, 90)
        s:wait(1)
    end
    -- Two seconds at the upper end while it shrinks to nothing (scale 4096 = 1.0); script_short_a counts down.
    self.script_short_a = 60
    while true do
        local ticks_left = self.script_short_a
        self.script_short_a = self.script_short_a - 1
        if ticks_left == 0 then
            break
        end
        self.pos_x, self.pos_y, self.pos_z = game.interpolate_vector(self.vector_a_x, self.vector_a_y, self.vector_a_z, self.vector_b_x, self.vector_b_y, self.vector_b_z, 60, 60)
        local scale = idiv(4096 * self.script_short_a, 60)
        self.scale_x = scale
        self.scale_y = scale
        self.scale_z = scale
        s:wait(1)
    end
    -- -1: it never comes back.
    self:remove_self_with_respawn(-1)
end

-- Runs beside the flight: after s[-1] ticks animation 0 once to its end, then 1.
function part.play_lift_off_anims(self, s)
    s:reserve(1)
    s:wait(s[-1])
    self:set_anim(0)
    self:wait_anim_finished()
    self:set_anim(1)
end
