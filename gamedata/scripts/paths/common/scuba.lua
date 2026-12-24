-- Script SCUBA (OBJ) of the item COMMON in PATHS.
-- An alien diver under water (DESRTSWM, CITY3). Also the second life of a diver on the shore (SCUBALD) who has jumped
-- in. Swims on its path until it sees the player or is hit, then fights as param_a says.
script("SCUBA", "OBJ", function(self, s)
    -- script_int_d, bit 2: it swims.
    self.script_int_d = self.script_int_d | 2
    s:call(at("setupAI"))
    -- Collides with walls (1), floors (2) and actors (4).
    self.collision_mask = 7
    -- Senses: sight 1, near 2, turning 16, water 128, animation 65536, does not leave the water 262144.
    self:replace_sense_flags(327827)
    -- param_a: the way it fights (DoChase), 8 = shoots and dodges to both sides (toside).
    if self.param_a == 0 then
        self.param_a = 8
    end
    self:on_event(at("hit"), event.hit)
    self:on_event(part.on_killed, event.killed)
    self:on_event(at("DoChase"), event.player_near)
    self:on_event(at("DoChase"), event.sees_player)
    self:on_event(at("hear"), event.message_received, 1)
    -- shot_code 3501: the mark of one that comes from SCUBALD. It has seen the player already.
    if self.shot_code ~= 3501 then
        self:spawn_sibling(at("DoIdle"))
    elseif self.health <= 0 then
        self:spawn_sibling(part.on_killed)
    else
        self:spawn_sibling(at("DoChase"))
    end
    self:spawn_sibling(at("swim"))
end)

-- Death 6: it bursts into pieces in green smoke.
function part.on_killed(self, s)
    self:spawn("death", 6)
end
