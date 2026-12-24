-- Script deflect (OBJ) of the item COMMON in MATT.
-- Makes an actor proof against weak shots: the script DEFLECT runs at every hit, and flag 1 tells the game that such
-- shots do no damage. Used by the saucers and the big flying eye.
script("deflect", "OBJ", function(self, s)
    self:on_event(at("DEFLECT"), event.hit)
    self:set_actor_flags(self:get_actor_flags() | 1)
end)
