-- Script DEFLECT (OBJ) of the item COMMON in MATT.
-- Weak shots bounce off this actor. It runs when the actor is hit (deflect sets that up for the saucers and the flying
-- eye): the rapid gun and the uncharged pistol do nothing, every stronger shot raises event.script_40 with the place
-- of the hit, and the actor's own script takes the damage from there.
-- s[-1]: who hit it.
script("DEFLECT", "OBJ", function(self, s)
    s:reserve(1)
    s:push(s[-1])
    s:call(part.bounce_weak_shot, 1)
    local strong_hit = s.result
    if strong_hit ~= 0 then
        -- object_a is used only for a moment to get at the position of the shot.
        local kept_object = self.object_a
        self.object_a = s[-1]
        self:raise_event(event.script_40, self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z)
        self.object_a = kept_object
    end
    self:on_event(at("DEFLECT"), event.hit)
end)

-- Subroutine. s[-1]: who hit the actor. Gives 1 for a strong shot, 0 for a weak one, which it sends back, and for
-- everything that is no shot. object_a is kept aside meanwhile.
function part.bounce_weak_shot(self, s)
    local _
    s:reserve(1)
    local kept_object = self.object_a
    self.object_a = s[-1]
    -- 4612 = 0x1204: shot of the player (4), blast (0x200), or a shot at its end (0x1000).
    local is_shot = self.object_a.collision_kind & 4612 ~= 0
    s:hold(kept_object)
    if not is_shot then
        self.object_a = s:take()
        return s:ret(0)
    end
    -- Lowest byte: the weapon, 2 rapid gun, 1 pistol. Next byte: its charge.
    if self.object_a.shot_code & 255 ~= 2 and (self.object_a.shot_code & 255 ~= 1 or self.object_a.shot_code & 65280 ~= 0) then
        self.object_a = s:take()
        return s:ret(1)
    end
    -- 30 is event.deflected: the shot flies off to the side.
    local shot = s:with(self.object_a)
    shot:raise_event(30)
    _ = s:end_with()
    self.object_a = s:take()
    self:spawn("ricoSnd")
    return s:ret(0)
end
