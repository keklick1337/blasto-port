-- Script JELLY (OBJ) of the item COMMON in PATHS.
-- A flying jellyfish (DESERT1, DESRTANT, FORT7, FORT8): much like EYEBOT, but it does not turn its head.
-- From the placement: param_a how it attacks (see DoChase), param_b ten times the height at which it flies, bit 1 of
-- script_int_d: it belongs to a platform. script_int_a to script_int_c: see setupAI; script_int_a is then the height
-- it hovers at.
script("JELLY", "OBJ", function(self, s)
    self:hold_texture("JELLY")
    self:hold_texture("EXP_16BW") -- the grey explosion of its death
    s:call(at("setupAI"))
    if self.script_int_d & 1 == 0 then
        self.collision_mask = 7 -- walls, floors, other actors
    else
        self.collision_mask = 135 -- and floors of platforms
    end
    -- 0x11001B: sees, notices who is near, floor below, turns, runs the animation, hovers.
    self:replace_sense_flags(1114139)
    self:on_event(at("hit"), event.hit)
    self:on_event(part.on_killed, event.killed)
    self:on_event(at("DoChase"), event.player_near, 1)
    self:on_event(at("DoChase"), event.sees_player, 1)
    self:on_event(at("hear"), event.message_received, 1)
    self:on_event(at("falldie"), event.hit)
    self:spawn_sibling(at("DoIdle"))
    self:spawn_sibling(at("hoverfl"), 1, idiv(self.param_b, 10))
    self:spawn("SLINKO", game.get_enemy_sound_bank(), 40, 666) -- hums: sound 40, 666 is only its number
end)

-- It is shot down: bursts (5).
function part.on_killed(self, s)
    self:spawn("death", 5)
end
