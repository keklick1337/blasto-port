-- Script EYEBOT (OBJ) of the item COMMON in PATHS.
-- A flying robot eye, the most common enemy of the space port, the city, the spire and the fortress. It hovers, looks
-- about and shoots.
-- From the placement: param_a how it attacks (see DoChase, 8 if it is 0), param_b ten times the height at which it
-- flies, bit 1 of script_int_d: it belongs to a platform. script_int_a to script_int_c: see setupAI; script_int_a is
-- then the height it hovers at.
script("EYEBOT", "OBJ", function(self, s)
    s:call(at("setupAI"))
    self.bottom_offset = idiv(self.height, 2) -- its position is the middle of the body
    self:hold_texture("EYEBOT")
    if self.script_int_d & 1 == 0 then
        self.collision_mask = 7 -- walls, floors, other actors
    else
        self.collision_mask = 135 -- and floors of platforms
    end
    -- 0x11003B: sees, notices who is near, floor below, turns, turns its eye, runs the animation, hovers.
    self:set_sense_flags(1114171)
    if self.param_a == 0 then
        self.param_a = 8
    end
    self:set_look_bone(3)
    self:set_look_divisor(10)
    self.shot_parameter = 3 -- the bone it shoots from
    self:on_event(at("hit"), event.hit)
    self:on_event(part.on_killed, event.killed)
    self:on_event(at("DoChase"), event.player_near, 1)
    self:on_event(at("DoChase"), event.sees_player, 1)
    self:on_event(at("hear"), event.message_received, 1)
    self:on_event(at("falldie"), event.hit)
    self:spawn_sibling(at("DoIdle"))
    self:spawn_sibling(at("hoverfl"), 1, idiv(self.param_b, 10))
    self:spawn_sibling(at("lookat1"), 700)
    if self:is_model_named("EYEBOT") ~= 0 then
        self:spawn_sibling(at("shoott"), 100, 0) -- this model also shoots every 100 ticks
    end
    self:spawn("blink")
    self:spawn("SLINKO", game.get_enemy_sound_bank(), 20, 666) -- hums: sound 20, 666 is only its number
end)

-- It is shot down: bursts into pieces (16).
function part.on_killed(self, s)
    self:spawn("death", 16)
end
