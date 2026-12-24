-- Script reflect (OBJ) of the item COMMON in MATT.
-- On an armoured enemy (ELITE, TANK): weak shots bounce off. Flag 1 is what the game looks at when a shot hits.
script("reflect", "OBJ", function(self, s)
    self:on_event("hit2", event.hit)
    self:set_actor_flags(self:get_actor_flags() | 1)
end)
